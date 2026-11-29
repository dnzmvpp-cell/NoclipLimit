#pragma once
#include <Geode/Geode.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include "saves.hpp"

using namespace geode::prelude;

// muda sempre que os saves mudam, para o jogo recomecar a contagem
inline int g_revisao = 0;

inline Dados& dados() {
    static Dados d = [] {
        auto lido = lerDados(Mod::get()->getSavedValue<std::string>("saves", ""));
        if (lido.saves.empty()) {
            // aproveita as regras da versao anterior, se existirem
            auto antigas = Mod::get()->getSavedValue<std::string>("regras", "0:0,30:5,45:2");
            lido.saves.push_back({"Save 1", lerRegras(antigas), {}});
        }
        return lido;
    }();
    return d;
}

inline void salvarDados() {
    Mod::get()->setSavedValue<std::string>("saves", escreverDados(dados()));
    g_revisao++;
}

inline Save const& saveAtivo() {
    return dados().saves[dados().ativo];
}

inline int valor(char const* chave, int padrao) {
    return static_cast<int>(Mod::get()->getSavedValue<int64_t>(chave, padrao));
}

// Os dois contadores da tela usam o mesmo estilo, cada um com suas chaves.
// prefixo "" = mortes, "acc-" = accuracy
inline int padraoDe(bool accuracy, std::string const& campo) {
    if (campo == "tamanho") return 100;
    if (campo == "opacidade") return 70;
    if (campo == "pos-x") return accuracy ? 2 : 5;
    return accuracy ? 84 : 92;  // pos-y
}

inline int ajuste(bool accuracy, std::string const& campo) {
    std::string chave = (accuracy ? "acc-" : "") + campo;
    return static_cast<int>(Mod::get()->getSavedValue<int64_t>(chave, padraoDe(accuracy, campo)));
}

// tamanho em %, opacidade em %, posicao em % da tela
inline void aplicarEstilo(CCNode* node, bool accuracy) {
    auto texto = static_cast<CCLabelBMFont*>(node);
    auto win = CCDirector::get()->getWinSize();
    // accuracy cresce para a direita, para nao sair da tela
    texto->setAnchorPoint({accuracy ? 0.f : 0.5f, 0.5f});
    texto->setScale(0.5f * ajuste(accuracy, "tamanho") / 100.f);
    texto->setOpacity(static_cast<GLubyte>(ajuste(accuracy, "opacidade") * 255 / 100));
    texto->setPosition({
        win.width * ajuste(accuracy, "pos-x") / 100.f,
        win.height * ajuste(accuracy, "pos-y") / 100.f
    });
}

inline void atualizarContador() {
    auto play = PlayLayer::get();
    if (!play) return;
    bool ligado = Mod::get()->getSettingValue<bool>("ativado");
    if (auto node = play->getChildByID("contador"_spr)) {
        aplicarEstilo(node, false);
        node->setVisible(ligado);
    }
    if (auto node = play->getChildByID("accuracy"_spr)) {
        aplicarEstilo(node, true);
        node->setVisible(ligado);
    }
}

// Base com um menu de botoes e uma area de textos
class BasePopup : public geode::Popup {
protected:
    CCMenu* m_botoes = nullptr;
    CCNode* m_textos = nullptr;

    bool montar(float largura, float altura, char const* titulo) {
        // fundo escuro, estilo mod menu
        if (!Popup::init(largura, altura, "square01_001.png")) return false;
        this->setTitle(titulo);
        m_textos = CCNode::create();
        m_mainLayer->addChild(m_textos, 1);
        m_botoes = CCMenu::create();
        m_botoes->setPosition({0.f, 0.f});
        m_mainLayer->addChild(m_botoes, 2);
        return true;
    }

    CCLabelBMFont* texto(std::string const& s, float x, float y, float escala = 0.4f) {
        auto label = CCLabelBMFont::create(s.c_str(), "bigFont.fnt");
        label->setScale(escala);
        label->setPosition({x, y});
        m_textos->addChild(label);
        return label;
    }

    // faixa colorida atras de uma linha
    CCLayerColor* faixa(float x, float y, float largura, float altura, ccColor4B cor) {
        auto node = CCLayerColor::create(cor, largura, altura);
        node->setPosition({x, y - altura / 2});
        m_textos->addChild(node, -1);
        return node;
    }

    TextInput* campo(float largura, char const* dica, std::string const& inicial,
                     float x, float y, geode::Function<void(std::string const&)> mudou) {
        auto input = TextInput::create(largura, dica);
        input->setString(inicial);
        input->setCallback(std::move(mudou));
        input->setPosition({x, y});
        input->setScale(0.75f);
        m_textos->addChild(input, 1);
        return input;
    }

    static void numerico(TextInput* input, int digitos) {
        input->setCommonFilter(CommonFilter::Uint);
        input->setMaxCharCount(digitos);
#if GEODE_COMP_GD_VERSION >= 22090
        input->setNumericMode(true);
#endif
    }

    void botao(char const* nome, float x, float y, geode::Function<void()> acao) {
        auto sprite = ButtonSprite::create(nome);
        sprite->setScale(0.5f);
        auto item = CCMenuItemExt::createSpriteExtra(sprite,
            [acao = std::move(acao)](CCMenuItemSpriteExtra*) mutable { acao(); });
        item->setPosition({x, y});
        m_botoes->addChild(item);
    }
};

// Edita um save: Accuracy a esquerda, Death a direita. Nada e gravado antes do Apply.
class EditorPopup : public BasePopup {
protected:
    static constexpr int POR_PAGINA = 4;
    static constexpr int ACC = 0;
    static constexpr int MORTE = 1;
    struct Linha { std::string porcento, limite; };

    size_t m_save = 0;
    std::string m_nome;
    std::vector<Linha> m_colunas[2];
    std::vector<CCLayerColor*> m_faixas[2];
    int m_pagina = 0;
    CCLabelBMFont* m_aviso = nullptr;
    geode::Function<void()> m_aoAplicar;

    bool configurar(size_t indice, geode::Function<void()> aoAplicar) {
        if (!montar(460.f, 290.f, "Limites")) return false;
        m_save = indice;
        m_aoAplicar = std::move(aoAplicar);
        auto const& save = dados().saves[indice];
        m_nome = save.nome;
        for (auto const& r : save.accuracy) {
            m_colunas[ACC].push_back({std::to_string(r.inicio), std::to_string(r.mortes)});
        }
        for (auto const& r : save.regras) {
            m_colunas[MORTE].push_back({std::to_string(r.inicio), std::to_string(r.mortes)});
        }
        for (auto& coluna : m_colunas) {
            if (coluna.empty()) coluna.push_back({"", ""});
        }
        this->desenhar();
        return true;
    }

    static int numero(std::string const& s) {
        if (s.empty() || s.size() > 4 || s.find_first_not_of("0123456789") != std::string::npos) {
            return -1;
        }
        return std::stoi(s);
    }

    static bool vazia(Linha const& l) {
        return l.porcento.empty() && l.limite.empty();
    }

    bool repetida(int c, size_t i) {
        int p = numero(m_colunas[c][i].porcento);
        if (p < 0) return false;
        for (size_t j = 0; j < i; j++) {
            if (numero(m_colunas[c][j].porcento) == p) return true;
        }
        return false;
    }

    // pinta de vermelho as linhas com problema
    bool validar() {
        std::string erro;
        size_t primeiro = static_cast<size_t>(m_pagina) * POR_PAGINA;
        for (int c = 0; c < 2; c++) {
            for (size_t i = 0; i < m_colunas[c].size(); i++) {
                auto const& linha = m_colunas[c][i];
                int p = numero(linha.porcento);
                int lim = numero(linha.limite);
                bool dup = repetida(c, i);
                bool fora = p > 100 || (c == ACC && lim > 100);
                if (dup) erro = "Porcentagem ja existe!";
                else if (fora) erro = "Porcentagem vai de 0 a 100";
                else if (!vazia(linha) && (p < 0 || lim < 0) && erro.empty()) {
                    erro = "Preencha os dois campos";
                }
                if (i >= primeiro && i - primeiro < m_faixas[c].size()) {
                    auto fundo = m_faixas[c][i - primeiro];
                    bool vermelho = dup || fora;
                    fundo->setColor(vermelho ? ccColor3B{200, 30, 30} : ccColor3B{0, 0, 0});
                    fundo->setOpacity(vermelho ? 200 : 90);
                }
            }
        }
        if (m_aviso) m_aviso->setString(erro.c_str());
        return erro.empty();
    }

    void redesenhar() {
        Loader::get()->queueInMainThread([self = Ref<EditorPopup>(this)] {
            self->desenhar();
        });
    }

    void desenharColuna(int c, float x) {
        texto(c == ACC ? "Accuracy Limit" : "Death Limit", x + 105.f, 222.f, 0.4f);
        texto("Porcentagem", x + 55.f, 204.f, 0.28f);
        texto(c == ACC ? "Accuracy Min." : "Max. Mortes", x + 140.f, 204.f, 0.28f);

        size_t primeiro = static_cast<size_t>(m_pagina) * POR_PAGINA;
        for (size_t i = primeiro; i < m_colunas[c].size() && i < primeiro + POR_PAGINA; i++) {
            float y = 182.f - 29.f * (i - primeiro);
            m_faixas[c].push_back(faixa(x + 10.f, y, 205.f, 27.f, {0, 0, 0, 90}));

            auto porcento = campo(95.f, "%", m_colunas[c][i].porcento, x + 55.f, y,
                [this, c, i](std::string const& v) { m_colunas[c][i].porcento = v; validar(); });
            numerico(porcento, 3);

            auto limite = campo(95.f, c == ACC ? "Acc" : "Mortes", m_colunas[c][i].limite,
                x + 140.f, y,
                [this, c, i](std::string const& v) { m_colunas[c][i].limite = v; validar(); });
            numerico(limite, c == ACC ? 3 : 4);

            botao("X", x + 198.f, y, [this, c, i] {
                if (i >= m_colunas[c].size()) return;
                m_colunas[c].erase(m_colunas[c].begin() + i);
                redesenhar();
            });
        }

        botao("+", x + 105.f, 66.f, [this, c] {
            m_colunas[c].push_back({"", ""});
            m_pagina = static_cast<int>(m_colunas[c].size() - 1) / POR_PAGINA;
            redesenhar();
        });
    }

    void desenhar() {
        m_botoes->removeAllChildren();
        m_textos->removeAllChildren();
        m_faixas[ACC].clear();
        m_faixas[MORTE].clear();

        texto("Nome", 90.f, 247.f, 0.4f);
        auto nome = campo(260.f, "Nome do save", m_nome, 240.f, 247.f,
            [this](std::string const& v) { m_nome = v; });
        nome->setCommonFilter(CommonFilter::Any);
        nome->setMaxCharCount(20);

        int maior = static_cast<int>(std::max(m_colunas[ACC].size(), m_colunas[MORTE].size()));
        int paginas = std::max(1, (maior + POR_PAGINA - 1) / POR_PAGINA);
        m_pagina = std::clamp(m_pagina, 0, paginas - 1);

        // divisoria no meio
        faixa(229.f, 135.f, 2.f, 190.f, {255, 255, 255, 120});
        desenharColuna(ACC, 0.f);
        desenharColuna(MORTE, 230.f);

        m_aviso = CCLabelBMFont::create("", "bigFont.fnt");
        m_aviso->setScale(0.35f);
        m_aviso->setColor({255, 80, 80});
        m_aviso->setPosition({230.f, 40.f});
        m_textos->addChild(m_aviso);

        if (paginas > 1) {
            botao("<", 30.f, 18.f, [this] { m_pagina--; redesenhar(); });
            texto(fmt::format("{}/{}", m_pagina + 1, paginas), 70.f, 18.f, 0.35f);
            botao(">", 110.f, 18.f, [this] { m_pagina++; redesenhar(); });
        }
        botao("Apply", 230.f, 18.f, [this] { aplicar(); });

        this->validar();
    }

    std::vector<Regra> converter(int c) {
        std::vector<Regra> regras;
        for (auto const& l : m_colunas[c]) {
            if (!vazia(l)) regras.push_back({numero(l.porcento), numero(l.limite)});
        }
        std::stable_sort(regras.begin(), regras.end(),
            [](Regra const& a, Regra const& b) { return a.inicio < b.inicio; });
        return regras;
    }

    void aplicar() {
        if (!this->validar() || m_save >= dados().saves.size()) {
            Notification::create("Corrija as linhas antes do Apply", NotificationIcon::Error)->show();
            return;
        }
        auto& save = dados().saves[m_save];
        save.nome = m_nome.empty() ? "Sem nome" : m_nome;
        save.accuracy = converter(ACC);
        save.regras = converter(MORTE);
        salvarDados();
        Notification::create("Salvo!", NotificationIcon::Success)->show();
        if (m_aoAplicar) m_aoAplicar();
    }

public:
    static EditorPopup* create(size_t indice, geode::Function<void()> aoAplicar) {
        auto popup = new EditorPopup();
        if (popup->configurar(indice, std::move(aoAplicar))) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }
};

// Lista de saves: toque no nome para editar, "Ativar" para usar
class SavesPopup : public BasePopup {
protected:
    static constexpr int POR_PAGINA = 5;
    int m_pagina = 0;

    bool configurar() {
        if (!montar(380.f, 260.f, "Meus saves")) return false;
        this->desenhar();
        return true;
    }

    void redesenhar() {
        Loader::get()->queueInMainThread([self = Ref<SavesPopup>(this)] {
            self->desenhar();
        });
    }

    void editar(size_t i) {
        auto popup = EditorPopup::create(i, [self = Ref<SavesPopup>(this)] {
            self->redesenhar();
        });
        if (popup) popup->show();
    }

    void apagar(size_t i) {
        if (dados().saves.size() <= 1) {
            Notification::create("Precisa existir pelo menos um save", NotificationIcon::Error)->show();
            return;
        }
        createQuickPopup("Apagar save", "Apagar este save?", "Nao", "Sim",
            [self = Ref<SavesPopup>(this), i](FLAlertLayer*, bool sim) {
                auto& d = dados();
                if (!sim || i >= d.saves.size() || d.saves.size() <= 1) return;
                d.saves.erase(d.saves.begin() + i);
                if (d.ativo > static_cast<int>(i)) d.ativo--;
                if (d.ativo >= static_cast<int>(d.saves.size())) d.ativo = 0;
                salvarDados();
                self->redesenhar();
            });
    }

    void desenhar() {
        m_botoes->removeAllChildren();
        m_textos->removeAllChildren();

        auto& d = dados();
        int total = static_cast<int>(d.saves.size());
        int paginas = std::max(1, (total + POR_PAGINA - 1) / POR_PAGINA);
        m_pagina = std::clamp(m_pagina, 0, paginas - 1);

        size_t primeiro = static_cast<size_t>(m_pagina) * POR_PAGINA;
        for (size_t i = primeiro; i < d.saves.size() && i < primeiro + POR_PAGINA; i++) {
            float y = 205.f - 32.f * (i - primeiro);
            bool ativo = static_cast<int>(i) == d.ativo;
            faixa(20.f, y, 340.f, 29.f,
                ativo ? ccColor4B{40, 140, 60, 180} : ccColor4B{0, 0, 0, 90});

            botao(d.saves[i].nome.c_str(), 110.f, y, [this, i] { editar(i); });
            if (ativo) {
                texto("ATIVO", 270.f, y, 0.4f);
            } else {
                botao("Ativar", 270.f, y, [this, i] {
                    dados().ativo = static_cast<int>(i);
                    salvarDados();
                    redesenhar();
                });
            }
            botao("X", 340.f, y, [this, i] { apagar(i); });
        }

        if (paginas > 1) {
            botao("<", 30.f, 25.f, [this] { m_pagina--; redesenhar(); });
            texto(fmt::format("{}/{}", m_pagina + 1, paginas), 65.f, 25.f, 0.35f);
            botao(">", 100.f, 25.f, [this] { m_pagina++; redesenhar(); });
        }

        botao("+ Novo save", 220.f, 25.f, [this] {
            auto& d = dados();
            d.saves.push_back({fmt::format("Save {}", d.saves.size() + 1), {}, {}});
            salvarDados();
            m_pagina = static_cast<int>(d.saves.size() - 1) / POR_PAGINA;
            redesenhar();
            editar(d.saves.size() - 1);
        });
    }

public:
    static SavesPopup* create() {
        auto popup = new SavesPopup();
        if (popup->configurar()) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }
};

class ContadorPopup : public BasePopup {
protected:
    bool m_accuracy = false;  // qual contador esta sendo ajustado

    bool configurar() {
        // pequeno para dar para ver o contador mudando atras
        if (!montar(260.f, 215.f, "Contador")) return false;
        this->desenhar();
        return true;
    }

    void redesenhar() {
        Loader::get()->queueInMainThread([self = Ref<ContadorPopup>(this)] {
            self->desenhar();
        });
    }

    void desenhar() {
        m_botoes->removeAllChildren();
        m_textos->removeAllChildren();

        botao(m_accuracy ? "Editando: Accuracy" : "Editando: Mortes", 130.f, 165.f, [this] {
            m_accuracy = !m_accuracy;
            redesenhar();
        });

        linha("Tamanho", "tamanho", 10, 20, 400, 128.f);
        linha("Opacidade", "opacidade", 10, 0, 100, 98.f);
        linha("Horizontal", "pos-x", 2, 0, 98, 68.f);
        linha("Vertical", "pos-y", 2, 2, 98, 38.f);
    }

    void linha(char const* nome, char const* campo, int passo, int minimo, int maximo, float y) {
        bool accuracy = m_accuracy;
        texto(nome, 65.f, y, 0.35f);
        auto numero = texto(fmt::format("{}", ajuste(accuracy, campo)), 180.f, y);

        auto mudar = [=](int delta) {
            int novo = std::clamp(ajuste(accuracy, campo) + delta, minimo, maximo);
            std::string chave = (accuracy ? "acc-" : "") + std::string(campo);
            Mod::get()->setSavedValue<int64_t>(chave, novo);
            numero->setString(fmt::format("{}", novo).c_str());
            atualizarContador();
        };
        botao("-", 140.f, y, [=] { mudar(-passo); });
        botao("+", 220.f, y, [=] { mudar(passo); });
    }

public:
    static ContadorPopup* create() {
        auto popup = new ContadorPopup();
        if (popup->configurar()) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }
};

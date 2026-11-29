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
            lido.saves.push_back({"Save 1", lerRegras(antigas)});
        }
        return lido;
    }();
    return d;
}

inline void salvarDados() {
    Mod::get()->setSavedValue<std::string>("saves", escreverDados(dados()));
    g_revisao++;
}

inline std::vector<Regra> const& regrasAtivas() {
    return dados().saves[dados().ativo].regras;
}

inline int valor(char const* chave, int padrao) {
    return static_cast<int>(Mod::get()->getSavedValue<int64_t>(chave, padrao));
}

// tamanho em %, opacidade em %, posicao em % da tela
inline void aplicarEstilo(CCNode* node) {
    auto texto = static_cast<CCLabelBMFont*>(node);
    auto win = CCDirector::get()->getWinSize();
    texto->setScale(0.5f * valor("tamanho", 100) / 100.f);
    texto->setOpacity(static_cast<GLubyte>(valor("opacidade", 70) * 255 / 100));
    texto->setPosition({
        win.width * valor("pos-x", 5) / 100.f,
        win.height * valor("pos-y", 92) / 100.f
    });
}

inline void atualizarContador() {
    auto play = PlayLayer::get();
    if (!play) return;
    auto node = play->getChildByID("contador"_spr);
    if (!node) return;
    aplicarEstilo(node);
    node->setVisible(Mod::get()->getSettingValue<bool>("ativado"));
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

// Edita um save. Nada e gravado antes do Apply.
class EditorPopup : public BasePopup {
protected:
    static constexpr int POR_PAGINA = 5;
    struct Linha { std::string porcento, mortes; };

    size_t m_save = 0;
    std::string m_nome;
    std::vector<Linha> m_linhas;
    int m_pagina = 0;
    std::vector<CCLayerColor*> m_faixas;
    CCLabelBMFont* m_aviso = nullptr;
    geode::Function<void()> m_aoAplicar;

    bool configurar(size_t indice, geode::Function<void()> aoAplicar) {
        if (!montar(380.f, 290.f, "Limite de mortes")) return false;
        m_save = indice;
        m_aoAplicar = std::move(aoAplicar);
        auto const& save = dados().saves[indice];
        m_nome = save.nome;
        for (auto const& r : save.regras) {
            m_linhas.push_back({std::to_string(r.inicio), std::to_string(r.mortes)});
        }
        if (m_linhas.empty()) m_linhas.push_back({"", ""});
        this->desenhar();
        return true;
    }

    static int numero(std::string const& s) {
        if (s.empty() || s.size() > 4 || s.find_first_not_of("0123456789") != std::string::npos) {
            return -1;
        }
        return std::stoi(s);
    }

    bool repetida(size_t i) {
        int p = numero(m_linhas[i].porcento);
        if (p < 0) return false;
        for (size_t j = 0; j < i; j++) {
            if (numero(m_linhas[j].porcento) == p) return true;
        }
        return false;
    }

    // pinta de vermelho as linhas com problema
    bool validar() {
        std::string erro;
        size_t primeiro = static_cast<size_t>(m_pagina) * POR_PAGINA;
        for (size_t i = 0; i < m_linhas.size(); i++) {
            int p = numero(m_linhas[i].porcento);
            if (repetida(i)) { erro = "Porcentagem ja existe!"; }
            else if (p > 100) { erro = "Porcentagem vai de 0 a 100"; }
            else if (p < 0 || numero(m_linhas[i].mortes) < 0) {
                if (erro.empty()) erro = "Preencha todos os campos";
            }
            if (i >= primeiro && i - primeiro < m_faixas.size()) {
                bool vermelho = repetida(i) || p > 100;
                auto faixaLinha = m_faixas[i - primeiro];
                faixaLinha->setColor(vermelho ? ccColor3B{200, 30, 30} : ccColor3B{0, 0, 0});
                faixaLinha->setOpacity(vermelho ? 200 : 90);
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

    void desenhar() {
        m_botoes->removeAllChildren();
        m_textos->removeAllChildren();
        m_faixas.clear();

        texto("Nome", 60.f, 245.f, 0.4f);
        auto nome = campo(260.f, "Nome do save", m_nome, 210.f, 245.f,
            [this](std::string const& v) { m_nome = v; });
        nome->setCommonFilter(CommonFilter::Any);
        nome->setMaxCharCount(20);

        texto("Porcentagem", 100.f, 220.f, 0.35f);
        texto("Limite de Mortes", 250.f, 220.f, 0.35f);

        int paginas = std::max(1, (static_cast<int>(m_linhas.size()) + POR_PAGINA - 1) / POR_PAGINA);
        m_pagina = std::clamp(m_pagina, 0, paginas - 1);

        size_t primeiro = static_cast<size_t>(m_pagina) * POR_PAGINA;
        for (size_t i = primeiro; i < m_linhas.size() && i < primeiro + POR_PAGINA; i++) {
            float y = 197.f - 29.f * (i - primeiro);
            m_faixas.push_back(faixa(20.f, y, 340.f, 27.f, {0, 0, 0, 90}));

            auto porcento = campo(110.f, "%", m_linhas[i].porcento, 100.f, y,
                [this, i](std::string const& v) { m_linhas[i].porcento = v; validar(); });
            numerico(porcento, 3);

            auto mortes = campo(110.f, "Mortes", m_linhas[i].mortes, 250.f, y,
                [this, i](std::string const& v) { m_linhas[i].mortes = v; validar(); });
            numerico(mortes, 4);

            botao("X", 340.f, y, [this, i] {
                if (i >= m_linhas.size()) return;
                m_linhas.erase(m_linhas.begin() + i);
                redesenhar();
            });
        }

        m_aviso = CCLabelBMFont::create("", "bigFont.fnt");
        m_aviso->setScale(0.35f);
        m_aviso->setColor({255, 80, 80});
        m_aviso->setPosition({190.f, 52.f});
        m_textos->addChild(m_aviso);

        if (paginas > 1) {
            botao("<", 30.f, 25.f, [this] { m_pagina--; redesenhar(); });
            texto(fmt::format("{}/{}", m_pagina + 1, paginas), 65.f, 25.f, 0.35f);
            botao(">", 100.f, 25.f, [this] { m_pagina++; redesenhar(); });
        }

        botao("+", 190.f, 25.f, [this] {
            m_linhas.push_back({"", ""});
            m_pagina = static_cast<int>(m_linhas.size() - 1) / POR_PAGINA;
            redesenhar();
        });
        botao("Apply", 320.f, 25.f, [this] { aplicar(); });

        this->validar();
    }

    void aplicar() {
        if (!this->validar() || m_save >= dados().saves.size()) {
            Notification::create("Corrija as linhas antes do Apply", NotificationIcon::Error)->show();
            return;
        }
        std::vector<Regra> regras;
        for (auto const& l : m_linhas) {
            regras.push_back({numero(l.porcento), numero(l.mortes)});
        }
        std::stable_sort(regras.begin(), regras.end(),
            [](Regra const& a, Regra const& b) { return a.inicio < b.inicio; });

        auto& save = dados().saves[m_save];
        save.nome = m_nome.empty() ? "Sem nome" : m_nome;
        save.regras = std::move(regras);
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
            d.saves.push_back({fmt::format("Save {}", d.saves.size() + 1), {}});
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
    bool configurar() {
        // pequeno para dar para ver o contador mudando atras
        if (!montar(260.f, 180.f, "Contador")) return false;

        linha("Tamanho", "tamanho", 100, 10, 20, 400, 130.f);
        linha("Opacidade", "opacidade", 70, 10, 10, 100, 100.f);
        linha("Horizontal", "pos-x", 5, 5, 2, 98, 70.f);
        linha("Vertical", "pos-y", 92, 5, 2, 98, 40.f);
        return true;
    }

    void linha(char const* nome, char const* chave, int padrao,
               int passo, int minimo, int maximo, float y) {
        texto(nome, 65.f, y, 0.35f);
        auto numero = texto(fmt::format("{}", valor(chave, padrao)), 180.f, y);

        auto mudar = [=](int delta) {
            int novo = std::clamp(valor(chave, padrao) + delta, minimo, maximo);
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

#pragma once
#include <Geode/ui/ColorPickPopup.hpp>
#include "popups.hpp"
#include "progresso.hpp"

// ---------- Tint ----------

inline ccColor3B corDoTint() {
    return {
        static_cast<GLubyte>(valor("tint-r", 255)),
        static_cast<GLubyte>(valor("tint-g", 0)),
        static_cast<GLubyte>(valor("tint-b", 0))
    };
}

inline GLubyte opacidadeDoTint() {
    return static_cast<GLubyte>(valor("tint-opacidade", 40) * 255 / 100);
}

class TintPopup : public BasePopup {
protected:
    bool configurar() {
        if (!montar(300.f, 210.f, "Tint Color")) return false;
        this->desenhar();
        return true;
    }

    void desenhar() {
        m_botoes->removeAllChildren();
        m_textos->removeAllChildren();

        // amostra com a cor e a transparencia escolhidas
        auto cor = corDoTint();
        faixa(180.f, 150.f, 80.f, 30.f, {cor.r, cor.g, cor.b, opacidadeDoTint()});
        botao("Escolher cor", 90.f, 150.f, [this] { escolher(); });

        linha("Tint Time", "tint-tempo", 3, 1, 0, 50, 100.f, true);
        linha("Tint Opacity", "tint-opacidade", 40, 5, 0, 100, 55.f, false);
    }

    void linha(char const* nome, char const* chave, int padrao, int passo,
               int minimo, int maximo, float y, bool emSegundos) {
        texto(nome, 80.f, y, 0.4f);
        int v = valor(chave, padrao);
        texto(emSegundos ? fmt::format("{:.1f}s", v / 10.f) : fmt::format("{}", v), 205.f, y);
        auto mudar = [this, chave, padrao, minimo, maximo](int delta) {
            int novo = std::clamp(valor(chave, padrao) + delta, minimo, maximo);
            Mod::get()->setSavedValue<int64_t>(chave, novo);
            redesenhar();
        };
        botao("-", 160.f, y, [mudar, passo] { mudar(-passo); });
        botao("+", 255.f, y, [mudar, passo] { mudar(passo); });
    }

    void redesenhar() {
        Loader::get()->queueInMainThread([self = Ref<TintPopup>(this)] {
            self->desenhar();
        });
    }

    void escolher() {
        auto picker = ColorPickPopup::create(corDoTint());
        picker->setCallback([self = Ref<TintPopup>(this)](ccColor4B const& c) {
            Mod::get()->setSavedValue<int64_t>("tint-r", c.r);
            Mod::get()->setSavedValue<int64_t>("tint-g", c.g);
            Mod::get()->setSavedValue<int64_t>("tint-b", c.b);
            self->redesenhar();
        });
        picker->show();
    }

public:
    static TintPopup* create() {
        auto popup = new TintPopup();
        if (popup->configurar()) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }
};

// ---------- Progresso ----------

inline std::vector<Progresso> progressos() {
    return lerProgressos(Mod::get()->getSavedValue<std::string>("progressos", ""));
}

inline void guardarProgressos(std::vector<Progresso> const& lista) {
    Mod::get()->setSavedValue<std::string>("progressos", escreverProgressos(lista));
}

inline bool sempreSalvar() {
    return Mod::get()->getSavedValue<bool>("sempre-salvar", false);
}

// grava o progresso e recomeca a soma desta fase
inline void salvarProgresso(Progresso const& p, std::string const& chaveFase) {
    auto lista = progressos();
    lista.insert(lista.begin(), p);
    if (lista.size() > 60) lista.resize(60);
    guardarProgressos(lista);
    Mod::get()->setSavedValue<std::string>(chaveFase, "");
}

class PerguntaPopup : public BasePopup {
protected:
    Progresso m_progresso;
    std::string m_chave;

    bool configurar(Progresso const& p, std::string const& chave) {
        if (!montar(340.f, 160.f, "Salvar progresso?")) return false;
        m_progresso = p;
        m_chave = chave;
        texto(fmt::format("Mortes: {}   Accuracy: {:.2f}%", p.mortesRun, p.accuracy), 170.f, 100.f, 0.4f);
        texto(fmt::format("Tempo: {}", formatarTempo(p.tempoRun)), 170.f, 75.f, 0.4f);
        botao("Salvar", 60.f, 30.f, [this] { responder(true); });
        botao("Sempre salvar", 175.f, 30.f, [this] {
            Mod::get()->setSavedValue<bool>("sempre-salvar", true);
            responder(true);
        });
        botao("Nao", 290.f, 30.f, [this] { responder(false); });
        return true;
    }

    void responder(bool salvar) {
        if (salvar) {
            salvarProgresso(m_progresso, m_chave);
            Notification::create("Progresso salvo!", NotificationIcon::Success)->show();
        }
        // fecha no proximo frame, fora do clique do botao
        Loader::get()->queueInMainThread([self = Ref<PerguntaPopup>(this)] {
            self->onClose(nullptr);
        });
    }

public:
    static PerguntaPopup* create(Progresso const& p, std::string const& chave) {
        auto popup = new PerguntaPopup();
        if (popup->configurar(p, chave)) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }
};

class ProgressoPopup : public BasePopup {
protected:
    static constexpr int POR_PAGINA = 3;
    int m_pagina = 0;

    bool configurar() {
        if (!montar(420.f, 290.f, "Progressos")) return false;
        this->desenhar();
        return true;
    }

    void redesenhar() {
        Loader::get()->queueInMainThread([self = Ref<ProgressoPopup>(this)] {
            self->desenhar();
        });
    }

    void desenhar() {
        m_botoes->removeAllChildren();
        m_textos->removeAllChildren();

        auto lista = progressos();
        int paginas = std::max(1, (static_cast<int>(lista.size()) + POR_PAGINA - 1) / POR_PAGINA);
        m_pagina = std::clamp(m_pagina, 0, paginas - 1);
        if (lista.empty()) texto("Nenhum progresso salvo", 210.f, 150.f, 0.45f);

        size_t primeiro = static_cast<size_t>(m_pagina) * POR_PAGINA;
        for (size_t i = primeiro; i < lista.size() && i < primeiro + POR_PAGINA; i++) {
            auto const& p = lista[i];
            float y = 215.f - 68.f * (i - primeiro);
            faixa(15.f, y - 15.f, 390.f, 62.f, {0, 0, 0, 90});
            texto(p.nome, 190.f, y + 4.f, 0.4f);
            texto(fmt::format("Run: {} | Mortes: {} | Acc: {:.2f}%",
                formatarTempo(p.tempoRun), p.mortesRun, p.accuracy), 190.f, y - 15.f, 0.3f);
            texto(fmt::format("Total: {} | Mortes: {} | Tentativas: {}",
                formatarTempo(p.tempoTotal), p.mortesTotal, p.tentativas), 190.f, y - 33.f, 0.3f);
            botao("X", 385.f, y - 15.f, [this, i] {
                auto atual = progressos();
                if (i >= atual.size()) return;
                atual.erase(atual.begin() + i);
                guardarProgressos(atual);
                redesenhar();
            });
        }

        if (paginas > 1) {
            botao("<", 30.f, 22.f, [this] { m_pagina--; redesenhar(); });
            texto(fmt::format("{}/{}", m_pagina + 1, paginas), 70.f, 22.f, 0.35f);
            botao(">", 110.f, 22.f, [this] { m_pagina++; redesenhar(); });
        }
        botao(sempreSalvar() ? "Sempre salvar: ON" : "Sempre salvar: OFF", 280.f, 22.f, [this] {
            Mod::get()->setSavedValue<bool>("sempre-salvar", !sempreSalvar());
            redesenhar();
        });
    }

public:
    static ProgressoPopup* create() {
        auto popup = new ProgressoPopup();
        if (popup->configurar()) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }
};

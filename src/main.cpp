#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/EndLevelLayer.hpp>
#include <optional>
#include "flutuante.hpp"

using namespace geode::prelude;

// resultado da run que acabou de chegar a 100%, usado pela tela final
struct Fim {
    int mortes = 0;
    float accuracy = 100.f;
    std::optional<Progresso> perguntar;
    std::string chave;
};
static std::optional<Fim> g_fim;

class $modify(LimitePlayLayer, PlayLayer) {
    struct Fields {
        int trecho = -1;        // inicio do trecho atual de mortes
        int usadas = 0;         // mortes gastas neste trecho
        int revisao = -1;       // versao dos saves em uso
        bool usouNoclip = false;
        bool tocando = false;   // houve colisao neste frame
        bool tocava = false;    // houve colisao no frame anterior
        bool morreu = false;
        bool terminou = false;
        int frames = 0;
        int framesBatendo = 0;
        int mortesRun = 0;
        double tempoRun = 0;
        Acumulado total;
        CCLabelBMFont* texto = nullptr;
        CCLabelBMFont* textoAcc = nullptr;
        CCLayerColor* tint = nullptr;
    };

    bool ligado() {
        return Mod::get()->getSettingValue<bool>("ativado")
            && m_level && !m_level->isPlatformer();
    }

    // modo pratica e start pos nao contam no historico
    bool vale() {
        return !m_isPracticeMode && !m_isTestMode;
    }

    std::string chaveFase() {
        int id = m_level->m_levelID.value();
        if (id > 0) return fmt::format("acum-{}", id);
        std::string nome = m_level->m_levelName;
        return "acum-local-" + nome;
    }

    void guardarTotal() {
        if (!m_level || !this->vale() || m_fields->terminou) return;
        Mod::get()->setSavedValue<std::string>(chaveFase(), escreverAcumulado(m_fields->total));
    }

    // limite de mortes do trecho atual (-1 = sem limite). Em trecho novo o contador zera.
    int limiteDeMortes() {
        auto const& regras = saveAtivo().regras;
        float porcento = this->getCurrentPercent();
        int inicio = regraAtual(regras, porcento).inicio;
        if (inicio != m_fields->trecho || m_fields->revisao != g_revisao) {
            m_fields->trecho = inicio;
            m_fields->revisao = g_revisao;
            m_fields->usadas = 0;
        }
        return limiteEm(regras, porcento, 0);
    }

    void atualizarAccuracy() {
        auto texto = m_fields->textoAcc;
        if (!texto) return;
        texto->setVisible(this->ligado());
        if (!this->ligado()) return;
        float valorAtual = calcularAccuracy(m_fields->framesBatendo, m_fields->frames);
        texto->setString(fmt::format("{:.2f}%", valorAtual).c_str());
    }

    void atualizarTexto() {
        this->atualizarAccuracy();
        auto texto = m_fields->texto;
        if (!texto) return;
        int limite = this->ligado() ? this->limiteDeMortes() : -1;
        texto->setVisible(limite >= 0);
        if (limite < 0) return;
        texto->setString(fmt::format("{}", std::max(0, limite - m_fields->usadas)).c_str());
    }

    // na 2.2091 o init perdeu o parametro useReplay
#if GEODE_COMP_GD_VERSION >= 22090
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        this->preparar();
        return true;
    }
#else
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        this->preparar();
        return true;
    }
#endif

    void preparar() {
        g_fim.reset();
        m_fields->total = lerAcumulado(Mod::get()->getSavedValue<std::string>(chaveFase(), ""));

        auto win = CCDirector::get()->getWinSize();
        auto tint = CCLayerColor::create({255, 0, 0, 0}, win.width, win.height);
        this->addChild(tint, 999);
        m_fields->tint = tint;

        auto texto = CCLabelBMFont::create("0", "bigFont.fnt");
        texto->setID("contador"_spr);
        aplicarEstilo(texto, false);
        this->addChild(texto, 1000);
        m_fields->texto = texto;

        auto textoAcc = CCLabelBMFont::create("100.00%", "bigFont.fnt");
        textoAcc->setID("accuracy"_spr);
        aplicarEstilo(textoAcc, true);
        this->addChild(textoAcc, 1000);
        m_fields->textoAcc = textoAcc;
    }

    void piscar() {
        auto tint = m_fields->tint;
        if (!tint || valor("tint-tempo", 3) <= 0) return;  // 0.0s = sem tinta
        tint->stopAllActions();
        tint->setColor(corDoTint());
        tint->setOpacity(opacidadeDoTint());
        tint->runAction(CCSequence::create(
            CCDelayTime::create(valor("tint-tempo", 3) / 10.f),
            CCFadeTo::create(0.05f, 0),
            nullptr
        ));
    }

    void resetLevel() {
        // reiniciar no meio tambem conta como tentativa
        if (m_fields->frames > 0 && !m_fields->terminou && this->vale()) {
            m_fields->total.tentativas++;
        }
        this->guardarTotal();
        // depois de um 100%, rele a soma (zerada se o progresso foi salvo)
        if (m_fields->terminou) {
            m_fields->total = lerAcumulado(Mod::get()->getSavedValue<std::string>(chaveFase(), ""));
        }
        m_fields->trecho = -1;
        m_fields->usadas = 0;
        m_fields->usouNoclip = false;
        m_fields->tocando = false;
        m_fields->tocava = false;
        m_fields->morreu = false;
        m_fields->terminou = false;
        m_fields->frames = 0;
        m_fields->framesBatendo = 0;
        m_fields->mortesRun = 0;
        m_fields->tempoRun = 0;
        g_fim.reset();
        PlayLayer::resetLevel();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (!m_fields->morreu && !m_fields->terminou && !m_hasCompletedLevel) {
            float real = std::min(CCDirector::get()->getDeltaTime(), 0.25f);
            m_fields->frames++;
            if (m_fields->tocando) m_fields->framesBatendo++;
            m_fields->tempoRun += real;
            if (this->vale()) m_fields->total.tempo += real;
        }
        m_fields->tocava = m_fields->tocando;
        m_fields->tocando = false;
        this->atualizarTexto();
    }

    void onQuit() {
        if (m_fields->frames > 0 && !m_fields->morreu && !m_fields->terminou && this->vale()) {
            m_fields->total.tentativas++;
            m_fields->frames = 0;
        }
        this->guardarTotal();
        PlayLayer::onQuit();
    }

    // Mata de verdade, sem salvar progresso do jogo se o noclip foi usado.
    void morrer(PlayerObject* player, GameObject* object) {
        if (!m_fields->morreu) {
            m_fields->morreu = true;
            if (this->vale()) m_fields->total.mortes++;
            if (this->ligado()) this->piscar();
        }
        bool teste = m_isTestMode;
        if (m_fields->usouNoclip) m_isTestMode = true;
        PlayLayer::destroyPlayer(player, object);
        m_isTestMode = teste;
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        // o jogo usa um espinho falso de anticheat no inicio da fase
        if (object == m_anticheatSpike) {
            return PlayLayer::destroyPlayer(player, object);
        }
        if (!this->ligado()) return this->morrer(player, object);
        if (m_fields->morreu) return;

        bool primeiroNoFrame = !m_fields->tocando;
        bool mesmoContato = m_fields->tocando || m_fields->tocava;
        m_fields->tocando = true;
        if (!primeiroNoFrame) return;

        // Accuracy Limit: conta este frame como batida
        int minimo = limiteEm(saveAtivo().accuracy, this->getCurrentPercent(), -1);
        float accuracy = calcularAccuracy(m_fields->framesBatendo + 1, m_fields->frames + 1);
        if (minimo >= 0 && accuracy < minimo) return this->morrer(player, object);

        // Death Limit: continuar no mesmo obstaculo nao gasta outra morte
        if (!mesmoContato) {
            int limite = this->limiteDeMortes();
            if (limite >= 0 && m_fields->usadas >= limite) {
                return this->morrer(player, object);
            }
            m_fields->usadas++;
            m_fields->mortesRun++;
            if (this->vale()) m_fields->total.mortes++;
        }
        m_fields->usouNoclip = true;
        this->piscar();
        this->atualizarTexto();
    }

    void levelComplete() {
        if (!m_fields->terminou) {
            Fim fim;
            fim.mortes = m_fields->mortesRun;
            fim.accuracy = calcularAccuracy(m_fields->framesBatendo, m_fields->frames);
            if (this->vale()) {
                m_fields->total.tentativas++;
                Progresso p;
                p.nome = std::string(m_level->m_levelName);
                p.tempoRun = m_fields->tempoRun;
                p.tempoTotal = m_fields->total.tempo;
                p.mortesTotal = m_fields->total.mortes;
                p.mortesRun = fim.mortes;
                p.accuracy = fim.accuracy;
                p.tentativas = m_fields->total.tentativas;
                fim.chave = this->chaveFase();
                this->guardarTotal();
                if (sempreSalvar()) {
                    salvarProgresso(p, fim.chave);
                    m_fields->total = {};
                } else {
                    fim.perguntar = p;
                }
            }
            m_fields->terminou = true;
            g_fim = fim;
        }

        bool teste = m_isTestMode;
        if (m_fields->usouNoclip) m_isTestMode = true;
        PlayLayer::levelComplete();
        m_isTestMode = teste;
    }
};

class $modify(LimiteEndLayer, EndLevelLayer) {
    void customSetup() {
        EndLevelLayer::customSetup();
        if (!g_fim || !m_mainLayer) return;

        auto win = CCDirector::get()->getWinSize();
        auto texto = CCLabelBMFont::create(
            fmt::format("Mortes: {}   Accuracy: {:.2f}%", g_fim->mortes, g_fim->accuracy).c_str(),
            "bigFont.fnt");
        texto->setScale(0.4f);
        texto->setPosition({win.width / 2, 18.f});
        m_mainLayer->addChild(texto, 100);

        if (g_fim->perguntar) {
            this->runAction(CCSequence::create(
                CCDelayTime::create(1.2f),
                CCCallFunc::create(this, callfunc_selector(LimiteEndLayer::perguntar)),
                nullptr
            ));
        }
    }

    void perguntar() {
        if (!g_fim || !g_fim->perguntar) return;
        if (auto popup = PerguntaPopup::create(*g_fim->perguntar, g_fim->chave)) popup->show();
        g_fim->perguntar.reset();
    }
};

static bool g_menuPronto = false;
static BotaoFlutuante* g_botao = nullptr;

class $modify(BotaoMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        g_menuPronto = true;
        return true;
    }
};

// mantem o botao flutuante na tela e decide quando ele aparece
class $modify(BotaoScheduler, CCScheduler) {
    void update(float dt) {
        CCScheduler::update(dt);
        if (!g_menuPronto) return;

        // se a tela foi recarregada, cria o botao de novo
        if (g_botao && !g_botao->getParent()) {
            g_botao->soltarToques();
            g_botao->release();
            g_botao = nullptr;
        }
        if (!g_botao) {
            g_botao = BotaoFlutuante::create();
            if (!g_botao) return;
            g_botao->retain();
            OverlayManager::get()->addChild(g_botao);
        }

        // dentro da fase, so aparece pausado ou na tela de fase completa
        auto play = PlayLayer::get();
        g_botao->setVisible(!play || play->m_isPaused || play->m_hasCompletedLevel);
    }
};

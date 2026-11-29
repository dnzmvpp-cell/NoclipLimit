#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include "popups.hpp"

using namespace geode::prelude;

class $modify(LimitePlayLayer, PlayLayer) {
    struct Fields {
        int trecho = -1;        // inicio do trecho atual
        int usadas = 0;         // mortes gastas neste trecho
        int revisao = -1;       // versao dos saves em uso
        bool usouNoclip = false;
        bool tocando = false;   // houve colisao neste frame
        bool tocava = false;    // houve colisao no frame anterior
        CCLabelBMFont* texto = nullptr;
    };

    bool ligado() {
        return Mod::get()->getSettingValue<bool>("ativado")
            && m_level && !m_level->isPlatformer();
    }

    // Atualiza o trecho; ao entrar em um novo, o contador zera.
    Regra atualizarTrecho() {
        auto regra = regraAtual(regrasAtivas(), this->getCurrentPercent());
        if (regra.inicio != m_fields->trecho || m_fields->revisao != g_revisao) {
            m_fields->revisao = g_revisao;
            m_fields->trecho = regra.inicio;
            m_fields->usadas = 0;
        }
        return regra;
    }

    void atualizarTexto() {
        auto texto = m_fields->texto;
        if (!texto) return;
        texto->setVisible(this->ligado());
        if (!this->ligado()) return;
        auto regra = this->atualizarTrecho();
        int restam = std::max(0, regra.mortes - m_fields->usadas);
        texto->setString(fmt::format("{}", restam).c_str());
    }

    // na 2.2091 o init perdeu o parametro useReplay
#if GEODE_COMP_GD_VERSION >= 22090
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        this->criarContador();
        return true;
    }
#else
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        this->criarContador();
        return true;
    }
#endif

    void criarContador() {
        auto texto = CCLabelBMFont::create("0", "bigFont.fnt");
        texto->setID("contador"_spr);
        aplicarEstilo(texto);
        this->addChild(texto, 1000);
        m_fields->texto = texto;
    }

    void resetLevel() {
        m_fields->trecho = -1;
        m_fields->usadas = 0;
        m_fields->usouNoclip = false;
        m_fields->tocando = false;
        m_fields->tocava = false;
        PlayLayer::resetLevel();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        m_fields->tocava = m_fields->tocando;
        m_fields->tocando = false;
        this->atualizarTexto();
    }

    // Mata de verdade, sem salvar progresso se o noclip foi usado.
    void morrer(PlayerObject* player, GameObject* object) {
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

        auto regra = this->atualizarTrecho();
        bool mesmoContato = m_fields->tocando || m_fields->tocava;
        m_fields->tocando = true;

        // continuar encostado no mesmo obstaculo nao gasta outra morte
        if (mesmoContato) return;

        if (m_fields->usadas < regra.mortes) {
            m_fields->usadas++;
            m_fields->usouNoclip = true;
            this->atualizarTexto();
            return;  // noclip: sobrevive
        }

        this->morrer(player, object);
    }

    void levelComplete() {
        bool teste = m_isTestMode;
        if (m_fields->usouNoclip) m_isTestMode = true;
        PlayLayer::levelComplete();
        m_isTestMode = teste;
    }
};

class $modify(LimitePauseLayer, PauseLayer) {
    static char const* rotulo() {
        return Mod::get()->getSettingValue<bool>("ativado") ? "Noclip: ON" : "Noclip: OFF";
    }

    void customSetup() {
        PauseLayer::customSetup();

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        auto win = CCDirector::get()->getWinSize();

        auto criar = [&](char const* nome, float y, SEL_MenuHandler acao) {
            auto sprite = ButtonSprite::create(nome);
            sprite->setScale(0.5f);
            auto botao = CCMenuItemSpriteExtra::create(sprite, this, acao);
            botao->setPosition({win.width - 55.f, y});
            menu->addChild(botao);
        };
        criar(rotulo(), 70.f, menu_selector(LimitePauseLayer::alternar));
        criar("Mortes", 45.f, menu_selector(LimitePauseLayer::abrirRegras));
        criar("Contador", 20.f, menu_selector(LimitePauseLayer::abrirContador));

        this->addChild(menu, 100);
    }

    void alternar(CCObject* sender) {
        bool ligado = Mod::get()->getSettingValue<bool>("ativado");
        Mod::get()->setSettingValue<bool>("ativado", !ligado);

        auto botao = static_cast<CCMenuItemSpriteExtra*>(sender);
        static_cast<ButtonSprite*>(botao->getNormalImage())->setString(rotulo());
        atualizarContador();
    }

    void abrirRegras(CCObject*) {
        if (auto popup = SavesPopup::create()) popup->show();
    }

    void abrirContador(CCObject*) {
        if (auto popup = ContadorPopup::create()) popup->show();
    }
};

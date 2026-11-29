#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include "rules.hpp"

using namespace geode::prelude;

class $modify(LimitePlayLayer, PlayLayer) {
    struct Fields {
        int trecho = -1;        // inicio do trecho atual
        int usadas = 0;         // mortes gastas neste trecho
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
        auto regras = lerRegras(Mod::get()->getSettingValue<std::string>("regras"));
        auto regra = regraAtual(regras, this->getCurrentPercent());
        if (regra.inicio != m_fields->trecho) {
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
        texto->setString(fmt::format("Mortes restantes: {}/{}", restam, regra.mortes).c_str());
    }

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;

        auto win = CCDirector::get()->getWinSize();
        auto texto = CCLabelBMFont::create("", "bigFont.fnt");
        texto->setScale(0.35f);
        texto->setOpacity(180);
        texto->setAnchorPoint({0.f, 1.f});
        texto->setPosition({8.f, win.height - 8.f});
        this->addChild(texto, 1000);
        m_fields->texto = texto;
        return true;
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

        auto spriteLiga = ButtonSprite::create(rotulo());
        spriteLiga->setScale(0.5f);
        auto liga = CCMenuItemSpriteExtra::create(
            spriteLiga, this, menu_selector(LimitePauseLayer::alternar));
        liga->setPosition({win.width - 55.f, 45.f});
        menu->addChild(liga);

        auto spriteRegras = ButtonSprite::create("Regras");
        spriteRegras->setScale(0.5f);
        auto regras = CCMenuItemSpriteExtra::create(
            spriteRegras, this, menu_selector(LimitePauseLayer::abrirRegras));
        regras->setPosition({win.width - 55.f, 20.f});
        menu->addChild(regras);

        this->addChild(menu, 100);
    }

    void alternar(CCObject* sender) {
        bool ligado = Mod::get()->getSettingValue<bool>("ativado");
        Mod::get()->setSettingValue<bool>("ativado", !ligado);

        auto botao = static_cast<CCMenuItemSpriteExtra*>(sender);
        static_cast<ButtonSprite*>(botao->getNormalImage())->setString(rotulo());
    }

    void abrirRegras(CCObject*) {
        openSettingsPopup(Mod::get());
    }
};

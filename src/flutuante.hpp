#pragma once
#include <Geode/ui/OverlayManager.hpp>
#include "extras.hpp"

// Janela principal, com tudo do mod
class HubPopup : public BasePopup {
protected:
    bool configurar() {
        if (!montar(260.f, 250.f, "Better Noclip")) return false;
        this->setID("hub"_spr);
        this->desenhar();
        return true;
    }

    void desenhar() {
        m_botoes->removeAllChildren();
        m_textos->removeAllChildren();
        bool ligado = Mod::get()->getSettingValue<bool>("ativado");

        item(ligado ? "Noclip: ON" : "Noclip: OFF", 185.f, [this] {
            Mod::get()->setSettingValue<bool>("ativado",
                !Mod::get()->getSettingValue<bool>("ativado"));
            atualizarContador();
            Loader::get()->queueInMainThread([self = Ref<HubPopup>(this)] {
                self->desenhar();
            });
        });
        item("Limites", 148.f, [] { if (auto p = SavesPopup::create()) p->show(); });
        item("Tint", 111.f, [] { if (auto p = TintPopup::create()) p->show(); });
        item("Contador", 74.f, [] { if (auto p = ContadorPopup::create()) p->show(); });
        item("Progresso", 37.f, [] { if (auto p = ProgressoPopup::create()) p->show(); });
    }

    void item(char const* nome, float y, geode::Function<void()> acao) {
        faixa(25.f, y, 210.f, 32.f, {0, 0, 0, 90});
        botao(nome, 130.f, y, std::move(acao));
    }

public:
    static HubPopup* create() {
        auto popup = new HubPopup();
        if (popup->configurar()) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }
};

// Botao arrastavel que fica por cima de tudo
class BotaoFlutuante : public CCNode, public CCTargetedTouchDelegate {
protected:
    CCPoint m_inicioToque;
    CCPoint m_inicioPos;
    bool m_arrastou = false;

    bool init() override {
        if (!CCNode::init()) return false;
        auto sprite = ButtonSprite::create("BN");
        sprite->setScale(0.8f);
        auto tamanho = sprite->getScaledContentSize();
        this->setContentSize(tamanho);
        this->setAnchorPoint({0.5f, 0.5f});
        sprite->setPosition({tamanho.width / 2, tamanho.height / 2});
        this->addChild(sprite);

        auto win = CCDirector::get()->getWinSize();
        this->setPosition({
            win.width * valor("botao-x", 6) / 100.f,
            win.height * valor("botao-y", 60) / 100.f
        });
        // prioridade alta para receber o toque antes do jogo e das janelas
        CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(this, -1000, true);
        return true;
    }

public:
    static BotaoFlutuante* create() {
        auto node = new BotaoFlutuante();
        if (node->init()) {
            node->autorelease();
            return node;
        }
        delete node;
        return nullptr;
    }

    void soltarToques() {
        CCDirector::get()->getTouchDispatcher()->removeDelegate(this);
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (!this->isVisible() || !this->getParent()) return false;
        auto ponto = this->getParent()->convertToNodeSpace(touch->getLocation());
        if (!this->boundingBox().containsPoint(ponto)) return false;
        m_inicioToque = touch->getLocation();
        m_inicioPos = this->getPosition();
        m_arrastou = false;
        return true;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        auto atual = touch->getLocation();
        float dx = atual.x - m_inicioToque.x;
        float dy = atual.y - m_inicioToque.y;
        if (std::abs(dx) + std::abs(dy) > 8.f) m_arrastou = true;
        if (!m_arrastou) return;
        auto win = CCDirector::get()->getWinSize();
        this->setPosition({
            std::clamp(m_inicioPos.x + dx, 20.f, win.width - 20.f),
            std::clamp(m_inicioPos.y + dy, 15.f, win.height - 15.f)
        });
    }

    void ccTouchEnded(CCTouch*, CCEvent*) override {
        auto win = CCDirector::get()->getWinSize();
        if (m_arrastou) {
            Mod::get()->setSavedValue<int64_t>("botao-x",
                static_cast<int64_t>(this->getPositionX() * 100 / win.width));
            Mod::get()->setSavedValue<int64_t>("botao-y",
                static_cast<int64_t>(this->getPositionY() * 100 / win.height));
            return;
        }
        auto scene = CCDirector::get()->getRunningScene();
        if (scene && scene->getChildByID("hub"_spr)) return;
        if (auto hub = HubPopup::create()) hub->show();
    }

    void ccTouchCancelled(CCTouch*, CCEvent*) override {}
};

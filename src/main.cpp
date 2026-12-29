#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
#include <string>

#include <fmt/format.h>

#include "Journal.hpp"
#include "JournalPopup.hpp"

using namespace geode::prelude;

namespace {

int percentFor(PlayLayer* layer) {
    auto* player = layer->m_player1;
    if (!player || layer->m_levelLength <= 0.f) return 0;
    return std::clamp(static_cast<int>(player->m_position.x / layer->m_levelLength * 100.f), 0, 100);
}

}

$on_mod(Loaded) {
    dpj::Journal::get().load();
}

class $modify(DpjPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay) {
        if (!PlayLayer::init(level, useReplay)) return false;
        if (level) {
            dpj::beginSession(level->m_levelName, static_cast<int>(level->m_levelID));
        }
        return true;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        auto* player = this->m_player1;
        if (!player || player->m_isLocked || player->m_isDead) return;
        dpj::onLivePercent(percentFor(this));
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        bool isPlayer1 = player && player == this->m_player1;
        bool wasDead = this->m_playerDied;
        int percent = percentFor(this);
        PlayLayer::destroyPlayer(player, object);
        if (!isPlayer1 || wasDead || !this->m_playerDied) return;
        if (this->m_player1->m_isLocked) return;
        dpj::onDeath(percent);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        dpj::onReset();
    }

    void levelComplete() {
        PlayLayer::levelComplete();
        dpj::onComplete();
        if (!this->m_isPracticeMode && Mod::get()->getSettingValue<bool>("auto-save-on-complete")) {
            dpj::saveActiveSession();
        }
    }

    void onQuit() {
        dpj::endSession();
        PlayLayer::onQuit();
    }
};

class $modify(DpjPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        auto* menu = this->getChildByIDRecursive("right-button-menu");
        if (!menu) return;
        auto* button = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("GJ_statsBtn_001.png"),
            this,
            menu_selector(DpjPauseLayer::onJournalButton)
        );
        button->setID("journal-button"_spr);
        menu->addChild(button);
        menu->updateLayout();
    }

    void onJournalButton(CCObject*) {
        auto& current = dpj::session();
        if (Mod::get()->getSettingValue<bool>("ask-on-pause") && current.hasUnsaved()) {
            std::string level = current.levelName.empty() ? "this level" : current.levelName;
            geode::createQuickPopup(
                "Save Progress",
                fmt::format("Save your <cy>{}%</c> progress on <cg>{}</c> to the journal?", current.bestPercent, level),
                "No",
                "Yes",
                [](FLAlertLayer*, bool save) {
                    if (save) {
                        dpj::saveActiveSession();
                    } else {
                        dpj::session().markHandled();
                    }
                    dpj::openJournal();
                }
            );
            return;
        }
        dpj::openJournal();
    }
};

#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>

#include <algorithm>
#include <string>

#include <fmt/format.h>

#include "../Journal.hpp"
#include "../Session.hpp"
#include "../ui/StatsPopup.hpp"

using namespace geode::prelude;

class $modify(DpjPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        this->addJournalButton();
    }

    void addJournalButton() {
        auto* menu = typeinfo_cast<CCMenu*>(this->getChildByIDRecursive("right-button-menu"));
        bool fallback = false;
        if (!menu) {
            menu = CCMenu::create();
            menu->setID("journal-button-menu"_spr);
            menu->setPosition({0.f, 0.f});
            fallback = true;
        }

        auto* statsSprite = CCSprite::createWithSpriteFrameName("GJ_statsBtn_001.png");
        if (!statsSprite) return;
        statsSprite->setID("journal-button-sprite"_spr);

        bool showUnsavedBadge = Mod::get()->getSettingValue<bool>("show-unsaved-badge");
        if (showUnsavedBadge && dpj::session().hasUnsavedSessionProgress) {
            if (auto* dot = CCSprite::createWithSpriteFrameName("uiDot_001.png")) {
                dot->setID("unsaved-progress-dot"_spr);
                dot->setColor({90, 255, 120});
                dot->setScale(1.15f);
                dot->setPosition({
                    statsSprite->getContentSize().width * 0.82f,
                    statsSprite->getContentSize().height * 0.82f
                });
                statsSprite->addChild(dot, 2);
            }
        }

        auto* button = CCMenuItemExt::createSpriteExtra(statsSprite, [this](CCMenuItemSpriteExtra*) {
            this->openJournal();
        });
        button->setID("daily-progress-journal-button"_spr);
        menu->addChild(button);

        if (fallback) {
            auto winSize = CCDirector::sharedDirector()->getWinSize();
            menu->setPosition({winSize.width - 36.f, winSize.height * 0.5f + 70.f});
            if (this->m_mainLayer) {
                this->m_mainLayer->addChild(menu, 20);
            } else {
                this->addChild(menu, 20);
            }
        } else {
            menu->updateLayout();
        }
    }

    void openJournal() {
        dpj::syncLiveProgress();
        auto& s = dpj::session();
        bool askOnPause = Mod::get()->getSettingValue<bool>("ask-on-pause");
        if (askOnPause && s.active && s.hasUnsavedSessionProgress) {
            this->showSavePrompt();
            return;
        }
        if (auto* popup = dpj::StatsPopup::create()) {
            popup->show();
        }
    }

    void showSavePrompt() {
        auto& s = dpj::session();
        auto& journal = dpj::Journal::get();
        if (!journal.loaded()) journal.load();

        auto* existing = journal.findFolderForLevel(s.levelID, s.levelName);
        std::string folderName = existing
            ? existing->name
            : (s.levelName.empty() ? "Unnamed Level" : s.levelName);
        std::string levelName = s.levelName.empty() ? "Unknown Level" : s.levelName;
        int best = std::clamp(s.bestPercent, 0, 100);

        auto runs = dpj::significantRunPercents(s, 3);
        std::string runsText;
        for (size_t i = 0; i < runs.size(); ++i) {
            if (i > 0) runsText += ", ";
            runsText += fmt::format("{}%", runs[i]);
        }

        std::string content = fmt::format(
            "You reached <cy>{}%</c> today on <cg>{}</c>",
            best, levelName
        );
        if (!runsText.empty()) {
            content += fmt::format(" (Runs: {}).", runsText);
        } else {
            content += ".";
        }
        content += fmt::format(
            "\nSave this daily progress to folder '<cg>{}</c>'?",
            folderName
        );

        geode::createQuickPopup("Save Progress", content, "No", "Yes",
            [](FLAlertLayer*, bool confirmed) {
                if (!confirmed) {
                    dpj::clearUnsavedProgress();
                    return;
                }

                dpj::syncLiveProgress();
                auto& live = dpj::session();
                auto& store = dpj::Journal::get();
                if (!store.loaded()) store.load();

                if (auto* folder = store.getOrCreateLevelFolder(live.levelName, live.levelID)) {
                    store.saveSession(live, *folder);
                    store.save();
                    dpj::markSessionSaved();
                    Notification::create(
                        "Saved to folder " + folder->name + "!",
                        NotificationIcon::Success,
                        2.5f
                    )->show();
                }

                if (auto* popup = dpj::StatsPopup::create()) {
                    popup->show();
                }
            });
    }
};

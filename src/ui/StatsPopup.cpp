#include "StatsPopup.hpp"

#include "NewFolderPopup.hpp"
#include "../Journal.hpp"
#include "../Session.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include <fmt/format.h>

#include <Geode/ui/NineSlice.hpp>

using namespace geode::prelude;

namespace dpj {
namespace {

Label* addPlainLabel(
    CCNode* parent,
    std::string const& text,
    float scale,
    ccColor3B color,
    CCPoint position,
    CCPoint anchor = {0.5f, 0.5f}
) {
    auto* label = Label::create(text, "bigFont.fnt");
    if (!label) return nullptr;
    label->setScale(scale);
    label->setColor(color);
    label->setAnchorPoint(anchor);
    label->setPosition(position);
    parent->addChild(label);
    return label;
}

Label* addRichLabel(
    CCNode* parent,
    std::string const& text,
    float scale,
    ccColor3B color,
    CCPoint position,
    CCPoint anchor = {0.5f, 0.5f}
) {
    auto* label = Label::createRich(text, "bigFont.fnt");
    if (!label) return nullptr;
    label->setScale(scale);
    label->setColor(color);
    label->setAnchorPoint(anchor);
    label->setPosition(position);
    parent->addChild(label);
    return label;
}

CCLayerColor* addRect(
    CCNode* parent,
    float x,
    float y,
    float width,
    float height,
    ccColor4B color,
    int zOrder = 0
) {
    auto* rect = CCLayerColor::create(color, width, height);
    rect->setPosition({x, y});
    parent->addChild(rect, zOrder);
    return rect;
}

NineSlice* addCard(
    CCNode* parent,
    float x,
    float y,
    float width,
    float height,
    ccColor3B color = {0, 0, 0},
    GLubyte opacity = 75,
    int zOrder = 0
) {
    auto* card = NineSlice::create("square02b_001.png");
    if (!card) return nullptr;
    card->setContentSize({width, height});
    card->setAnchorPoint({0.f, 0.f});
    card->setPosition({x, y});
    card->setColor(color);
    card->setOpacity(opacity);
    parent->addChild(card, zOrder);
    return card;
}

ccColor3B heatColor(float t) {
    t = std::clamp(t, 0.f, 1.f);
    const ccColor3B green{80, 205, 100};
    const ccColor3B yellow{250, 208, 72};
    const ccColor3B red{232, 64, 56};
    auto lerp = [](ccColor3B a, ccColor3B b, float k) -> ccColor3B {
        return ccColor3B{
            static_cast<GLubyte>(a.r + (b.r - a.r) * k),
            static_cast<GLubyte>(a.g + (b.g - a.g) * k),
            static_cast<GLubyte>(a.b + (b.b - a.b) * k)
        };
    };
    if (t < 0.5f) {
        return lerp(green, yellow, t / 0.5f);
    }
    return lerp(yellow, red, (t - 0.5f) / 0.5f);
}

std::string truncateText(std::string const& text, size_t maxLength) {
    if (text.size() <= maxLength) return text;
    if (maxLength <= 3) return text.substr(0, maxLength);
    return text.substr(0, maxLength - 3) + "...";
}

std::string formatEntryRuns(JournalEntry const& entry, size_t maxCount) {
    std::string out;
    size_t shown = 0;
    for (auto const& run : entry.runs) {
        if (shown >= maxCount) break;
        if (run.toPercent - run.fromPercent < 1) continue;
        if (!out.empty()) out += ", ";
        out += fmt::format("{}% -> {}%{}", run.fromPercent, run.toPercent, run.practice ? " (P)" : "");
        ++shown;
    }
    if (out.empty() && entry.bestPercent >= 1) {
        out = fmt::format("0% -> {}%", entry.bestPercent);
    }
    return out.empty() ? "none" : out;
}

} // namespace

StatsPopup* StatsPopup::create() {
    auto* ret = new StatsPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool StatsPopup::init() {
    if (!Popup::init(460.f, 268.f, "GJ_square01.png")) return false;
    this->setTitle("Daily Progress Journal");

    if (!Journal::get().loaded()) {
        Journal::get().load();
    }
    dpj::syncLiveProgress();

    m_sessionTab = CCNode::create();
    m_sessionTab->setPosition({0.f, 0.f});
    m_mainLayer->addChild(m_sessionTab, 2);

    m_journalTab = CCNode::create();
    m_journalTab->setPosition({0.f, 0.f});
    m_mainLayer->addChild(m_journalTab, 2);

    auto makeTab = [this](char const* text, cocos2d::SEL_MenuHandler callback, float x) -> CCMenuItemSpriteExtra* {
        auto* spr = ButtonSprite::create(text, "bigFont.fnt", "GJ_button_04.png", 0.52f);
        auto* item = CCMenuItemSpriteExtra::create(spr, this, callback);
        item->setPosition({x, 212.f});
        m_buttonMenu->addChild(item, 2);
        return item;
    };

    // 230 is the horizontal center of the 460-wide popup: tabs sit at center -95 and center +95.
    auto* sessionTabItem = makeTab("Current Session", menu_selector(StatsPopup::onTabSession), 135.f);
    auto* journalTabItem = makeTab("Folders & History", menu_selector(StatsPopup::onTabJournal), 325.f);
    m_tabSessionBtn = sessionTabItem;
    m_tabJournalBtn = journalTabItem;
    m_tabSessionSpr = sessionTabItem->getNormalImage();
    m_tabJournalSpr = journalTabItem->getNormalImage();

    auto makeButton = [this](char const* text, char const* bg, cocos2d::SEL_MenuHandler callback, float x) -> CCMenuItemSpriteExtra* {
        auto* spr = ButtonSprite::create(text, "bigFont.fnt", bg, 0.55f);
        auto* item = CCMenuItemSpriteExtra::create(spr, this, callback);
        item->setPosition({x, 30.f});
        m_buttonMenu->addChild(item, 2);
        return item;
    };

    m_saveBtn = makeButton("Save to Folder", "GJ_button_01.png", menu_selector(StatsPopup::onSaveSession), 105.f);
    m_newFolderBtn = makeButton("+ New Folder", "GJ_button_01.png", menu_selector(StatsPopup::onNewFolder), 105.f);
    m_backBtn = makeButton("Back", "GJ_button_04.png", menu_selector(StatsPopup::onBackToFolders), 105.f);
    m_copyBtn = makeButton("Copy Journal", "GJ_button_04.png", menu_selector(StatsPopup::onCopyDiary), 355.f);

    this->rebuildAll();
    return true;
}

void StatsPopup::clearNode(cocos2d::CCNode* node) {
    if (node) node->removeAllChildren();
}

void StatsPopup::rebuildAll() {
    if (m_tab == Tab::Session) {
        m_sessionTab->setVisible(true);
        m_journalTab->setVisible(false);
        this->rebuildSessionTab();
    } else {
        m_sessionTab->setVisible(false);
        m_journalTab->setVisible(true);
        this->rebuildJournalTab();
    }
    this->updateTabButtons();
    this->updateBottomButtons();
}

void StatsPopup::updateTabButtons() {
    if (auto* spr = typeinfo_cast<ButtonSprite*>(m_tabSessionSpr)) {
        spr->updateBGImage(m_tab == Tab::Session ? "GJ_button_01.png" : "GJ_button_04.png");
    }
    if (auto* spr = typeinfo_cast<ButtonSprite*>(m_tabJournalSpr)) {
        spr->updateBGImage(m_tab == Tab::Journal ? "GJ_button_01.png" : "GJ_button_04.png");
    }
}

void StatsPopup::updateBottomButtons() {
    auto setItemVisible = [](cocos2d::CCNode* node, bool visible) {
        if (!node) return;
        node->setVisible(visible);
        if (auto* item = typeinfo_cast<CCMenuItem*>(node)) {
            item->setEnabled(visible);
        }
    };

    bool sessionTab = m_tab == Tab::Session;
    bool journalTab = m_tab == Tab::Journal;
    bool detail = journalTab && m_openFolder >= 0;

    setItemVisible(m_saveBtn, sessionTab);
    setItemVisible(m_newFolderBtn, journalTab && !detail);
    setItemVisible(m_backBtn, detail);
    setItemVisible(m_copyBtn, true);
}

void StatsPopup::rebuildSessionTab() {
    this->clearNode(m_sessionTab);
    auto& s = dpj::session();

    // ---------- Top card: level header, today's best, death map ----------
    addCard(m_sessionTab, 18.f, 134.f, 424.f, 58.f, {0, 0, 0}, 75);

    std::string levelName = s.levelName.empty() ? "No active session" : s.levelName;
    addPlainLabel(m_sessionTab, "Level: " + truncateText(levelName, 26), 0.38f, {255, 224, 130}, {32.f, 180.f}, {0.f, 0.5f});
    addRichLabel(
        m_sessionTab,
        fmt::format("Today's Best: <cy>{}%</c>", std::clamp(s.bestPercent, 0, 100)),
        0.36f,
        {240, 242, 250},
        {428.f, 180.f},
        {1.f, 0.5f}
    );
    addPlainLabel(m_sessionTab, "Death Map (0% -> 100%)", 0.30f, {190, 196, 214}, {32.f, 164.f}, {0.f, 0.5f});

    int buckets[20] = {};
    int maxCount = 0;
    for (int i = 0; i < 100; ++i) {
        int bucket = i / 5;
        buckets[bucket] += s.deathMap[i];
        maxCount = std::max(maxCount, buckets[bucket]);
    }

    const float barX = 54.f;
    const float barY = 141.f;
    const float barW = 352.f;
    const float barH = 16.f;

    // Thin frame around the colored bar.
    addRect(m_sessionTab, barX, barY, barW, barH, {255, 255, 255, 65}, 1);
    addRect(m_sessionTab, barX + 1.f, barY + 1.f, barW - 2.f, barH - 2.f, {0, 0, 0, 150}, 2);

    const float innerX = barX + 2.f;
    const float innerY = barY + 2.f;
    const float innerW = barW - 4.f;
    const float innerH = barH - 4.f;
    const float gap = 1.f;
    const float segmentW = (innerW - gap * 19.f) / 20.f;
    for (int i = 0; i < 20; ++i) {
        float t = maxCount > 0 ? static_cast<float>(buckets[i]) / static_cast<float>(maxCount) : 0.f;
        ccColor3B color = heatColor(t);
        GLubyte alpha = buckets[i] > 0
            ? static_cast<GLubyte>(std::min(255.f, 160.f + 95.f * t))
            : static_cast<GLubyte>(110);
        addRect(m_sessionTab, innerX + i * (segmentW + gap), innerY, segmentW, innerH,
            {color.r, color.g, color.b, alpha}, 3);
    }
    addPlainLabel(m_sessionTab, "0%", 0.26f, {200, 206, 224}, {39.f, 149.f});
    addPlainLabel(m_sessionTab, "100%", 0.26f, {200, 206, 224}, {423.f, 149.f});

    // ---------- Middle-left card: session stats & Top 3 Chokepoints ----------
    addCard(m_sessionTab, 18.f, 58.f, 240.f, 74.f, {0, 0, 0}, 75);
    addPlainLabel(m_sessionTab, "Session Stats", 0.32f, {255, 224, 130}, {30.f, 121.f}, {0.f, 0.5f});

    addRect(m_sessionTab, 30.f, 102.f, 4.f, 12.f, {90, 220, 130, 235}, 1);
    addPlainLabel(m_sessionTab, fmt::format("Valid Attempts: {} / {}", s.validAttempts, s.totalAttempts),
        0.30f, {240, 242, 250}, {40.f, 108.f}, {0.f, 0.5f});

    int critical = dpj::mostCriticalGameMode(s);
    std::string criticalText = "Critical Gamemode: none";
    if (critical >= 0) {
        int criticalDeaths = s.deathsByMode[critical];
        criticalText = fmt::format("Critical Gamemode: {} ({} {})",
            dpj::gameModeName(critical), criticalDeaths, criticalDeaths == 1 ? "death" : "deaths");
    }
    addRect(m_sessionTab, 30.f, 86.f, 4.f, 12.f, {110, 170, 255, 235}, 1);
    addPlainLabel(m_sessionTab, truncateText(criticalText, 36), 0.29f, {240, 242, 250}, {40.f, 92.f}, {0.f, 0.5f});

    std::vector<std::pair<int, int>> chokes;
    for (int i = 0; i < 20; ++i) {
        if (buckets[i] > 0) chokes.push_back({i, buckets[i]});
    }
    std::sort(chokes.begin(), chokes.end(), [](auto const& a, auto const& b) {
        if (a.second != b.second) return a.second > b.second;
        return a.first < b.first;
    });

    std::string chokeLine;
    for (size_t i = 0; i < chokes.size() && i < 3; ++i) {
        if (!chokeLine.empty()) chokeLine += " | ";
        int count = chokes[i].second;
        chokeLine += fmt::format("{}% ({} {})", chokes[i].first * 5, count, count == 1 ? "death" : "deaths");
    }
    if (chokeLine.empty()) chokeLine = "No chokepoints recorded";

    addRect(m_sessionTab, 30.f, 71.f, 4.f, 12.f, {255, 170, 80, 235}, 1);
    addPlainLabel(m_sessionTab, "Top 3 Chokepoints:", 0.29f, {255, 224, 130}, {40.f, 77.f}, {0.f, 0.5f});
    addPlainLabel(m_sessionTab, truncateText(chokeLine, 40), 0.27f, {230, 234, 246}, {40.f, 65.f}, {0.f, 0.5f});

    // ---------- Middle-right card: Today's Top Runs ----------
    addCard(m_sessionTab, 266.f, 58.f, 176.f, 74.f, {0, 0, 0}, 75);
    addPlainLabel(m_sessionTab, "Today's Top Runs:", 0.32f, {255, 224, 130}, {278.f, 121.f}, {0.f, 0.5f});

    auto top = dpj::topRuns(s, 3);
    if (top.empty()) {
        addPlainLabel(m_sessionTab, "No runs recorded", 0.30f, {190, 196, 214}, {278.f, 104.f}, {0.f, 0.5f});
    } else {
        const ccColor4B medalColors[3] = {
            {255, 213, 96, 240},
            {200, 208, 226, 240},
            {214, 154, 96, 240}
        };
        for (size_t i = 0; i < top.size() && i < 3; ++i) {
            float rowY = 103.f - static_cast<float>(i) * 16.f;
            auto const& run = top[i];
            addRect(m_sessionTab, 278.f, rowY - 5.f, 3.f, 10.f, medalColors[i], 1);
            std::string runText = fmt::format("{}% -> {}%{}",
                run.fromPercent, run.toPercent, run.practice ? " (P)" : "");
            addPlainLabel(m_sessionTab, truncateText(runText, 22), 0.30f, {240, 242, 250}, {286.f, rowY}, {0.f, 0.5f});
        }
    }
}

void StatsPopup::rebuildJournalTab() {
    m_scroll = nullptr;
    this->clearNode(m_journalTab);

    auto& journal = Journal::get();

    // Outer dark rounded container for the scroll area.
    addCard(m_journalTab, 18.f, 58.f, 424.f, 134.f, {0, 0, 0}, 75);

    if (m_openFolder < 0) {
        if (journal.folders().empty()) {
            addPlainLabel(m_journalTab, "No saved folders.", 0.38f, {230, 234, 246}, {230.f, 130.f});
            addPlainLabel(m_journalTab, "Save a session or create a new folder.", 0.30f, {185, 192, 214}, {230.f, 110.f});
            return;
        }

        const float listW = 404.f;
        const float listH = 116.f;
        const float rowW = 392.f;
        const float rowH = 36.f;
        const float gap = 4.f;
        const float rowX = (listW - rowW) * 0.5f;
        const float clickableW = rowW - 45.f; // reserve the right 45 px exclusively for the red X

        m_scroll = ScrollLayer::create({listW, listH});
        m_scroll->setPosition({230.f, 125.f});
        m_journalTab->addChild(m_scroll, 2);

        size_t folderCount = journal.folders().size();
        float total = folderCount * rowH + (folderCount > 1 ? (folderCount - 1) * gap : 0.f);
        float contentH = std::max(listH, total);
        m_scroll->m_contentLayer->setContentSize({listW, contentH});

        auto* rowClickMenu = CCMenu::create();
        rowClickMenu->setPosition({0.f, 0.f});
        rowClickMenu->setZOrder(5);

        auto* deleteMenu = CCMenu::create();
        deleteMenu->setPosition({0.f, 0.f});
        deleteMenu->setZOrder(15);

        for (size_t i = 0; i < folderCount; ++i) {
            auto const& folder = journal.folders()[i];
            float rowBottom = contentH - static_cast<float>(i) * (rowH + gap) - rowH;
            float rowCenterY = rowBottom + rowH * 0.5f;

            addCard(m_scroll->m_contentLayer, rowX, rowBottom, rowW, rowH, {22, 28, 46}, 225, 0);

            if (auto* icon = CCSprite::createWithSpriteFrameName("gj_folderBtn_001.png")) {
                icon->setScale(0.58f);
                icon->setPosition({rowX + 20.f, rowCenterY});
                m_scroll->m_contentLayer->addChild(icon, 1);
            }

            addPlainLabel(m_scroll->m_contentLayer, truncateText(folder.name, 12), 0.36f, {255, 240, 190},
                {rowX + 38.f, rowCenterY}, {0.f, 0.5f});
            addPlainLabel(m_scroll->m_contentLayer,
                fmt::format("{} {}", folder.entries.size(), folder.entries.size() == 1 ? "save" : "saves"),
                0.30f, {205, 214, 234}, {rowX + 260.f, rowCenterY}, {1.f, 0.5f});
            addPlainLabel(m_scroll->m_contentLayer, fmt::format("Best: {}%", journal.folderBest(folder)), 0.32f, {255, 224, 130},
                {rowX + rowW - 50.f, rowCenterY}, {1.f, 0.5f});

            // Clickable row area stops 45 px before the right edge so it can never intercept the red X.
            auto* hit = CCNode::create();
            hit->setContentSize({clickableW, rowH});
            auto* rowItem = CCMenuItemSpriteExtra::create(hit, this, menu_selector(StatsPopup::onOpenFolder));
            rowItem->setTag(static_cast<int>(i));
            rowItem->setPosition({rowX + clickableW * 0.5f, rowCenterY});
            rowClickMenu->addChild(rowItem, 1);

            if (auto* deleteSpr = CCSprite::createWithSpriteFrameName("GJ_deleteBtn_001.png")) {
                deleteSpr->setScale(0.65f);
                auto* deleteItem = CCMenuItemSpriteExtra::create(deleteSpr, this, menu_selector(StatsPopup::onDeleteFolder));
                deleteItem->setTag(static_cast<int>(i));
                deleteItem->setPosition({rowX + rowW - 22.f, rowCenterY});
                deleteMenu->addChild(deleteItem, 2);
            }
        }

        m_scroll->m_contentLayer->addChild(rowClickMenu, 5);
        m_scroll->m_contentLayer->addChild(deleteMenu, 15);
        m_scroll->scrollToTop();
        return;
    }

    if (m_openFolder >= static_cast<int>(journal.folders().size())) {
        m_openFolder = -1;
        this->rebuildJournalTab();
        return;
    }

    auto& folder = journal.folders()[m_openFolder];
    addPlainLabel(m_journalTab,
        fmt::format("{}  -  Best: {}%", truncateText(folder.name, 22), journal.folderBest(folder)),
        0.36f, {255, 224, 130}, {230.f, 180.f});

    if (folder.entries.empty()) {
        addPlainLabel(m_journalTab, "No saves in this folder.", 0.34f, {230, 234, 246}, {230.f, 125.f});
        return;
    }

    std::vector<int> order(folder.entries.size());
    for (size_t i = 0; i < order.size(); ++i) {
        order[i] = static_cast<int>(i);
    }
    // Entries are stored newest first, so equal timestamps keep the lower index on top.
    std::sort(order.begin(), order.end(), [&folder](int a, int b) {
        auto const& ea = folder.entries[a];
        auto const& eb = folder.entries[b];
        if (ea.timestamp != eb.timestamp) return ea.timestamp > eb.timestamp;
        return a < b;
    });

    const float listW = 404.f;
    const float listH = 102.f;
    const float rowW = 392.f;
    const float rowH = 46.f;
    const float gap = 4.f;
    const float rowX = (listW - rowW) * 0.5f;

    m_scroll = ScrollLayer::create({listW, listH});
    m_scroll->setPosition({230.f, 120.f});
    m_journalTab->addChild(m_scroll, 2);

    float total = order.size() * rowH + (order.size() > 1 ? (order.size() - 1) * gap : 0.f);
    float contentH = std::max(listH, total);
    m_scroll->m_contentLayer->setContentSize({listW, contentH});

    auto* trashMenu = CCMenu::create();
    trashMenu->setPosition({0.f, 0.f});
    trashMenu->setZOrder(15);

    for (size_t pos = 0; pos < order.size(); ++pos) {
        int entryIndex = order[pos];
        auto const& entry = folder.entries[entryIndex];
        float rowBottom = contentH - static_cast<float>(pos) * (rowH + gap) - rowH;
        float rowCenterY = rowBottom + rowH * 0.5f;

        addCard(m_scroll->m_contentLayer, rowX, rowBottom, rowW, rowH, {22, 28, 46}, 225, 0);

        std::string line1 = fmt::format("{} {}  |  Best: {}%{}",
            entry.date, entry.time, entry.bestPercent, entry.completed ? "  [COMPLETED]" : "");
        std::string line2 = fmt::format("Runs: {}  |  Attempts: {}/{}",
            formatEntryRuns(entry, 4), entry.validAttempts, entry.totalAttempts);
        line2 = truncateText(line2, 58);

        addPlainLabel(m_scroll->m_contentLayer, line1, 0.34f, {255, 240, 190},
            {rowX + 12.f, rowBottom + rowH - 14.f}, {0.f, 0.5f});
        addPlainLabel(m_scroll->m_contentLayer, line2, 0.28f, {210, 218, 236},
            {rowX + 12.f, rowBottom + 14.f}, {0.f, 0.5f});

        if (auto* trashSpr = CCSprite::createWithSpriteFrameName("GJ_trashBtn_001.png")) {
            trashSpr->setScale(0.55f);
            auto* trashItem = CCMenuItemSpriteExtra::create(trashSpr, this, menu_selector(StatsPopup::onDeleteEntry));
            trashItem->setTag(entryIndex);
            trashItem->setPosition({rowX + rowW - 22.f, rowCenterY});
            trashMenu->addChild(trashItem, 2);
        }
    }

    m_scroll->m_contentLayer->addChild(trashMenu, 15);
    m_scroll->scrollToTop();
}

void StatsPopup::onTabSession(CCObject*) {
    m_tab = Tab::Session;
    m_openFolder = -1;
    this->rebuildAll();
}

void StatsPopup::onTabJournal(CCObject*) {
    m_tab = Tab::Journal;
    m_openFolder = -1;
    this->rebuildAll();
}

void StatsPopup::onSaveSession(CCObject*) {
    dpj::syncLiveProgress();
    auto& s = dpj::session();
    auto& journal = Journal::get();
    if (!journal.loaded()) journal.load();

    auto* folder = journal.getOrCreateLevelFolder(s.levelName, s.levelID);
    if (!folder) return;

    journal.saveSession(s, *folder);
    journal.save();
    dpj::markSessionSaved();

    Notification::create(
        "Saved to folder " + folder->name + "!",
        NotificationIcon::Success,
        2.5f
    )->show();

    this->rebuildAll();
}

void StatsPopup::onNewFolder(CCObject*) {
    auto popup = NewFolderPopup::create([this](std::string const& name, bool saveNow) -> bool {
        auto& journal = Journal::get();
        auto* folder = journal.createFolder(name, 0);
        if (!folder) return false;

        if (saveNow) {
            dpj::syncLiveProgress();
            journal.saveSession(dpj::session(), *folder);
            dpj::markSessionSaved();
            Notification::create(
                "Saved to folder " + folder->name + "!",
                NotificationIcon::Success,
                2.5f
            )->show();
        }
        journal.save();

        m_openFolder = -1;
        m_tab = Tab::Journal;
        this->rebuildAll();
        return true;
    });
    if (popup) {
        popup->show();
    }
}

void StatsPopup::onOpenFolder(CCObject* sender) {
    auto* item = typeinfo_cast<CCMenuItem*>(sender);
    if (!item) return;
    int index = item->getTag();
    auto& folders = Journal::get().folders();
    if (index < 0 || index >= static_cast<int>(folders.size())) {
        m_openFolder = -1;
    } else {
        m_openFolder = index;
    }
    this->rebuildJournalTab();
    this->updateBottomButtons();
}

void StatsPopup::onBackToFolders(CCObject*) {
    m_openFolder = -1;
    this->rebuildJournalTab();
    this->updateBottomButtons();
}

void StatsPopup::onDeleteEntry(CCObject* sender) {
    auto* item = typeinfo_cast<CCMenuItem*>(sender);
    if (!item) return;
    Journal::get().deleteEntry(m_openFolder, item->getTag());
    Journal::get().save();
    this->rebuildJournalTab();
    this->updateBottomButtons();
}

void StatsPopup::onDeleteFolder(CCObject* sender) {
    auto* item = typeinfo_cast<CCMenuItem*>(sender);
    if (!item) return;
    int folderIndex = item->getTag();
    auto& folders = Journal::get().folders();
    if (folderIndex < 0 || folderIndex >= static_cast<int>(folders.size())) return;

    std::string folderName = folders[folderIndex].name;
    std::string content = fmt::format(
        "Are you sure you want to permanently delete '<cg>{}</c>' and all its saved entries?",
        folderName
    );

    geode::createQuickPopup("Delete Folder", content, "Cancel", "Delete",
        [this, folderIndex](FLAlertLayer*, bool btn2) {
            if (!btn2) return;
            auto& journal = Journal::get();
            journal.deleteFolder(folderIndex);
            journal.save();
            m_openFolder = -1;
            if (m_tab == Tab::Journal) {
                this->rebuildJournalTab();
                this->updateBottomButtons();
            }
        });
}

void StatsPopup::onCopyDiary(CCObject*) {
    std::string text = Journal::get().buildDiaryText(dpj::session());
    geode::utils::clipboard::write(text);
    Notification::create("Journal copied to clipboard!", NotificationIcon::Success, 2.0f)->show();
}

} // namespace dpj

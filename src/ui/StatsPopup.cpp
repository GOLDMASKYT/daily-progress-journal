#include "StatsPopup.hpp"

#include "NewFolderPopup.hpp"
#include "MoveFolderPopup.hpp"
#include "../Journal.hpp"
#include "../Session.hpp"

#include <algorithm>
#include <cctype>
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

std::string toLowerCopy(std::string value) {
    for (char& ch : value) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return value;
}

std::string formatEntryRuns(JournalEntry const& entry, size_t maxCount) {
    int minGain = minValidPercentGain();
    std::string out;
    size_t shown = 0;
    for (auto const& run : entry.runs) {
        if (shown >= maxCount) break;
        if (run.toPercent - run.fromPercent < minGain) continue;
        if (!out.empty()) out += ", ";
        out += fmt::format("{}% -> {}%{}", run.fromPercent, run.toPercent, run.practice ? " (P)" : "");
        ++shown;
    }
    if (out.empty() && entry.bestPercent >= minGain) {
        out = fmt::format("0% -> {}%", entry.bestPercent);
    }
    return out.empty() ? "none" : out;
}

std::string folderBreadcrumb(Journal const& journal, int folderIndex) {
    std::vector<std::string> names;
    int current = folderIndex;
    size_t guard = 0;
    while (current >= 0 && current < static_cast<int>(journal.folders().size())
        && guard++ <= journal.folders().size()) {
        auto const& folder = journal.folders()[current];
        names.push_back(folder.name);
        if (folder.parentId.empty()) break;
        current = journal.folderIndexById(folder.parentId);
    }
    std::reverse(names.begin(), names.end());

    std::string out;
    for (size_t i = 0; i < names.size(); ++i) {
        if (i > 0) out += " > ";
        out += names[i];
    }
    return out;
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

    // Rebuilt journal content lives in its own node so the search bar (a direct
    // child of m_journalTab) is never destroyed while the user is typing.
    m_journalBody = CCNode::create();
    m_journalBody->setPosition({0.f, 0.f});
    m_journalTab->addChild(m_journalBody, 1);

    // Centered [Search Input 270x22] + [6px gap] + [Clear X 22x22] group inside the journal card (460 wide).
    // Group width = 270 + 6 + 22 = 298 -> left edge at (460 - 298) / 2 = 81.
    m_searchInput = TextInput::create({270.f, 22.f}, "Search folder...", "bigFont.fnt");
    if (m_searchInput) {
        m_searchInput->setPosition({216.f, 177.f});
        m_searchInput->setMaxCharCount(32);
        m_searchInput->setFontScale(0.44f);
        m_searchInput->setPlaceholderScale(0.42f);
        m_searchInput->setPadding({8.f, 2.f});
        m_searchInput->setCallback([this](std::string const& value) {
            m_searchQuery = value;
            if (m_tab == Tab::Journal && m_openFolder < 0) {
                this->rebuildJournalTab();
                if (m_selectMode) {
                    this->updateBottomButtons();
                }
            }
        });
        m_searchInput->setVisible(false);
        m_journalTab->addChild(m_searchInput, 5);
    }

    auto* searchMenu = CCMenu::create();
    searchMenu->setPosition({0.f, 0.f});
    if (auto* clearSpr = CCSprite::createWithSpriteFrameName("GJ_deleteBtn_001.png")) {
        clearSpr->setScale(0.48f);
        auto* clearItem = CCMenuItemSpriteExtra::create(clearSpr, this, menu_selector(StatsPopup::onClearSearch));
        clearItem->setPosition({368.f, 177.f});
        searchMenu->addChild(clearItem, 2);
    }
    searchMenu->setVisible(false);
    m_journalTab->addChild(searchMenu, 6);
    m_searchMenu = searchMenu;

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

    // Every bottom-bar button shares the exact same compact scale (0.48 -> ~24 px height).
    constexpr float kBottomScale = 0.48f;
    auto makeButton = [this](char const* text, char const* bg, cocos2d::SEL_MenuHandler callback) -> CCMenuItemSpriteExtra* {
        auto* spr = ButtonSprite::create(text, "bigFont.fnt", bg, kBottomScale);
        auto* item = CCMenuItemSpriteExtra::create(spr, this, callback);
        item->setPosition({230.f, 30.f});
        m_buttonMenu->addChild(item, 2);
        return item;
    };

    m_saveBtn = makeButton("Save to Folder", "GJ_button_01.png", menu_selector(StatsPopup::onSaveSession));
    m_newFolderBtn = makeButton("+ New Folder", "GJ_button_01.png", menu_selector(StatsPopup::onNewFolder));
    m_backBtn = makeButton("Back", "GJ_button_04.png", menu_selector(StatsPopup::onBackToFolders));
    m_copyBtn = makeButton("Copy Journal", "GJ_button_04.png", menu_selector(StatsPopup::onCopyDiary));

    auto* selectItem = makeButton("Select", "GJ_button_04.png", menu_selector(StatsPopup::onSelectMode));
    auto* selectAllItem = makeButton("Select All", "GJ_button_04.png", menu_selector(StatsPopup::onToggleSelectAll));
    auto* deleteSelectedItem = makeButton("Delete Selected (0)", "GJ_button_06.png", menu_selector(StatsPopup::onDeleteSelected));
    m_selectBtn = selectItem;
    m_selectBtnSpr = selectItem->getNormalImage();
    m_selectAllBtn = selectAllItem;
    m_selectAllBtnSpr = selectAllItem->getNormalImage();
    m_deleteSelectedBtn = deleteSelectedItem;
    m_deleteSelectedBtnSpr = deleteSelectedItem->getNormalImage();

    this->rebuildAll();
    return true;
}

void StatsPopup::clearNode(cocos2d::CCNode* node) {
    if (node) node->removeAllChildren();
}

void StatsPopup::rebuildAll() {
    bool isSession = m_tab == Tab::Session;
    if (isSession) {
        if (m_searchInput && m_searchInput->isFocused()) {
            m_searchInput->unfocus();
        }
        m_sessionTab->setVisible(true);
        m_journalTab->setVisible(false);
        this->rebuildSessionTab();
    } else {
        m_sessionTab->setVisible(false);
        m_journalTab->setVisible(true);
        this->rebuildJournalTab();
    }
    // Belt-and-braces: the session ScrollLayer must never linger over Folders & History.
    if (m_sessionScroll) {
        m_sessionScroll->setVisible(isSession);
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

void StatsPopup::exitSelectMode() {
    m_selectMode = false;
    m_selectedEntries.clear();
    m_selectedFolders.clear();
}

bool StatsPopup::isEntrySelected(int entryIndex) const {
    return std::find(m_selectedEntries.begin(), m_selectedEntries.end(), entryIndex) != m_selectedEntries.end();
}

bool StatsPopup::isFolderSelected(int folderIndex) const {
    return std::find(m_selectedFolders.begin(), m_selectedFolders.end(), folderIndex) != m_selectedFolders.end();
}

std::vector<int> StatsPopup::filteredFolderIndices() const {
    auto& journal = Journal::get();
    std::string loweredQuery = toLowerCopy(trimText(m_searchQuery));
    // Main view lists top-level folders; when inside a folder the search bar is
    // hidden and only the root scope is relevant for selection helpers.
    std::string parentId = (m_openFolder < 0) ? m_currentParentFolderId : std::string();
    std::vector<int> visible;
    for (size_t i = 0; i < journal.folders().size(); ++i) {
        auto const& folder = journal.folders()[i];
        if (folder.parentId != parentId) continue;
        if (loweredQuery.empty()
            || toLowerCopy(folder.name).find(loweredQuery) != std::string::npos) {
            visible.push_back(static_cast<int>(i));
        }
    }
    return visible;
}

void StatsPopup::updateSelectionButtons() {
    auto& journal = Journal::get();
    int total = 0;
    int selected = 0;

    if (m_openFolder < 0) {
        // Folder-list scope: selection tracks filtered folder indices.
        std::vector<int> visible = this->filteredFolderIndices();
        std::vector<int> kept;
        for (int idx : m_selectedFolders) {
            if (std::find(visible.begin(), visible.end(), idx) != visible.end()) {
                kept.push_back(idx);
            }
        }
        std::sort(kept.begin(), kept.end());
        kept.erase(std::unique(kept.begin(), kept.end()), kept.end());
        m_selectedFolders = kept;
        total = static_cast<int>(visible.size());
        selected = static_cast<int>(m_selectedFolders.size());
    } else {
        if (m_openFolder < static_cast<int>(journal.folders().size())) {
            total = static_cast<int>(journal.folders()[m_openFolder].entries.size());
        }
        m_selectedEntries.erase(
            std::remove_if(m_selectedEntries.begin(), m_selectedEntries.end(),
                [total](int idx) { return idx < 0 || idx >= total; }),
            m_selectedEntries.end()
        );
        std::sort(m_selectedEntries.begin(), m_selectedEntries.end());
        m_selectedEntries.erase(std::unique(m_selectedEntries.begin(), m_selectedEntries.end()), m_selectedEntries.end());
        selected = static_cast<int>(m_selectedEntries.size());
    }

    bool allSelected = total > 0 && selected == total;
    m_selectAllText = allSelected ? "Deselect All" : "Select All";
    m_deleteSelectedText = fmt::format("Delete Selected ({})", selected);

    if (auto* spr = typeinfo_cast<ButtonSprite*>(m_selectAllBtnSpr)) {
        spr->setString(m_selectAllText.c_str());
    }
    if (auto* spr = typeinfo_cast<ButtonSprite*>(m_deleteSelectedBtnSpr)) {
        spr->setString(m_deleteSelectedText.c_str());
    }
    if (auto* item = typeinfo_cast<CCMenuItem*>(m_deleteSelectedBtn)) {
        bool active = m_selectMode && selected > 0;
        item->setEnabled(active);
        item->setOpacity(active ? 255 : 130);
    }
    // CCMenuItem opacity does not always propagate to its ButtonSprite child: mirror it explicitly.
    if (auto* spr = typeinfo_cast<ButtonSprite*>(m_deleteSelectedBtnSpr)) {
        bool active = m_selectMode && selected > 0;
        spr->setOpacity(active ? 255 : 120);
    }
}

void StatsPopup::layoutBottomBar() {
    // Visible bottom-bar buttons in visual order, with their current caption.
    std::vector<std::pair<cocos2d::CCNode*, std::string>> items;
    auto add = [&items](cocos2d::CCNode* node, std::string const& text) {
        if (node && node->isVisible()) items.push_back({node, text});
    };

    bool sessionTab = m_tab == Tab::Session;
    bool detail = m_tab == Tab::Journal && m_openFolder >= 0;
    if (sessionTab) {
        add(m_saveBtn, "Save to Folder");
        add(m_copyBtn, "Copy Journal");
    } else if (m_selectMode) {
        add(m_selectBtn, "Cancel");
        add(m_selectAllBtn, m_selectAllText);
        add(m_deleteSelectedBtn, m_deleteSelectedText);
    } else if (detail) {
        add(m_backBtn, "Back");
        add(m_selectBtn, "Select");
        add(m_copyBtn, "Copy Journal");
    } else {
        // Folder-list order: + New Folder | Copy Journal | Select
        add(m_newFolderBtn, "+ New Folder");
        add(m_copyBtn, "Copy Journal");
        add(m_selectBtn, "Select");
    }
    if (items.empty()) return;

    constexpr float kScale = 0.48f;
    constexpr float kPopupWidth = 460.f;
    constexpr float kMargin = 18.f;
    constexpr float kDefaultGap = 16.f;
    constexpr float kMinGap = 6.f;

    std::vector<float> widths;
    widths.reserve(items.size());
    float sum = 0.f;
    for (auto const& entry : items) {
        auto* tmp = Label::create(entry.second, "bigFont.fnt");
        float w = tmp ? tmp->getContentSize().width * kScale + 16.f : 60.f;
        widths.push_back(w);
        sum += w;
    }

    float gap = kDefaultGap;
    if (items.size() > 1) {
        float maxGap = (kPopupWidth - 2.f * kMargin - sum) / static_cast<float>(items.size() - 1);
        gap = std::max(kMinGap, std::min(kDefaultGap, maxGap));
    }
    float total = sum + gap * static_cast<float>(items.size() - 1);
    float x = (kPopupWidth - total) * 0.5f;
    for (size_t i = 0; i < items.size(); ++i) {
        items[i].first->setPosition({x + widths[i] * 0.5f, 30.f});
        x += widths[i] + gap;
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
    bool selecting = journalTab && m_selectMode;

    setItemVisible(m_saveBtn, sessionTab);
    setItemVisible(m_newFolderBtn, journalTab && !detail && !selecting);
    setItemVisible(m_backBtn, detail && !selecting);
    setItemVisible(m_selectBtn, journalTab);
    setItemVisible(m_selectAllBtn, selecting);
    setItemVisible(m_deleteSelectedBtn, selecting);
    setItemVisible(m_copyBtn, !selecting);

    if (auto* spr = typeinfo_cast<ButtonSprite*>(m_selectBtnSpr)) {
        spr->setString(m_selectMode ? "Cancel" : "Select");
    }
    if (selecting) {
        this->updateSelectionButtons();
    }
    this->layoutBottomBar();
}

void StatsPopup::rebuildSessionTab() {
    this->clearNode(m_sessionTab);
    auto& s = dpj::session();

    // Scrollable viewport covering the central area of the popup (y 58..192).
    // At the top it shows exactly the previous cards; scrolling down reveals Advanced Analytics.
    constexpr float kViewportW = 424.f;
    constexpr float kViewportH = 134.f;
    constexpr float kAnalyticsGap = 10.f;
    constexpr float kAnalyticsH = 84.f;
    const float contentH = kViewportH + kAnalyticsGap + kAnalyticsH; // 228

    m_sessionScroll = ScrollLayer::create({kViewportW, kViewportH});
    m_sessionScroll->setPosition({230.f, 125.f});
    m_sessionScroll->enableScrollClipping(true);
    m_sessionScroll->setVisible(true);
    m_sessionTab->addChild(m_sessionScroll, 2);

    auto* content = m_sessionScroll->m_contentLayer;
    content->setContentSize({kViewportW, contentH});

    // The cards below keep their original absolute popup coordinates inside `root`.
    // With scroll at the top, `root` maps them exactly onto their previous screen positions.
    // NOTE: root must have a real content size/anchor, otherwise GenericContentLayer's
    // visibility heuristic hides zero-sized children until the user scrolls.
    auto* root = CCNode::create();
    root->setContentSize({kViewportW, kViewportH});
    root->setAnchorPoint({0.f, 0.f});
    root->setPosition({-18.f, contentH - kViewportH - 58.f}); // 36 -> old y 58..192 maps to content 94..228
    content->addChild(root, 1);

    // ---------- Top card: level header, today's best, death map ----------
    addCard(root, 18.f, 134.f, 424.f, 58.f, {0, 0, 0}, 75);

    std::string levelName = s.levelName.empty() ? "No active session" : s.levelName;
    addPlainLabel(root, "Level: " + truncateText(levelName, 26), 0.38f, {255, 224, 130}, {32.f, 180.f}, {0.f, 0.5f});
    addRichLabel(
        root,
        fmt::format("Today's Best: <cy>{}%</c>", std::clamp(s.bestPercent, 0, 100)),
        0.36f,
        {240, 242, 250},
        {428.f, 180.f},
        {1.f, 0.5f}
    );
    addPlainLabel(root, "Death Map (0% -> 100%)", 0.30f, {190, 196, 214}, {32.f, 164.f}, {0.f, 0.5f});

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
    addRect(root, barX, barY, barW, barH, {255, 255, 255, 65}, 1);
    addRect(root, barX + 1.f, barY + 1.f, barW - 2.f, barH - 2.f, {0, 0, 0, 150}, 2);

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
        addRect(root, innerX + i * (segmentW + gap), innerY, segmentW, innerH,
            {color.r, color.g, color.b, alpha}, 3);
    }
    addPlainLabel(root, "0%", 0.26f, {200, 206, 224}, {39.f, 149.f});
    addPlainLabel(root, "100%", 0.26f, {200, 206, 224}, {423.f, 149.f});

    // ---------- Middle-left card: session stats & Top 3 Chokepoints ----------
    addCard(root, 18.f, 58.f, 240.f, 74.f, {0, 0, 0}, 75);
    addPlainLabel(root, "Session Stats", 0.32f, {255, 224, 130}, {30.f, 121.f}, {0.f, 0.5f});

    addRect(root, 30.f, 102.f, 4.f, 12.f, {90, 220, 130, 235}, 1);
    addPlainLabel(root, fmt::format("Valid Attempts: {} / {}", s.validAttempts, s.totalAttempts),
        0.30f, {240, 242, 250}, {40.f, 108.f}, {0.f, 0.5f});

    int critical = dpj::mostCriticalGameMode(s);
    std::string criticalText = "Critical Gamemode: none";
    if (critical >= 0) {
        int criticalDeaths = s.deathsByMode[critical];
        criticalText = fmt::format("Critical Gamemode: {} ({} {})",
            dpj::gameModeName(critical), criticalDeaths, criticalDeaths == 1 ? "death" : "deaths");
    }
    addRect(root, 30.f, 86.f, 4.f, 12.f, {110, 170, 255, 235}, 1);
    addPlainLabel(root, truncateText(criticalText, 36), 0.29f, {240, 242, 250}, {40.f, 92.f}, {0.f, 0.5f});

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

    addRect(root, 30.f, 71.f, 4.f, 12.f, {255, 170, 80, 235}, 1);
    addPlainLabel(root, "Top 3 Chokepoints:", 0.29f, {255, 224, 130}, {40.f, 77.f}, {0.f, 0.5f});
    addPlainLabel(root, truncateText(chokeLine, 40), 0.27f, {230, 234, 246}, {40.f, 65.f}, {0.f, 0.5f});

    // ---------- Middle-right card: Today's Top Runs ----------
    addCard(root, 266.f, 58.f, 176.f, 74.f, {0, 0, 0}, 75);
    addPlainLabel(root, "Today's Top Runs:", 0.32f, {255, 224, 130}, {278.f, 121.f}, {0.f, 0.5f});

    auto top = dpj::topRuns(s, 3);
    if (top.empty()) {
        addPlainLabel(root, "No runs recorded", 0.30f, {190, 196, 214}, {278.f, 104.f}, {0.f, 0.5f});
    } else {
        const ccColor4B medalColors[3] = {
            {255, 213, 96, 240},
            {200, 208, 226, 240},
            {214, 154, 96, 240}
        };
        for (size_t i = 0; i < top.size() && i < 3; ++i) {
            float rowY = 103.f - static_cast<float>(i) * 16.f;
            auto const& run = top[i];
            addRect(root, 278.f, rowY - 5.f, 3.f, 10.f, medalColors[i], 1);
            std::string runText = fmt::format("{}% -> {}%{}",
                run.fromPercent, run.toPercent, run.practice ? " (P)" : "");
            addPlainLabel(root, truncateText(runText, 22), 0.30f, {240, 242, 250}, {286.f, rowY}, {0.f, 0.5f});
        }
    }

    // ---------- Bottom card (revealed by scrolling): Advanced Analytics ----------
    const float analyticsY = 58.f - kAnalyticsGap - kAnalyticsH; // -36
    addCard(root, 18.f, analyticsY, 424.f, kAnalyticsH, {0, 0, 0}, 85);
    addPlainLabel(root, "Advanced Analytics", 0.32f, {255, 224, 130},
        {30.f, analyticsY + kAnalyticsH - 13.f}, {0.f, 0.5f});

    // 1) Consistency score: average end % of the last 20 valid runs.
    float avg = dpj::recentValidRunsAverage(s, 20);
    std::string consistencyText = avg >= 0.f
        ? fmt::format("Consistency (Last 20): {:.1f}%", avg)
        : std::string("Consistency (Last 20): --");
    const float row1Y = analyticsY + kAnalyticsH - 32.f; // 16
    addRect(root, 30.f, row1Y - 5.f, 4.f, 10.f, {90, 220, 130, 235}, 1);
    addPlainLabel(root, consistencyText, 0.29f, {240, 242, 250}, {40.f, row1Y}, {0.f, 0.5f});

    // 2) Effective session playtime (pause excluded).
    int totalSeconds = std::max(0, static_cast<int>(s.playtimeSeconds));
    int minutes = totalSeconds / 60;
    int seconds = totalSeconds % 60;
    const float row2Y = row1Y - 15.f; // 1
    addRect(root, 30.f, row2Y - 5.f, 4.f, 10.f, {110, 170, 255, 235}, 1);
    addPlainLabel(root, fmt::format("Session Playtime: {:02d}m {:02d}s", minutes, seconds),
        0.29f, {240, 242, 250}, {40.f, row2Y}, {0.f, 0.5f});

    // 3) Gamemode death breakdown.
    std::string breakdown;
    for (int i = 0; i < dpj::kGameModeCount; ++i) {
        if (s.deathsByMode[i] <= 0) continue;
        if (!breakdown.empty()) breakdown += " | ";
        breakdown += fmt::format("{}: {}", dpj::gameModeName(i), s.deathsByMode[i]);
    }
    if (breakdown.empty()) breakdown = "none";
    const float row3Y = row2Y - 15.f; // -14
    addRect(root, 30.f, row3Y - 5.f, 4.f, 10.f, {255, 170, 80, 235}, 1);
    auto* deathsLabel = addPlainLabel(root, fmt::format("Gamemode Deaths: {}", breakdown),
        0.28f, {240, 242, 250}, {40.f, row3Y}, {0.f, 0.5f});
    if (deathsLabel) {
        deathsLabel->setLimitLabelWidth(392.f, 0.28f, 0.18f);
    }

    // Show the top cards immediately (all cards were added above), then explicitly
    // pin the content layer so the view is correct even before the first scroll event.
    m_sessionScroll->scrollToTop();
    content->setPositionY(kViewportH - contentH);
}

void StatsPopup::buildFolderRow(
    cocos2d::CCNode* parent,
    int folderIndex,
    float rowX,
    float rowBottom,
    float rowW,
    float rowH,
    cocos2d::CCMenu* rowClickMenu,
    cocos2d::CCMenu* deleteMenu,
    cocos2d::CCMenu* moveMenu,
    cocos2d::CCMenu* selectFolderMenu,
    bool allowFolderSelect
) {
    auto& journal = Journal::get();
    auto const& folders = journal.folders();
    if (folderIndex < 0 || folderIndex >= static_cast<int>(folders.size())) return;
    auto const& folder = folders[folderIndex];

    float rowCenterY = rowBottom + rowH * 0.5f;

    addCard(parent, rowX, rowBottom, rowW, rowH, {26, 32, 52}, 230, 0);
    // Left golden accent stripe (inset so it stays inside the rounded corners).
    addRect(parent, rowX + 2.f, rowBottom + 3.f, 3.f, rowH - 6.f, {255, 214, 100, 220}, 1);

    // Framed folder icon.
    addCard(parent, rowX + 8.f, rowCenterY - 10.f, 26.f, 20.f, {14, 18, 32}, 200, 1);
    if (auto* icon = CCSprite::createWithSpriteFrameName("gj_folderBtn_001.png")) {
        icon->setScale(0.62f);
        icon->setPosition({rowX + 21.f, rowCenterY});
        parent->addChild(icon, 2);
    }

    int subCount = static_cast<int>(journal.childFolderIndices(folder.id).size());
    int totalSaves = journal.folderTotalEntries(folder);
    bool hasSubfolders = subCount > 0;
    int ownSaves = static_cast<int>(folder.entries.size());

    const float badgeH = 18.f;
    const float bestW = 72.f;
    float savesW = 64.f;
    float savesScale = 0.34f;
    std::string savesText;
    if (hasSubfolders) {
        savesText = fmt::format("{} {} | {} {}", subCount,
            subCount == 1 ? "folder" : "folders", totalSaves, totalSaves == 1 ? "save" : "saves");
        savesScale = 0.30f;
        savesW = 114.f;
    } else {
        savesText = fmt::format("{} {}", ownSaves, ownSaves == 1 ? "save" : "saves");
    }
    std::string bestText = fmt::format("Best: {}%", journal.folderBest(folder));

    // Right side slots: [Move 40x20] [X] leave 84 px; badges sit to their left.
    const float badgesRight = rowX + rowW - 84.f;
    const float bestX = badgesRight - bestW;
    const float savesX = bestX - 4.f - savesW;
    const float nameMaxW = std::max(36.f, savesX - 6.f - (rowX + 40.f));

    auto* nameLabel = addPlainLabel(parent, folder.name, 0.36f, {255, 240, 200},
        {rowX + 40.f, rowCenterY}, {0.f, 0.5f});
    if (nameLabel) {
        nameLabel->setLimitLabelWidth(nameMaxW, 0.36f, 0.20f);
    }

    addCard(parent, bestX, rowCenterY - badgeH * 0.5f, bestW, badgeH, {15, 20, 35}, 210, 1);
    auto* bestLabel = addPlainLabel(parent, bestText, 0.34f, {255, 225, 90},
        {bestX + bestW * 0.5f, rowCenterY});
    if (bestLabel) {
        bestLabel->setLimitLabelWidth(bestW - 8.f, 0.34f, 0.22f);
    }

    addCard(parent, savesX, rowCenterY - badgeH * 0.5f, savesW, badgeH, {15, 20, 35}, 210, 1);
    auto* savesLabel = addPlainLabel(parent, savesText, savesScale,
        hasSubfolders ? ccColor3B{140, 230, 255} : ccColor3B{120, 255, 140},
        {savesX + savesW * 0.5f, rowCenterY});
    if (savesLabel) {
        savesLabel->setLimitLabelWidth(savesW - 8.f, savesScale, 0.20f);
    }

    if (m_selectMode && allowFolderSelect) {
        bool selected = this->isFolderSelected(folderIndex);
        if (auto* check = CCSprite::createWithSpriteFrameName(selected ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png")) {
            check->setScale(0.72f);
            check->setPosition({rowX + rowW - 21.f, rowCenterY});
            check->setTag(10000 + folderIndex);
            parent->addChild(check, 3);
        }

        auto* hit = CCNode::create();
        hit->setContentSize({rowW, rowH});
        auto* selectItem = CCMenuItemSpriteExtra::create(hit, this, menu_selector(StatsPopup::onToggleFolderSelect));
        selectItem->setTag(folderIndex);
        selectItem->setPosition({rowX + rowW * 0.5f, rowCenterY});
        if (selectFolderMenu) selectFolderMenu->addChild(selectItem, 1);
        return;
    }

    // Clickable area stops before the Move pill and the red X.
    float clickableW = m_selectMode ? rowW : (rowW - 84.f);
    auto* hit = CCNode::create();
    hit->setContentSize({clickableW, rowH});
    auto* rowItem = CCMenuItemSpriteExtra::create(hit, this, menu_selector(StatsPopup::onOpenFolder));
    rowItem->setTag(folderIndex);
    rowItem->setPosition({rowX + clickableW * 0.5f, rowCenterY});
    if (rowClickMenu) rowClickMenu->addChild(rowItem, 1);

    if (m_selectMode) return;

    // Small "Move" pill button next to the red delete X.
    auto* moveNode = CCNode::create();
    moveNode->setContentSize({40.f, 20.f});
    addCard(moveNode, 0.f, 0.f, 40.f, 20.f, {28, 44, 84}, 235, 0);
    auto* moveLabel = addPlainLabel(moveNode, "Move", 0.32f, {255, 228, 140}, {20.f, 10.f});
    if (moveLabel) {
        moveLabel->setLimitLabelWidth(34.f, 0.32f, 0.22f);
    }
    auto* moveItem = CCMenuItemSpriteExtra::create(moveNode, this, menu_selector(StatsPopup::onMoveFolder));
    moveItem->setTag(folderIndex);
    moveItem->setPosition({rowX + rowW - 60.f, rowCenterY});
    if (moveMenu) moveMenu->addChild(moveItem, 2);

    if (auto* deleteSpr = CCSprite::createWithSpriteFrameName("GJ_deleteBtn_001.png")) {
        deleteSpr->setScale(0.58f);
        auto* deleteItem = CCMenuItemSpriteExtra::create(deleteSpr, this, menu_selector(StatsPopup::onDeleteFolder));
        deleteItem->setTag(folderIndex);
        deleteItem->setPosition({rowX + rowW - 21.f, rowCenterY});
        if (deleteMenu) deleteMenu->addChild(deleteItem, 2);
    }
}

void StatsPopup::rebuildJournalTab() {
    m_scroll = nullptr;
    this->clearNode(m_journalBody);

    auto& journal = Journal::get();
    if (m_openFolder < 0) {
        m_currentParentFolderId.clear();
    } else if (m_openFolder < static_cast<int>(journal.folders().size())) {
        m_currentParentFolderId = journal.folders()[m_openFolder].id;
    } else {
        m_openFolder = -1;
        m_currentParentFolderId.clear();
        this->exitSelectMode();
    }

    bool showSearch = (m_openFolder < 0) && !journal.folders().empty();
    if (m_searchInput) {
        if (!showSearch && m_searchInput->isFocused()) {
            m_searchInput->unfocus();
        }
        m_searchInput->setVisible(showSearch);
    }
    if (m_searchMenu) {
        m_searchMenu->setVisible(showSearch);
    }

    // Outer dark rounded container for the journal area.
    addCard(m_journalBody, 18.f, 58.f, 424.f, 134.f, {0, 0, 0}, 75);

    if (m_openFolder < 0) {
        if (journal.folders().empty()) {
            addPlainLabel(m_journalBody, "No saved folders.", 0.38f, {230, 234, 246}, {230.f, 130.f});
            addPlainLabel(m_journalBody, "Save a session or create a new folder.", 0.30f, {185, 192, 214}, {230.f, 110.f});
            return;
        }

        std::vector<int> visibleFolders = this->filteredFolderIndices();
        if (visibleFolders.empty()) {
            addPlainLabel(m_journalBody, "No folders match your search.", 0.34f, {230, 234, 246}, {230.f, 110.f});
            return;
        }

        const float listW = 404.f;
        const float listH = 98.f;
        const float rowW = 392.f;
        const float rowH = 32.f;
        const float gap = 4.f;
        const float rowX = (listW - rowW) * 0.5f;

        m_scroll = ScrollLayer::create({listW, listH});
        m_scroll->setPosition({230.f, 111.f});
        m_journalBody->addChild(m_scroll, 2);

        size_t folderCount = visibleFolders.size();
        float total = folderCount * rowH + (folderCount > 1 ? (folderCount - 1) * gap : 0.f);
        float contentH = std::max(listH, total);
        auto* content = m_scroll->m_contentLayer;
        content->setContentSize({listW, contentH});

        auto makeMenu = [listW, contentH]() -> CCMenu* {
            auto* menu = CCMenu::create();
            menu->setPosition({0.f, 0.f});
            menu->setContentSize({listW, contentH});
            return menu;
        };
        auto* rowClickMenu = makeMenu();
        auto* deleteMenu = makeMenu();
        auto* moveMenu = makeMenu();
        auto* selectFolderMenu = makeMenu();

        for (size_t pos = 0; pos < folderCount; ++pos) {
            int folderIndex = visibleFolders[pos];
            float rowBottom = contentH - static_cast<float>(pos) * (rowH + gap) - rowH;
            this->buildFolderRow(content, folderIndex, rowX, rowBottom, rowW, rowH,
                rowClickMenu, deleteMenu, moveMenu, selectFolderMenu, true);
        }

        if (m_selectMode) {
            content->addChild(selectFolderMenu, 15);
        } else {
            content->addChild(rowClickMenu, 5);
            content->addChild(deleteMenu, 15);
            content->addChild(moveMenu, 15);
        }
        m_scroll->scrollToTop();
        this->updateSelectionButtons();
        return;
    }

    auto const& folder = journal.folders()[m_openFolder];
    auto* headerLabel = addPlainLabel(m_journalBody,
        fmt::format("{}  -  Best: {}%", folderBreadcrumb(journal, m_openFolder), journal.folderBest(folder)),
        0.36f, {255, 224, 130}, {230.f, 180.f});
    if (headerLabel) {
        headerLabel->setLimitLabelWidth(400.f, 0.36f, 0.22f);
    }

    auto childFolders = journal.childFolderIndices(folder.id);
    if (childFolders.empty() && folder.entries.empty()) {
        addPlainLabel(m_journalBody, "No saves in this folder.", 0.34f, {230, 234, 246}, {230.f, 125.f});
        if (m_selectMode) {
            this->exitSelectMode();
        }
        return;
    }

    std::vector<int> order(folder.entries.size());
    for (size_t i = 0; i < order.size(); ++i) {
        order[i] = static_cast<int>(i);
    }
    // Entries are stored newest first, so equal timestamps keep the lower index on top.
    if (order.size() > 1) {
        std::sort(order.begin(), order.end(), [&folder](int a, int b) {
            auto const& ea = folder.entries[a];
            auto const& eb = folder.entries[b];
            if (ea.timestamp != eb.timestamp) return ea.timestamp > eb.timestamp;
            return a < b;
        });
    }

    const float listW = 404.f;
    const float listH = 102.f;
    const float rowW = 392.f;
    const float folderRowH = 32.f;
    const float entryRowH = 46.f;
    const float gap = 4.f;
    const float rowX = (listW - rowW) * 0.5f;

    // Subfolders are shown first, then the saved entries of this folder.
    float total = 0.f;
    int rowCount = 0;
    auto addRowHeight = [&total, &rowCount, gap](float h) {
        if (rowCount > 0) total += gap;
        total += h;
        ++rowCount;
    };
    for (size_t i = 0; i < childFolders.size(); ++i) addRowHeight(folderRowH);
    for (size_t i = 0; i < order.size(); ++i) addRowHeight(entryRowH);

    float contentH = std::max(listH, total);
    m_scroll = ScrollLayer::create({listW, listH});
    m_scroll->setPosition({230.f, 120.f});
    m_journalBody->addChild(m_scroll, 2);

    auto* content = m_scroll->m_contentLayer;
    content->setContentSize({listW, contentH});

    auto makeMenu = [listW, contentH]() -> CCMenu* {
        auto* menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        menu->setContentSize({listW, contentH});
        return menu;
    };
    auto* rowClickMenu = makeMenu();
    auto* deleteMenu = makeMenu();
    auto* moveMenu = makeMenu();
    auto* trashMenu = makeMenu();
    auto* selectEntryMenu = makeMenu();

    float cursorTop = contentH;
    for (size_t i = 0; i < childFolders.size(); ++i) {
        float rowBottom = cursorTop - folderRowH;
        this->buildFolderRow(content, childFolders[i], rowX, rowBottom, rowW, folderRowH,
            rowClickMenu, deleteMenu, moveMenu, nullptr, false);
        cursorTop = rowBottom - gap;
    }

    for (size_t pos = 0; pos < order.size(); ++pos) {
        int entryIndex = order[pos];
        auto const& entry = folder.entries[entryIndex];
        float rowBottom = cursorTop - entryRowH;
        float rowCenterY = rowBottom + entryRowH * 0.5f;

        addCard(content, rowX, rowBottom, rowW, entryRowH, {22, 28, 46}, 225, 0);

        bool completed = entry.completed || entry.bestPercent >= 100;
        std::string line1;
        if (completed) {
            line1 = fmt::format("{} {} | Best: <cy>{}% (COMPLETED)</c> | Att: {}/{}",
                entry.date, entry.time, entry.bestPercent, entry.validAttempts, entry.totalAttempts);
        } else {
            line1 = fmt::format("{} {} | Best: {}% | Att: {}/{}",
                entry.date, entry.time, entry.bestPercent, entry.validAttempts, entry.totalAttempts);
        }
        std::string line2 = fmt::format("Runs: {}", formatEntryRuns(entry, static_cast<size_t>(maxRunsPerEntry())));

        auto* line1Label = addRichLabel(content, line1, 0.34f, {255, 240, 190},
            {rowX + 12.f, rowBottom + entryRowH - 14.f}, {0.f, 0.5f});
        if (line1Label) {
            line1Label->setLimitLabelWidth(rowW - 55.f, 0.34f, 0.22f);
        }
        auto* line2Label = addPlainLabel(content, line2, 0.33f, {210, 218, 236},
            {rowX + 12.f, rowBottom + 14.f}, {0.f, 0.5f});
        if (line2Label) {
            line2Label->setLimitLabelWidth(rowW - 55.f, 0.33f, 0.22f);
        }

        if (m_selectMode) {
            bool selected = this->isEntrySelected(entryIndex);
            if (auto* check = CCSprite::createWithSpriteFrameName(selected ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png")) {
                check->setScale(0.7f);
                check->setPosition({rowX + rowW - 22.f, rowCenterY});
                check->setTag(10000 + entryIndex);
                content->addChild(check, 3);
            }

            auto* hit = CCNode::create();
            hit->setContentSize({rowW, entryRowH});
            auto* selectItem = CCMenuItemSpriteExtra::create(hit, this, menu_selector(StatsPopup::onToggleEntrySelect));
            selectItem->setTag(entryIndex);
            selectItem->setPosition({rowX + rowW * 0.5f, rowCenterY});
            selectEntryMenu->addChild(selectItem, 1);
        } else if (auto* trashSpr = CCSprite::createWithSpriteFrameName("GJ_trashBtn_001.png")) {
            trashSpr->setScale(0.55f);
            auto* trashItem = CCMenuItemSpriteExtra::create(trashSpr, this, menu_selector(StatsPopup::onDeleteEntry));
            trashItem->setTag(entryIndex);
            trashItem->setPosition({rowX + rowW - 22.f, rowCenterY});
            trashMenu->addChild(trashItem, 2);
        }
        cursorTop = rowBottom - gap;
    }

    // Subfolder rows always stay clickable; Move/Delete are hidden while selecting entries.
    content->addChild(rowClickMenu, 5);
    if (m_selectMode) {
        content->addChild(selectEntryMenu, 15);
    } else {
        content->addChild(deleteMenu, 15);
        content->addChild(moveMenu, 15);
        content->addChild(trashMenu, 15);
    }
    m_scroll->scrollToTop();
    this->updateSelectionButtons();
}

void StatsPopup::onTabSession(CCObject*) {
    m_tab = Tab::Session;
    m_openFolder = -1;
    m_currentParentFolderId.clear();
    this->exitSelectMode();
    this->rebuildAll();
}

void StatsPopup::onTabJournal(CCObject*) {
    m_tab = Tab::Journal;
    m_openFolder = -1;
    m_currentParentFolderId.clear();
    this->exitSelectMode();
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
    auto& journal = Journal::get();
    std::string parentId = (m_openFolder >= 0) ? m_currentParentFolderId : std::string();
    if (!parentId.empty() && journal.folderIndexById(parentId) < 0) {
        parentId.clear();
    }
    bool insideFolder = !parentId.empty();
    std::string parentName;
    if (insideFolder) {
        if (auto* parent = journal.findFolderById(parentId)) {
            parentName = parent->name;
        }
    }

    auto popup = NewFolderPopup::create(
        [this, parentId, insideFolder](std::string const& name, bool saveNow) -> bool {
            auto& j = Journal::get();
            auto* folder = j.createFolder(name, 0, parentId);
            if (!folder) return false;

            if (saveNow) {
                dpj::syncLiveProgress();
                j.saveSession(dpj::session(), *folder);
                dpj::markSessionSaved();
                Notification::create(
                    "Saved to folder " + folder->name + "!",
                    NotificationIcon::Success,
                    2.5f
                )->show();
            }
            j.save();

            m_tab = Tab::Journal;
            this->exitSelectMode();
            if (insideFolder) {
                if (m_openFolder >= 0 && m_openFolder < static_cast<int>(j.folders().size())) {
                    m_currentParentFolderId = j.folders()[m_openFolder].id;
                } else {
                    m_openFolder = -1;
                    m_currentParentFolderId.clear();
                }
            } else {
                m_openFolder = -1;
                m_currentParentFolderId.clear();
            }
            this->rebuildAll();
            return true;
        },
        parentName
    );
    if (popup) {
        popup->show();
    }
}

void StatsPopup::onOpenFolder(CCObject* sender) {
    auto* item = typeinfo_cast<CCMenuItem*>(sender);
    if (!item) return;
    int index = item->getTag();
    auto& journal = Journal::get();
    this->exitSelectMode();
    if (index < 0 || index >= static_cast<int>(journal.folders().size())) {
        m_openFolder = -1;
        m_currentParentFolderId.clear();
    } else {
        m_openFolder = index;
        m_currentParentFolderId = journal.folders()[index].id;
    }
    this->rebuildJournalTab();
    this->updateBottomButtons();
}

void StatsPopup::onBackToFolders(CCObject*) {
    auto& journal = Journal::get();
    if (m_openFolder >= 0 && m_openFolder < static_cast<int>(journal.folders().size())) {
        std::string parentId = journal.folders()[m_openFolder].parentId;
        if (!parentId.empty()) {
            int parentIndex = journal.folderIndexById(parentId);
            if (parentIndex >= 0) {
                m_openFolder = parentIndex;
                m_currentParentFolderId = journal.folders()[parentIndex].id;
                this->exitSelectMode();
                this->rebuildJournalTab();
                this->updateBottomButtons();
                return;
            }
        }
    }
    m_openFolder = -1;
    m_currentParentFolderId.clear();
    this->exitSelectMode();
    this->rebuildJournalTab();
    this->updateBottomButtons();
}

void StatsPopup::onMoveFolder(CCObject* sender) {
    auto* item = typeinfo_cast<CCMenuItem*>(sender);
    if (!item) return;
    int folderIndex = item->getTag();
    auto& journal = Journal::get();
    auto const& folders = journal.folders();
    if (folderIndex < 0 || folderIndex >= static_cast<int>(folders.size())) return;

    std::string movingId = folders[folderIndex].id;
    std::string movingName = folders[folderIndex].name;
    std::string movingParentId = folders[folderIndex].parentId;
    std::string loweredName = toLowerCopy(movingName);
    auto descendants = journal.descendantFolderIndices(folderIndex);

    auto hasSiblingConflict = [&folders, &loweredName](std::string const& parentId, int skipIndex) {
        for (size_t i = 0; i < folders.size(); ++i) {
            if (static_cast<int>(i) == skipIndex) continue;
            if (folders[i].parentId != parentId) continue;
            if (toLowerCopy(folders[i].name) == loweredName) return true;
        }
        return false;
    };

    std::vector<MoveFolderOption> options;
    if (!movingParentId.empty() && !hasSiblingConflict("", folderIndex)) {
        options.push_back(MoveFolderOption{"", "Main Root (Top Level)", ""});
    }

    for (size_t i = 0; i < folders.size(); ++i) {
        int idx = static_cast<int>(i);
        if (idx == folderIndex) continue;
        if (std::find(descendants.begin(), descendants.end(), idx) != descendants.end()) continue;
        if (folders[i].id == movingParentId) continue; // already inside this parent
        if (hasSiblingConflict(folders[i].id, folderIndex)) continue;

        std::string path;
        std::string parentId = folders[i].parentId;
        std::vector<std::string> names;
        size_t guard = 0;
        while (!parentId.empty() && guard++ < folders.size()) {
            int parentIndex = journal.folderIndexById(parentId);
            if (parentIndex < 0) break;
            names.push_back(folders[parentIndex].name);
            parentId = folders[parentIndex].parentId;
        }
        std::reverse(names.begin(), names.end());
        for (size_t n = 0; n < names.size(); ++n) {
            if (n > 0) path += " > ";
            path += names[n];
        }
        options.push_back(MoveFolderOption{folders[i].id, folders[i].name, path});
    }

    if (options.empty()) {
        Notification::create("No folders available to move into", NotificationIcon::Info, 2.0f)->show();
        return;
    }

    auto popup = MoveFolderPopup::create(movingName, std::move(options),
        [this, movingId](std::string const& newParentId) {
            auto& j = Journal::get();
            int idx = j.folderIndexById(movingId);
            if (idx < 0 || !j.moveFolder(idx, newParentId)) {
                Notification::create("Unable to move folder", NotificationIcon::Error, 2.0f)->show();
                return;
            }
            j.save();
            Notification::create("Moved folder!", NotificationIcon::Success, 2.5f)->show();
            if (m_tab == Tab::Journal) {
                if (m_openFolder >= 0) {
                    if (m_openFolder >= static_cast<int>(j.folders().size())) {
                        m_openFolder = -1;
                        m_currentParentFolderId.clear();
                    } else {
                        m_currentParentFolderId = j.folders()[m_openFolder].id;
                    }
                } else {
                    m_currentParentFolderId.clear();
                }
                this->rebuildJournalTab();
                this->updateBottomButtons();
            }
        });
    if (popup) {
        popup->show();
    }
}

void StatsPopup::onClearSearch(CCObject*) {
    m_searchQuery.clear();
    if (m_searchInput) {
        m_searchInput->setString("", false);
    }
    if (m_tab == Tab::Journal && m_openFolder < 0) {
        this->rebuildJournalTab();
        if (m_selectMode) {
            this->updateBottomButtons();
        }
    }
}

void StatsPopup::onSelectMode(CCObject*) {
    if (m_tab != Tab::Journal) return;
    auto& journal = Journal::get();
    if (m_openFolder >= static_cast<int>(journal.folders().size())) return;

    if (!m_selectMode) {
        m_selectMode = true;
        m_selectedEntries.clear();
        m_selectedFolders.clear();
    } else {
        this->exitSelectMode();
    }
    this->rebuildJournalTab();
    this->updateBottomButtons();
}

void StatsPopup::onToggleSelectAll(CCObject*) {
    if (!m_selectMode) return;
    auto& journal = Journal::get();
    if (m_openFolder < 0) {
        // Folder-list scope: toggle every currently visible (filtered) folder.
        std::vector<int> visible = this->filteredFolderIndices();
        this->updateSelectionButtons();
        bool allSelected = !visible.empty()
            && std::all_of(visible.begin(), visible.end(),
                [this](int idx) { return this->isFolderSelected(idx); });
        m_selectedFolders.clear();
        if (!allSelected) {
            m_selectedFolders = visible;
        }
        this->rebuildJournalTab();
        this->updateBottomButtons();
        return;
    }

    if (m_openFolder >= static_cast<int>(journal.folders().size())) return;
    auto& entries = journal.folders()[m_openFolder].entries;
    int total = static_cast<int>(entries.size());

    this->updateSelectionButtons();
    bool allSelected = total > 0 && static_cast<int>(m_selectedEntries.size()) == total;
    m_selectedEntries.clear();
    if (!allSelected) {
        for (int i = 0; i < total; ++i) {
            m_selectedEntries.push_back(i);
        }
    }
    this->rebuildJournalTab();
    this->updateBottomButtons();
}

void StatsPopup::onToggleEntrySelect(CCObject* sender) {
    auto* item = typeinfo_cast<CCMenuItem*>(sender);
    if (!item || !m_selectMode) return;
    int entryIndex = item->getTag();

    auto it = std::find(m_selectedEntries.begin(), m_selectedEntries.end(), entryIndex);
    bool nowSelected = false;
    if (it != m_selectedEntries.end()) {
        m_selectedEntries.erase(it);
    } else {
        m_selectedEntries.push_back(entryIndex);
        nowSelected = true;
    }

    if (m_scroll && m_scroll->m_contentLayer) {
        if (auto* check = typeinfo_cast<CCSprite*>(m_scroll->m_contentLayer->getChildByTag(10000 + entryIndex))) {
            if (auto* frame = CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(
                    nowSelected ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png")) {
                check->setDisplayFrame(frame);
            }
        }
    }
    this->updateBottomButtons();
}

void StatsPopup::onToggleFolderSelect(CCObject* sender) {
    auto* item = typeinfo_cast<CCMenuItem*>(sender);
    if (!item || !m_selectMode || m_openFolder >= 0) return;
    int folderIndex = item->getTag();

    auto it = std::find(m_selectedFolders.begin(), m_selectedFolders.end(), folderIndex);
    bool nowSelected = false;
    if (it != m_selectedFolders.end()) {
        m_selectedFolders.erase(it);
    } else {
        m_selectedFolders.push_back(folderIndex);
        nowSelected = true;
    }

    if (m_scroll && m_scroll->m_contentLayer) {
        if (auto* check = typeinfo_cast<CCSprite*>(m_scroll->m_contentLayer->getChildByTag(10000 + folderIndex))) {
            if (auto* frame = CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(
                    nowSelected ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png")) {
                check->setDisplayFrame(frame);
            }
        }
    }
    this->updateBottomButtons();
}

void StatsPopup::onDeleteSelected(CCObject*) {
    if (!m_selectMode) return;
    auto& journal = Journal::get();

    if (m_openFolder < 0) {
        // Folder-list scope: delete selected folders (cascade to their subfolders/entries).
        // Work with stable folder IDs so cascading deletions cannot shift pending indices.
        std::vector<std::string> ids;
        for (int idx : m_selectedFolders) {
            if (idx >= 0 && idx < static_cast<int>(journal.folders().size())) {
                ids.push_back(journal.folders()[idx].id);
            }
        }
        std::sort(ids.begin(), ids.end());
        ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
        int count = static_cast<int>(ids.size());
        if (count <= 0) return;

        std::string content = fmt::format(
            "Are you sure you want to permanently delete <cr>{}</c> selected folders and all their saved entries?",
            count
        );

        geode::createQuickPopup("Delete Selected Folders", content, "Cancel", "Delete",
            [this, ids](FLAlertLayer*, bool btn2) {
                if (!btn2) return;
                auto& j = Journal::get();
                int deleted = 0;
                for (auto const& id : ids) {
                    int idx = j.folderIndexById(id);
                    if (idx >= 0) {
                        j.deleteFolder(idx);
                        ++deleted;
                    }
                }
                j.save();
                m_openFolder = -1;
                m_currentParentFolderId.clear();
                this->exitSelectMode();
                if (m_tab == Tab::Journal) {
                    this->rebuildJournalTab();
                    this->updateBottomButtons();
                }
                Notification::create(
                    fmt::format("Deleted {} folders!", deleted),
                    NotificationIcon::Success,
                    2.5f
                )->show();
            });
        return;
    }

    int folderIndex = m_openFolder;
    if (folderIndex >= static_cast<int>(journal.folders().size())) return;

    auto& entries = journal.folders()[folderIndex].entries;
    std::vector<int> indices;
    for (int idx : m_selectedEntries) {
        if (idx >= 0 && idx < static_cast<int>(entries.size())) {
            indices.push_back(idx);
        }
    }
    std::sort(indices.begin(), indices.end());
    indices.erase(std::unique(indices.begin(), indices.end()), indices.end());
    int count = static_cast<int>(indices.size());
    if (count <= 0) return;

    std::string content = fmt::format(
        "Are you sure you want to permanently delete <cr>{}</c> selected entries?",
        count
    );

    geode::createQuickPopup("Delete Selected Entries", content, "Cancel", "Delete",
        [this, folderIndex, indices](FLAlertLayer*, bool btn2) {
            if (!btn2) return;
            auto& j = Journal::get();
            if (folderIndex < 0 || folderIndex >= static_cast<int>(j.folders().size())) return;

            int deleted = 0;
            for (auto it = indices.rbegin(); it != indices.rend(); ++it) {
                if (*it >= 0 && *it < static_cast<int>(j.folders()[folderIndex].entries.size())) {
                    j.deleteEntry(folderIndex, *it);
                    ++deleted;
                }
            }
            j.save();
            this->exitSelectMode();
            if (m_openFolder == folderIndex) {
                this->rebuildJournalTab();
                this->updateBottomButtons();
            }
            Notification::create(
                fmt::format("Deleted {} entries!", deleted),
                NotificationIcon::Success,
                2.5f
            )->show();
        });
}

void StatsPopup::onDeleteEntry(CCObject* sender) {
    auto* item = typeinfo_cast<CCMenuItem*>(sender);
    if (!item) return;

    auto& journal = Journal::get();
    int folderIndex = m_openFolder;
    int entryIndex = item->getTag();
    if (folderIndex < 0 || folderIndex >= static_cast<int>(journal.folders().size())) return;
    auto& entries = journal.folders()[folderIndex].entries;
    if (entryIndex < 0 || entryIndex >= static_cast<int>(entries.size())) return;

    auto const& entry = entries[entryIndex];
    std::string content = fmt::format(
        "Are you sure you want to delete this saved entry (<cy>{} {} - Best: {}%</c>)?",
        entry.date, entry.time, entry.bestPercent
    );

    geode::createQuickPopup("Delete Entry", content, "Cancel", "Delete",
        [this, folderIndex, entryIndex](FLAlertLayer*, bool btn2) {
            if (!btn2) return;
            auto& j = Journal::get();
            if (folderIndex < 0 || folderIndex >= static_cast<int>(j.folders().size())) return;
            auto& list = j.folders()[folderIndex].entries;
            if (entryIndex < 0 || entryIndex >= static_cast<int>(list.size())) return;

            j.deleteEntry(folderIndex, entryIndex);
            j.save();
            if (m_openFolder == folderIndex) {
                this->exitSelectMode();
                this->rebuildJournalTab();
                this->updateBottomButtons();
            }
        });
}

void StatsPopup::onDeleteFolder(CCObject* sender) {
    auto* item = typeinfo_cast<CCMenuItem*>(sender);
    if (!item) return;
    int folderIndex = item->getTag();
    auto& journal = Journal::get();
    auto const& folders = journal.folders();
    if (folderIndex < 0 || folderIndex >= static_cast<int>(folders.size())) return;

    std::string folderId = folders[folderIndex].id;
    std::string folderName = folders[folderIndex].name;
    int subCount = static_cast<int>(journal.descendantFolderIndices(folderIndex).size());
    std::string content;
    if (subCount > 0) {
        content = fmt::format(
            "Are you sure you want to permanently delete '<cg>{}</c>', its {} subfolder(s) and all their saved entries?",
            folderName, subCount
        );
    } else {
        content = fmt::format(
            "Are you sure you want to permanently delete '<cg>{}</c>' and all its saved entries?",
            folderName
        );
    }

    geode::createQuickPopup("Delete Folder", content, "Cancel", "Delete",
        [this, folderId](FLAlertLayer*, bool btn2) {
            if (!btn2) return;
            auto& j = Journal::get();
            // Remember which folder is currently open before indices shift.
            std::string browsingId;
            if (m_openFolder >= 0 && m_openFolder < static_cast<int>(j.folders().size())) {
                browsingId = j.folders()[m_openFolder].id;
            }
            int idx = j.folderIndexById(folderId);
            if (idx >= 0) {
                j.deleteFolder(idx);
            }
            j.save();

            this->exitSelectMode();
            if (!browsingId.empty()) {
                int newIdx = j.folderIndexById(browsingId);
                m_openFolder = newIdx;
                if (newIdx >= 0) {
                    m_currentParentFolderId = j.folders()[newIdx].id;
                } else {
                    m_currentParentFolderId.clear();
                }
            } else {
                m_openFolder = -1;
                m_currentParentFolderId.clear();
            }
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

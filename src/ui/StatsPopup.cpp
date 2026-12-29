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

constexpr float kPopupWidth = 460.f;
constexpr float kPopupHeight = 268.f;
constexpr float kTabScale = 0.52f;
constexpr float kButtonScale = 0.48f;
constexpr float kTabY = 212.f;
constexpr float kButtonY = 30.f;
constexpr float kCenterX = 230.f;
constexpr float kSessionWidth = 424.f;
constexpr float kSessionHeight = 134.f;
constexpr float kListWidth = 404.f;
constexpr float kRowWidth = 392.f;
constexpr float kRowGap = 4.f;

const ccColor3B kGold{255, 224, 130};
const ccColor3B kText{240, 242, 250};
const ccColor3B kMuted{190, 196, 214};

Label* addLabel(
    CCNode* parent,
    std::string const& id,
    std::string const& text,
    float scale,
    ccColor3B color,
    CCPoint position,
    CCPoint anchor = {0.5f, 0.5f}
) {
    auto* label = Label::create(text, "bigFont.fnt");
    if (!label) return nullptr;
    label->setID(id);
    label->setScale(scale);
    label->setColor(color);
    label->setAnchorPoint(anchor);
    label->setPosition(position);
    parent->addChild(label);
    return label;
}

Label* addRichLabel(
    CCNode* parent,
    std::string const& id,
    std::string const& text,
    float scale,
    ccColor3B color,
    CCPoint position,
    CCPoint anchor = {0.5f, 0.5f}
) {
    auto* label = Label::createRich(text, "bigFont.fnt");
    if (!label) return nullptr;
    label->setID(id);
    label->setScale(scale);
    label->setColor(color);
    label->setAnchorPoint(anchor);
    label->setPosition(position);
    parent->addChild(label);
    return label;
}

CCLayerColor* addRect(
    CCNode* parent,
    std::string const& id,
    float x,
    float y,
    float width,
    float height,
    ccColor4B color,
    int zOrder = 0
) {
    auto* rect = CCLayerColor::create(color, width, height);
    if (!rect) return nullptr;
    rect->setID(id);
    rect->setPosition({x, y});
    parent->addChild(rect, zOrder);
    return rect;
}

NineSlice* addCard(
    CCNode* parent,
    std::string const& id,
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
    card->setID(id);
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

}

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
    if (!Popup::init(kPopupWidth, kPopupHeight, "GJ_square01.png")) return false;
    this->setID("stats-popup"_spr);
    this->setTitle("Daily Progress Journal");

    if (!Journal::get().loaded()) {
        Journal::get().load();
    }
    dpj::syncLiveProgress();

    m_sessionTab = CCNode::create();
    m_sessionTab->setID("session-tab"_spr);
    m_sessionTab->setPosition({0.f, 0.f});
    m_mainLayer->addChild(m_sessionTab, 2);

    m_journalTab = CCNode::create();
    m_journalTab->setID("journal-tab"_spr);
    m_journalTab->setPosition({0.f, 0.f});
    m_mainLayer->addChild(m_journalTab, 2);

    m_journalBody = CCNode::create();
    m_journalBody->setID("journal-body"_spr);
    m_journalBody->setPosition({0.f, 0.f});
    m_journalTab->addChild(m_journalBody, 1);

    m_searchInput = TextInput::create({270.f, 22.f}, "Search folder...", "bigFont.fnt");
    if (m_searchInput) {
        m_searchInput->setID("search-input"_spr);
        m_searchInput->setPosition({216.f, 177.f});
        m_searchInput->setMaxCharCount(32);
        m_searchInput->setFontScale(0.44f);
        m_searchInput->setPlaceholderScale(0.42f);
        m_searchInput->setPadding({8.f, 2.f});
        m_searchInput->setCallback([this](std::string const& value) {
            m_searchQuery = value;
            if (m_tab == Tab::Journal && m_openFolder < 0) {
                this->rebuildJournal();
                if (m_selectMode) {
                    this->updateBottomButtons();
                }
            }
        });
        m_searchInput->setVisible(false);
        m_journalTab->addChild(m_searchInput, 5);
    }

    m_searchMenu = CCMenu::create();
    m_searchMenu->setID("search-menu"_spr);
    m_searchMenu->setPosition({0.f, 0.f});
    if (auto* clearSpr = CCSprite::createWithSpriteFrameName("GJ_deleteBtn_001.png")) {
        clearSpr->setID("clear-search-sprite"_spr);
        clearSpr->setScale(0.48f);
        auto* clearItem = CCMenuItemExt::createSpriteExtra(clearSpr, [this](CCMenuItemSpriteExtra*) {
            this->clearSearch();
        });
        clearItem->setID("clear-search-button"_spr);
        clearItem->setPosition({368.f, 177.f});
        m_searchMenu->addChild(clearItem, 2);
    }
    m_searchMenu->setVisible(false);
    m_journalTab->addChild(m_searchMenu, 6);

    auto addTab = [this](
        char const* text,
        std::string const& id,
        float x,
        ButtonSprite** outSprite,
        geode::Function<void(CCMenuItemSpriteExtra*)> onClick
    ) -> CCMenuItemSpriteExtra* {
        auto* spr = ButtonSprite::create(text, "bigFont.fnt", "GJ_button_04.png", kTabScale);
        spr->setID(id + "-sprite");
        auto* item = CCMenuItemExt::createSpriteExtra(spr, std::move(onClick));
        item->setID(id);
        item->setPosition({x, kTabY});
        m_buttonMenu->addChild(item, 2);
        if (outSprite) *outSprite = spr;
        return item;
    };

    m_tabSessionBtn = addTab(
        "Current Session",
        "session-tab-button"_spr,
        135.f,
        &m_tabSessionSpr,
        [this](CCMenuItemSpriteExtra*) {
            this->selectTab(Tab::Session);
        }
    );
    m_tabJournalBtn = addTab(
        "Folders & History",
        "journal-tab-button"_spr,
        325.f,
        &m_tabJournalSpr,
        [this](CCMenuItemSpriteExtra*) {
            this->selectTab(Tab::Journal);
        }
    );

    auto addBottom = [this](
        char const* text,
        char const* background,
        std::string const& id,
        ButtonSprite** outSprite,
        geode::Function<void(CCMenuItemSpriteExtra*)> onClick
    ) -> CCMenuItemSpriteExtra* {
        auto* spr = ButtonSprite::create(text, "bigFont.fnt", background, kButtonScale);
        spr->setID(id + "-sprite");
        auto* item = CCMenuItemExt::createSpriteExtra(spr, std::move(onClick));
        item->setID(id);
        item->setPosition({kCenterX, kButtonY});
        m_buttonMenu->addChild(item, 2);
        if (outSprite) *outSprite = spr;
        return item;
    };

    m_saveBtn = addBottom("Save to Folder", "GJ_button_01.png", "save-session-button"_spr, nullptr, [this](CCMenuItemSpriteExtra*) {
        this->saveSession();
    });
    m_newFolderBtn = addBottom("+ New Folder", "GJ_button_01.png", "new-folder-button"_spr, nullptr, [this](CCMenuItemSpriteExtra*) {
        this->openNewFolder();
    });
    m_backBtn = addBottom("Back", "GJ_button_04.png", "back-button"_spr, nullptr, [this](CCMenuItemSpriteExtra*) {
        this->goBack();
    });
    m_copyBtn = addBottom("Copy Journal", "GJ_button_04.png", "copy-journal-button"_spr, nullptr, [this](CCMenuItemSpriteExtra*) {
        this->copyJournal();
    });
    m_selectBtn = addBottom("Select", "GJ_button_04.png", "select-button"_spr, &m_selectSpr, [this](CCMenuItemSpriteExtra*) {
        this->toggleSelectMode();
    });
    m_selectAllBtn = addBottom("Select All", "GJ_button_04.png", "select-all-button"_spr, &m_selectAllSpr, [this](CCMenuItemSpriteExtra*) {
        this->toggleSelectAll();
    });
    m_deleteSelectedBtn = addBottom("Delete Selected (0)", "GJ_button_06.png", "delete-selected-button"_spr, &m_deleteSelectedSpr, [this](CCMenuItemSpriteExtra*) {
        this->deleteSelected();
    });

    this->rebuildAll();
    return true;
}

void StatsPopup::rebuildAll() {
    bool isSession = m_tab == Tab::Session;
    if (isSession) {
        if (m_searchInput && m_searchInput->isFocused()) {
            m_searchInput->unfocus();
        }
        m_sessionTab->setVisible(true);
        m_journalTab->setVisible(false);
        this->buildSessionView();
    } else {
        m_sessionTab->setVisible(false);
        m_journalTab->setVisible(true);
        this->rebuildJournal();
    }
    if (m_sessionScroll) {
        m_sessionScroll->setVisible(isSession);
    }
    this->updateTabButtons();
    this->updateBottomButtons();
}

void StatsPopup::updateTabButtons() {
    if (m_tabSessionSpr) {
        m_tabSessionSpr->updateBGImage(m_tab == Tab::Session ? "GJ_button_01.png" : "GJ_button_04.png");
    }
    if (m_tabJournalSpr) {
        m_tabJournalSpr->updateBGImage(m_tab == Tab::Journal ? "GJ_button_01.png" : "GJ_button_04.png");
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
        std::vector<int> visible = this->filteredFolderIndices();
        std::vector<int> kept;
        for (int idx : m_selectedFolders) {
            if (std::find(visible.begin(), visible.end(), idx) != visible.end()) {
                kept.push_back(idx);
            }
        }
        std::sort(kept.begin(), kept.end());
        kept.erase(std::unique(kept.begin(), kept.end()), kept.end());
        m_selectedFolders = std::move(kept);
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

    if (m_selectAllSpr) {
        m_selectAllSpr->setString(m_selectAllText.c_str());
    }
    if (m_deleteSelectedSpr) {
        m_deleteSelectedSpr->setString(m_deleteSelectedText.c_str());
    }
    bool active = m_selectMode && selected > 0;
    if (m_deleteSelectedBtn) {
        m_deleteSelectedBtn->setEnabled(active);
        m_deleteSelectedBtn->setOpacity(active ? 255 : 130);
    }
    if (m_deleteSelectedSpr) {
        m_deleteSelectedSpr->setOpacity(active ? 255 : 120);
    }
}

void StatsPopup::layoutBottomBar() {
    struct Item {
        CCMenuItemSpriteExtra* node = nullptr;
        std::string text;
    };
    std::vector<Item> items;
    auto add = [&items](CCMenuItemSpriteExtra* node, std::string const& text) {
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
        add(m_newFolderBtn, "+ New Folder");
        add(m_copyBtn, "Copy Journal");
        add(m_selectBtn, "Select");
    }
    if (items.empty()) return;

    constexpr float kMargin = 18.f;
    constexpr float kDefaultGap = 16.f;
    constexpr float kMinGap = 6.f;

    std::vector<float> widths;
    widths.reserve(items.size());
    float sum = 0.f;
    for (auto const& entry : items) {
        auto* tmp = Label::create(entry.text, "bigFont.fnt");
        float width = tmp ? tmp->getContentSize().width * kButtonScale + 16.f : 60.f;
        widths.push_back(width);
        sum += width;
    }

    float gap = kDefaultGap;
    if (items.size() > 1) {
        float maxGap = (kPopupWidth - 2.f * kMargin - sum) / static_cast<float>(items.size() - 1);
        gap = std::max(kMinGap, std::min(kDefaultGap, maxGap));
    }
    float total = sum + gap * static_cast<float>(items.size() - 1);
    float x = (kPopupWidth - total) * 0.5f;
    for (size_t i = 0; i < items.size(); ++i) {
        items[i].node->setPosition({x + widths[i] * 0.5f, kButtonY});
        x += widths[i] + gap;
    }
}

void StatsPopup::updateBottomButtons() {
    auto showItem = [](CCMenuItemSpriteExtra* node, bool visible) {
        if (!node) return;
        node->setVisible(visible);
        node->setEnabled(visible);
    };

    bool sessionTab = m_tab == Tab::Session;
    bool journalTab = m_tab == Tab::Journal;
    bool detail = journalTab && m_openFolder >= 0;
    bool selecting = journalTab && m_selectMode;

    showItem(m_saveBtn, sessionTab);
    showItem(m_newFolderBtn, journalTab && !detail && !selecting);
    showItem(m_backBtn, detail && !selecting);
    showItem(m_selectBtn, journalTab);
    showItem(m_selectAllBtn, selecting);
    showItem(m_deleteSelectedBtn, selecting);
    showItem(m_copyBtn, !selecting);

    if (m_selectSpr) {
        m_selectSpr->setString(m_selectMode ? "Cancel" : "Select");
    }
    if (selecting) {
        this->updateSelectionButtons();
    }
    this->layoutBottomBar();
}

void StatsPopup::buildSessionView() {
    m_sessionTab->removeAllChildren();
    auto const& s = session();

    constexpr float kAnalyticsGap = 10.f;
    constexpr float kAnalyticsHeight = 84.f;
    const float contentHeight = kSessionHeight + kAnalyticsGap + kAnalyticsHeight;

    m_sessionScroll = ScrollLayer::create({kSessionWidth, kSessionHeight});
    m_sessionScroll->setID("session-scroll"_spr);
    m_sessionScroll->setPosition({kCenterX, 125.f});
    m_sessionScroll->enableScrollClipping(true);
    m_sessionScroll->setVisible(true);
    m_sessionTab->addChild(m_sessionScroll, 2);

    auto* content = m_sessionScroll->m_contentLayer;
    content->setContentSize({kSessionWidth, contentHeight});
    content->setID("session-content"_spr);

    auto* root = CCNode::create();
    root->setID("session-root"_spr);
    root->setContentSize({kSessionWidth, kSessionHeight});
    root->setAnchorPoint({0.f, 0.f});
    root->setPosition({-18.f, contentHeight - kSessionHeight - 58.f});
    content->addChild(root, 1);

    std::array<int, 20> buckets{};
    int maxCount = 0;
    for (int i = 0; i < 100; ++i) {
        int bucket = i / 5;
        buckets[bucket] += s.deathMap[i];
        maxCount = std::max(maxCount, buckets[bucket]);
    }

    this->buildSessionSummary(root, s, buckets, maxCount);
    this->buildSessionStats(root, s, buckets);
    this->buildTopRuns(root, s);
    this->buildAdvancedAnalytics(root, s, 58.f - kAnalyticsGap - kAnalyticsHeight);

    m_sessionScroll->scrollToTop();
    content->setPositionY(kSessionHeight - contentHeight);
}

void StatsPopup::buildSessionSummary(
    CCNode* root,
    Session const& s,
    std::array<int, 20> const& buckets,
    int maxCount
) {
    addCard(root, "summary-card"_spr, 18.f, 134.f, 424.f, 58.f, {0, 0, 0}, 75);

    std::string levelName = s.levelName.empty() ? "No active session" : s.levelName;
    addLabel(root, "level-label"_spr, "Level: " + truncateText(levelName, 26), 0.38f, kGold, {32.f, 180.f}, {0.f, 0.5f});
    addRichLabel(
        root,
        "best-label"_spr,
        fmt::format("Today's Best: <cy>{}%</c>", std::clamp(s.bestPercent, 0, 100)),
        0.36f,
        kText,
        {428.f, 180.f},
        {1.f, 0.5f}
    );
    addLabel(root, "death-map-label"_spr, "Death Map (0% -> 100%)", 0.30f, kMuted, {32.f, 164.f}, {0.f, 0.5f});
    this->buildDeathMap(root, buckets, maxCount);
}

void StatsPopup::buildDeathMap(CCNode* root, std::array<int, 20> const& buckets, int maxCount) {
    constexpr float barX = 54.f;
    constexpr float barY = 141.f;
    constexpr float barWidth = 352.f;
    constexpr float barHeight = 16.f;

    addRect(root, "death-map-frame"_spr, barX, barY, barWidth, barHeight, {255, 255, 255, 65}, 1);
    addRect(root, "death-map-back"_spr, barX + 1.f, barY + 1.f, barWidth - 2.f, barHeight - 2.f, {0, 0, 0, 150}, 2);

    const float innerX = barX + 2.f;
    const float innerY = barY + 2.f;
    const float innerW = barWidth - 4.f;
    const float innerH = barHeight - 4.f;
    constexpr float gap = 1.f;
    constexpr int bucketCount = 20;
    const float segmentW = (innerW - gap * static_cast<float>(bucketCount - 1)) / static_cast<float>(bucketCount);
    for (int i = 0; i < bucketCount; ++i) {
        float t = maxCount > 0 ? static_cast<float>(buckets[i]) / static_cast<float>(maxCount) : 0.f;
        ccColor3B color = heatColor(t);
        GLubyte alpha = buckets[i] > 0
            ? static_cast<GLubyte>(std::min(255.f, 160.f + 95.f * t))
            : static_cast<GLubyte>(110);
        addRect(
            root,
            fmt::format("{}-{}", "death-map-segment"_spr, i),
            innerX + i * (segmentW + gap),
            innerY,
            segmentW,
            innerH,
            {color.r, color.g, color.b, alpha},
            3
        );
    }
    addLabel(root, "death-map-min"_spr, "0%", 0.26f, {200, 206, 224}, {39.f, 149.f});
    addLabel(root, "death-map-max"_spr, "100%", 0.26f, {200, 206, 224}, {423.f, 149.f});
}

void StatsPopup::buildSessionStats(CCNode* root, Session const& s, std::array<int, 20> const& buckets) {
    addCard(root, "stats-card"_spr, 18.f, 58.f, 240.f, 74.f, {0, 0, 0}, 75);
    addLabel(root, "stats-title"_spr, "Session Stats", 0.32f, kGold, {30.f, 121.f}, {0.f, 0.5f});

    addRect(root, "valid-marker"_spr, 30.f, 102.f, 4.f, 12.f, {90, 220, 130, 235}, 1);
    addLabel(
        root,
        "valid-label"_spr,
        fmt::format("Valid Attempts: {} / {}", s.validAttempts, s.totalAttempts),
        0.30f,
        kText,
        {40.f, 108.f},
        {0.f, 0.5f}
    );

    int critical = dpj::mostCriticalGameMode(s);
    std::string criticalText = "Critical Gamemode: none";
    if (critical >= 0) {
        int criticalDeaths = s.deathsByMode[critical];
        criticalText = fmt::format("Critical Gamemode: {} ({} {})",
            dpj::gameModeName(critical), criticalDeaths, criticalDeaths == 1 ? "death" : "deaths");
    }
    addRect(root, "critical-marker"_spr, 30.f, 86.f, 4.f, 12.f, {110, 170, 255, 235}, 1);
    addLabel(root, "critical-label"_spr, truncateText(criticalText, 36), 0.29f, kText, {40.f, 92.f}, {0.f, 0.5f});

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

    addRect(root, "choke-marker"_spr, 30.f, 71.f, 4.f, 12.f, {255, 170, 80, 235}, 1);
    addLabel(root, "choke-title"_spr, "Top 3 Chokepoints:", 0.29f, kGold, {40.f, 77.f}, {0.f, 0.5f});
    addLabel(root, "choke-label"_spr, truncateText(chokeLine, 40), 0.27f, {230, 234, 246}, {40.f, 65.f}, {0.f, 0.5f});
}

void StatsPopup::buildTopRuns(CCNode* root, Session const& s) {
    addCard(root, "top-runs-card"_spr, 266.f, 58.f, 176.f, 74.f, {0, 0, 0}, 75);
    addLabel(root, "top-runs-title"_spr, "Today's Top Runs:", 0.32f, kGold, {278.f, 121.f}, {0.f, 0.5f});

    auto top = dpj::topRuns(s, 3);
    if (top.empty()) {
        addLabel(root, "top-runs-empty"_spr, "No runs recorded", 0.30f, kMuted, {278.f, 104.f}, {0.f, 0.5f});
        return;
    }
    const ccColor4B medalColors[3] = {
        {255, 213, 96, 240},
        {200, 208, 226, 240},
        {214, 154, 96, 240}
    };
    for (size_t i = 0; i < top.size() && i < 3; ++i) {
        float rowY = 103.f - static_cast<float>(i) * 16.f;
        auto const& run = top[i];
        addRect(
            root,
            fmt::format("{}-{}", "top-run-marker"_spr, i),
            278.f,
            rowY - 5.f,
            3.f,
            10.f,
            medalColors[i],
            1
        );
        std::string runText = fmt::format("{}% -> {}%{}",
            run.fromPercent, run.toPercent, run.practice ? " (P)" : "");
        addLabel(
            root,
            fmt::format("{}-{}", "top-run-label"_spr, i),
            truncateText(runText, 22),
            0.30f,
            kText,
            {286.f, rowY},
            {0.f, 0.5f}
        );
    }
}

void StatsPopup::buildAdvancedAnalytics(CCNode* root, Session const& s, float analyticsY) {
    constexpr float kHeight = 84.f;
    addCard(root, "analytics-card"_spr, 18.f, analyticsY, 424.f, kHeight, {0, 0, 0}, 85);
    addLabel(root, "analytics-title"_spr, "Advanced Analytics", 0.32f, kGold,
        {30.f, analyticsY + kHeight - 13.f}, {0.f, 0.5f});

    float avg = dpj::recentValidRunsAverage(s, 20);
    std::string consistencyText = avg >= 0.f
        ? fmt::format("Consistency (Last 20): {:.1f}%", avg)
        : std::string("Consistency (Last 20): --");
    const float row1Y = analyticsY + kHeight - 32.f;
    addRect(root, "consistency-marker"_spr, 30.f, row1Y - 5.f, 4.f, 10.f, {90, 220, 130, 235}, 1);
    addLabel(root, "consistency-label"_spr, consistencyText, 0.29f, kText, {40.f, row1Y}, {0.f, 0.5f});

    int totalSeconds = std::max(0, static_cast<int>(s.playtimeSeconds));
    int minutes = totalSeconds / 60;
    int seconds = totalSeconds % 60;
    const float row2Y = row1Y - 15.f;
    addRect(root, "playtime-marker"_spr, 30.f, row2Y - 5.f, 4.f, 10.f, {110, 170, 255, 235}, 1);
    addLabel(
        root,
        "playtime-label"_spr,
        fmt::format("Session Playtime: {:02d}m {:02d}s", minutes, seconds),
        0.29f,
        kText,
        {40.f, row2Y},
        {0.f, 0.5f}
    );

    std::string breakdown;
    for (int i = 0; i < dpj::kGameModeCount; ++i) {
        if (s.deathsByMode[i] <= 0) continue;
        if (!breakdown.empty()) breakdown += " | ";
        breakdown += fmt::format("{}: {}", dpj::gameModeName(i), s.deathsByMode[i]);
    }
    if (breakdown.empty()) breakdown = "none";
    const float row3Y = row2Y - 15.f;
    addRect(root, "gamemode-marker"_spr, 30.f, row3Y - 5.f, 4.f, 10.f, {255, 170, 80, 235}, 1);
    auto* deathsLabel = addLabel(
        root,
        "gamemode-label"_spr,
        fmt::format("Gamemode Deaths: {}", breakdown),
        0.28f,
        kText,
        {40.f, row3Y},
        {0.f, 0.5f}
    );
    if (deathsLabel) {
        deathsLabel->setLimitLabelWidth(392.f, 0.28f, 0.18f);
    }
}

CCMenu* StatsPopup::createRowMenu(std::string const& id, float width, float height) {
    auto* menu = CCMenu::create();
    menu->setID(id);
    menu->setPosition({0.f, 0.f});
    menu->setContentSize({width, height});
    return menu;
}

void StatsPopup::createFolderCard(
    CCNode* parent,
    int folderIndex,
    float x,
    float bottom,
    float width,
    float height,
    CCMenu* openMenu,
    CCMenu* deleteMenu,
    CCMenu* moveMenu,
    CCMenu* selectMenu,
    bool allowSelect
) {
    auto& journal = Journal::get();
    auto const& folders = journal.folders();
    if (folderIndex < 0 || folderIndex >= static_cast<int>(folders.size())) return;
    auto const& folder = folders[folderIndex];

    auto withFolder = [folderIndex](auto base) {
        return fmt::format("{}-{}", base, folderIndex);
    };

    float rowCenterY = bottom + height * 0.5f;

    addCard(parent, withFolder("folder-card"_spr), x, bottom, width, height, {26, 32, 52}, 230, 0);
    addRect(parent, withFolder("folder-accent"_spr), x + 2.f, bottom + 3.f, 3.f, height - 6.f, {255, 214, 100, 220}, 1);

    addCard(parent, withFolder("folder-icon-frame"_spr), x + 8.f, rowCenterY - 10.f, 26.f, 20.f, {14, 18, 32}, 200, 1);
    if (auto* icon = CCSprite::createWithSpriteFrameName("gj_folderBtn_001.png")) {
        icon->setID(withFolder("folder-icon"_spr));
        icon->setScale(0.62f);
        icon->setPosition({x + 21.f, rowCenterY});
        parent->addChild(icon, 2);
    }

    int subCount = static_cast<int>(journal.childFolderIndices(folder.id).size());
    int totalSaves = journal.folderTotalEntries(folder);
    bool hasSubfolders = subCount > 0;
    int ownSaves = static_cast<int>(folder.entries.size());

    constexpr float badgeH = 18.f;
    constexpr float bestW = 72.f;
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

    const float badgesRight = x + width - 84.f;
    const float bestX = badgesRight - bestW;
    const float savesX = bestX - 4.f - savesW;
    const float nameMaxW = std::max(36.f, savesX - 6.f - (x + 40.f));

    auto* nameLabel = addLabel(parent, withFolder("folder-name"_spr), folder.name, 0.36f, {255, 240, 200},
        {x + 40.f, rowCenterY}, {0.f, 0.5f});
    if (nameLabel) {
        nameLabel->setLimitLabelWidth(nameMaxW, 0.36f, 0.20f);
    }

    addCard(parent, withFolder("folder-best-badge"_spr), bestX, rowCenterY - badgeH * 0.5f, bestW, badgeH, {15, 20, 35}, 210, 1);
    auto* bestLabel = addLabel(parent, withFolder("folder-best-label"_spr), bestText, 0.34f, {255, 225, 90},
        {bestX + bestW * 0.5f, rowCenterY});
    if (bestLabel) {
        bestLabel->setLimitLabelWidth(bestW - 8.f, 0.34f, 0.22f);
    }

    addCard(parent, withFolder("folder-saves-badge"_spr), savesX, rowCenterY - badgeH * 0.5f, savesW, badgeH, {15, 20, 35}, 210, 1);
    auto* savesLabel = addLabel(parent, withFolder("folder-saves-label"_spr), savesText, savesScale,
        hasSubfolders ? ccColor3B{140, 230, 255} : ccColor3B{120, 255, 140},
        {savesX + savesW * 0.5f, rowCenterY});
    if (savesLabel) {
        savesLabel->setLimitLabelWidth(savesW - 8.f, savesScale, 0.20f);
    }

    if (m_selectMode && allowSelect) {
        Ref<CCSprite> check;
        if (auto* spr = CCSprite::createWithSpriteFrameName(this->isFolderSelected(folderIndex) ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png")) {
            spr->setID(withFolder("folder-check"_spr));
            spr->setScale(0.72f);
            spr->setPosition({x + width - 21.f, rowCenterY});
            parent->addChild(spr, 3);
            check = spr;
        }
        size_t row = m_folderChecks.size();
        m_folderChecks.push_back(check);

        auto* hit = CCNode::create();
        hit->setID(withFolder("folder-select-hit"_spr));
        hit->setContentSize({width, height});
        auto* selectItem = CCMenuItemExt::createSpriteExtra(hit, [this, folderIndex, row](CCMenuItemSpriteExtra*) {
            this->toggleFolderSelected(folderIndex, row);
        });
        selectItem->setID(withFolder("select-folder-button"_spr));
        selectItem->setPosition({x + width * 0.5f, rowCenterY});
        if (selectMenu) selectMenu->addChild(selectItem, 1);
        return;
    }

    float clickableW = m_selectMode ? width : (width - 84.f);
    auto* hit = CCNode::create();
    hit->setID(withFolder("open-folder-hit"_spr));
    hit->setContentSize({clickableW, height});
    auto* rowItem = CCMenuItemExt::createSpriteExtra(hit, [this, folderIndex](CCMenuItemSpriteExtra*) {
        this->openFolder(folderIndex);
    });
    rowItem->setID(withFolder("open-folder-button"_spr));
    rowItem->setPosition({x + clickableW * 0.5f, rowCenterY});
    if (openMenu) openMenu->addChild(rowItem, 1);

    if (m_selectMode) return;

    auto* moveNode = CCNode::create();
    moveNode->setID(withFolder("move-folder-node"_spr));
    moveNode->setContentSize({40.f, 20.f});
    addCard(moveNode, withFolder("move-folder-card"_spr), 0.f, 0.f, 40.f, 20.f, {28, 44, 84}, 235, 0);
    auto* moveLabel = addLabel(moveNode, withFolder("move-folder-label"_spr), "Move", 0.32f, {255, 228, 140}, {20.f, 10.f});
    if (moveLabel) {
        moveLabel->setLimitLabelWidth(34.f, 0.32f, 0.22f);
    }
    auto* moveItem = CCMenuItemExt::createSpriteExtra(moveNode, [this, folderIndex](CCMenuItemSpriteExtra*) {
        this->openMoveFolder(folderIndex);
    });
    moveItem->setID(withFolder("move-folder-button"_spr));
    moveItem->setPosition({x + width - 60.f, rowCenterY});
    if (moveMenu) moveMenu->addChild(moveItem, 2);

    if (auto* deleteSpr = CCSprite::createWithSpriteFrameName("GJ_deleteBtn_001.png")) {
        deleteSpr->setID(withFolder("delete-folder-sprite"_spr));
        deleteSpr->setScale(0.58f);
        auto* deleteItem = CCMenuItemExt::createSpriteExtra(deleteSpr, [this, folderIndex](CCMenuItemSpriteExtra*) {
            this->confirmDeleteFolder(folderIndex);
        });
        deleteItem->setID(withFolder("delete-folder-button"_spr));
        deleteItem->setPosition({x + width - 21.f, rowCenterY});
        if (deleteMenu) deleteMenu->addChild(deleteItem, 2);
    }
}

void StatsPopup::createEntryCard(
    CCNode* parent,
    int entryIndex,
    size_t position,
    float x,
    float bottom,
    float width,
    float height,
    CCMenu* trashMenu,
    CCMenu* selectMenu
) {
    auto const& folder = Journal::get().folders()[m_openFolder];
    auto const& entry = folder.entries[entryIndex];
    float rowCenterY = bottom + height * 0.5f;

    auto withEntry = [position](auto base) {
        return fmt::format("{}-{}", base, position);
    };

    addCard(parent, withEntry("entry-card"_spr), x, bottom, width, height, {22, 28, 46}, 225, 0);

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

    auto* line1Label = addRichLabel(parent, withEntry("entry-summary"_spr), line1, 0.34f, {255, 240, 190},
        {x + 12.f, bottom + height - 14.f}, {0.f, 0.5f});
    if (line1Label) {
        line1Label->setLimitLabelWidth(width - 55.f, 0.34f, 0.22f);
    }
    auto* line2Label = addLabel(parent, withEntry("entry-runs"_spr), line2, 0.33f, {210, 218, 236},
        {x + 12.f, bottom + 14.f}, {0.f, 0.5f});
    if (line2Label) {
        line2Label->setLimitLabelWidth(width - 55.f, 0.33f, 0.22f);
    }

    if (m_selectMode) {
        Ref<CCSprite> check;
        if (auto* spr = CCSprite::createWithSpriteFrameName(this->isEntrySelected(entryIndex) ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png")) {
            spr->setID(withEntry("entry-check"_spr));
            spr->setScale(0.7f);
            spr->setPosition({x + width - 22.f, rowCenterY});
            parent->addChild(spr, 3);
            check = spr;
        }
        size_t row = m_entryChecks.size();
        m_entryChecks.push_back(check);

        auto* hit = CCNode::create();
        hit->setID(withEntry("entry-select-hit"_spr));
        hit->setContentSize({width, height});
        auto* selectItem = CCMenuItemExt::createSpriteExtra(hit, [this, entryIndex, row](CCMenuItemSpriteExtra*) {
            this->toggleEntrySelected(entryIndex, row);
        });
        selectItem->setID(withEntry("select-entry-button"_spr));
        selectItem->setPosition({x + width * 0.5f, rowCenterY});
        if (selectMenu) selectMenu->addChild(selectItem, 1);
    } else if (auto* trashSpr = CCSprite::createWithSpriteFrameName("GJ_trashBtn_001.png")) {
        trashSpr->setID(withEntry("delete-entry-sprite"_spr));
        trashSpr->setScale(0.55f);
        auto* trashItem = CCMenuItemExt::createSpriteExtra(trashSpr, [this, entryIndex](CCMenuItemSpriteExtra*) {
            this->confirmDeleteEntry(entryIndex);
        });
        trashItem->setID(withEntry("delete-entry-button"_spr));
        trashItem->setPosition({x + width - 22.f, rowCenterY});
        if (trashMenu) trashMenu->addChild(trashItem, 2);
    }
}

void StatsPopup::rebuildJournal() {
    m_scroll = nullptr;
    m_journalBody->removeAllChildren();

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

    addCard(m_journalBody, "journal-card"_spr, 18.f, 58.f, 424.f, 134.f, {0, 0, 0}, 75);

    if (m_openFolder < 0) {
        this->buildFolderListView();
    } else {
        this->buildFolderDetailView();
    }
}

void StatsPopup::buildFolderListView() {
    m_folderChecks.clear();
    auto& journal = Journal::get();
    if (journal.folders().empty()) {
        addLabel(m_journalBody, "empty-folders-title"_spr, "No saved folders.", 0.38f, {230, 234, 246}, {230.f, 130.f});
        addLabel(m_journalBody, "empty-folders-hint"_spr, "Save a session or create a new folder.", 0.30f, {185, 192, 214}, {230.f, 110.f});
        return;
    }

    std::vector<int> visibleFolders = this->filteredFolderIndices();
    if (visibleFolders.empty()) {
        addLabel(m_journalBody, "empty-search-label"_spr, "No folders match your search.", 0.34f, {230, 234, 246}, {230.f, 110.f});
        return;
    }

    constexpr float listHeight = 98.f;
    constexpr float rowHeight = 32.f;
    const float rowX = (kListWidth - kRowWidth) * 0.5f;

    m_scroll = ScrollLayer::create({kListWidth, listHeight});
    m_scroll->setID("folder-scroll"_spr);
    m_scroll->setPosition({kCenterX, 111.f});
    m_journalBody->addChild(m_scroll, 2);

    size_t folderCount = visibleFolders.size();
    float total = static_cast<float>(folderCount) * rowHeight
        + (folderCount > 1 ? static_cast<float>(folderCount - 1) * kRowGap : 0.f);
    float contentHeight = std::max(listHeight, total);
    auto* content = m_scroll->m_contentLayer;
    content->setContentSize({kListWidth, contentHeight});
    content->setID("folder-list-content"_spr);

    auto* rowClickMenu = this->createRowMenu("folder-open-menu"_spr, kListWidth, contentHeight);
    auto* deleteMenu = this->createRowMenu("folder-delete-menu"_spr, kListWidth, contentHeight);
    auto* moveMenu = this->createRowMenu("folder-move-menu"_spr, kListWidth, contentHeight);
    auto* selectFolderMenu = this->createRowMenu("folder-select-menu"_spr, kListWidth, contentHeight);

    for (size_t pos = 0; pos < folderCount; ++pos) {
        int folderIndex = visibleFolders[pos];
        float rowBottom = contentHeight - static_cast<float>(pos) * (rowHeight + kRowGap) - rowHeight;
        this->createFolderCard(content, folderIndex, rowX, rowBottom, kRowWidth, rowHeight,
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
}

void StatsPopup::buildFolderDetailView() {
    m_entryChecks.clear();
    auto& journal = Journal::get();
    auto const& folder = journal.folders()[m_openFolder];

    auto* headerLabel = addLabel(
        m_journalBody,
        "folder-header"_spr,
        fmt::format("{}  -  Best: {}%", folderBreadcrumb(journal, m_openFolder), journal.folderBest(folder)),
        0.36f,
        kGold,
        {230.f, 180.f}
    );
    if (headerLabel) {
        headerLabel->setLimitLabelWidth(400.f, 0.36f, 0.22f);
    }

    auto childFolders = journal.childFolderIndices(folder.id);
    if (childFolders.empty() && folder.entries.empty()) {
        addLabel(m_journalBody, "folder-empty-label"_spr, "No saves in this folder.", 0.34f, {230, 234, 246}, {230.f, 125.f});
        if (m_selectMode) {
            this->exitSelectMode();
        }
        return;
    }

    std::vector<int> order(folder.entries.size());
    for (size_t i = 0; i < order.size(); ++i) {
        order[i] = static_cast<int>(i);
    }
    if (order.size() > 1) {
        std::sort(order.begin(), order.end(), [&folder](int a, int b) {
            auto const& ea = folder.entries[a];
            auto const& eb = folder.entries[b];
            if (ea.timestamp != eb.timestamp) return ea.timestamp > eb.timestamp;
            return a < b;
        });
    }

    constexpr float listHeight = 102.f;
    constexpr float folderRowHeight = 32.f;
    constexpr float entryRowHeight = 46.f;
    const float rowX = (kListWidth - kRowWidth) * 0.5f;

    float total = 0.f;
    int rowCount = 0;
    auto addRowHeight = [&total, &rowCount](float h) {
        if (rowCount > 0) total += kRowGap;
        total += h;
        ++rowCount;
    };
    for (size_t i = 0; i < childFolders.size(); ++i) addRowHeight(folderRowHeight);
    for (size_t i = 0; i < order.size(); ++i) addRowHeight(entryRowHeight);

    float contentHeight = std::max(listHeight, total);
    m_scroll = ScrollLayer::create({kListWidth, listHeight});
    m_scroll->setID("folder-detail-scroll"_spr);
    m_scroll->setPosition({kCenterX, 120.f});
    m_journalBody->addChild(m_scroll, 2);

    auto* content = m_scroll->m_contentLayer;
    content->setContentSize({kListWidth, contentHeight});
    content->setID("folder-detail-content"_spr);

    auto* rowClickMenu = this->createRowMenu("detail-open-menu"_spr, kListWidth, contentHeight);
    auto* deleteMenu = this->createRowMenu("detail-folder-delete-menu"_spr, kListWidth, contentHeight);
    auto* moveMenu = this->createRowMenu("detail-folder-move-menu"_spr, kListWidth, contentHeight);
    auto* trashMenu = this->createRowMenu("entry-trash-menu"_spr, kListWidth, contentHeight);
    auto* selectEntryMenu = this->createRowMenu("entry-select-menu"_spr, kListWidth, contentHeight);

    float cursorTop = contentHeight;
    for (size_t i = 0; i < childFolders.size(); ++i) {
        float rowBottom = cursorTop - folderRowHeight;
        this->createFolderCard(content, childFolders[i], rowX, rowBottom, kRowWidth, folderRowHeight,
            rowClickMenu, deleteMenu, moveMenu, nullptr, false);
        cursorTop = rowBottom - kRowGap;
    }

    for (size_t pos = 0; pos < order.size(); ++pos) {
        int entryIndex = order[pos];
        float rowBottom = cursorTop - entryRowHeight;
        this->createEntryCard(content, entryIndex, pos, rowX, rowBottom, kRowWidth, entryRowHeight,
            trashMenu, selectEntryMenu);
        cursorTop = rowBottom - kRowGap;
    }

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

void StatsPopup::selectTab(Tab tab) {
    m_tab = tab;
    m_openFolder = -1;
    m_currentParentFolderId.clear();
    this->exitSelectMode();
    this->rebuildAll();
}

void StatsPopup::saveSession() {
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

void StatsPopup::openNewFolder() {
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

    WeakRef<StatsPopup> self(this);
    auto popup = NewFolderPopup::create(
        [self, parentId, insideFolder](std::string const& name, bool saveNow) -> bool {
            auto popup = self.lock();
            if (!popup) return false;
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

            popup->m_tab = Tab::Journal;
            popup->exitSelectMode();
            if (insideFolder) {
                if (popup->m_openFolder >= 0 && popup->m_openFolder < static_cast<int>(j.folders().size())) {
                    popup->m_currentParentFolderId = j.folders()[popup->m_openFolder].id;
                } else {
                    popup->m_openFolder = -1;
                    popup->m_currentParentFolderId.clear();
                }
            } else {
                popup->m_openFolder = -1;
                popup->m_currentParentFolderId.clear();
            }
            popup->rebuildAll();
            return true;
        },
        parentName
    );
    if (popup) {
        popup->show();
    }
}

void StatsPopup::openFolder(int folderIndex) {
    auto& journal = Journal::get();
    this->exitSelectMode();
    if (folderIndex < 0 || folderIndex >= static_cast<int>(journal.folders().size())) {
        m_openFolder = -1;
        m_currentParentFolderId.clear();
    } else {
        m_openFolder = folderIndex;
        m_currentParentFolderId = journal.folders()[folderIndex].id;
    }
    this->rebuildJournal();
    this->updateBottomButtons();
}

void StatsPopup::goBack() {
    auto& journal = Journal::get();
    if (m_openFolder >= 0 && m_openFolder < static_cast<int>(journal.folders().size())) {
        std::string parentId = journal.folders()[m_openFolder].parentId;
        if (!parentId.empty()) {
            int parentIndex = journal.folderIndexById(parentId);
            if (parentIndex >= 0) {
                m_openFolder = parentIndex;
                m_currentParentFolderId = journal.folders()[parentIndex].id;
                this->exitSelectMode();
                this->rebuildJournal();
                this->updateBottomButtons();
                return;
            }
        }
    }
    m_openFolder = -1;
    m_currentParentFolderId.clear();
    this->exitSelectMode();
    this->rebuildJournal();
    this->updateBottomButtons();
}

void StatsPopup::openMoveFolder(int folderIndex) {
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
        if (folders[i].id == movingParentId) continue;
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

    WeakRef<StatsPopup> self(this);
    auto popup = MoveFolderPopup::create(movingName, std::move(options),
        [self, movingId](std::string const& newParentId) {
            auto popup = self.lock();
            if (!popup) return;
            auto& j = Journal::get();
            int idx = j.folderIndexById(movingId);
            if (idx < 0 || !j.moveFolder(idx, newParentId)) {
                Notification::create("Unable to move folder", NotificationIcon::Error, 2.0f)->show();
                return;
            }
            j.save();
            Notification::create("Moved folder!", NotificationIcon::Success, 2.5f)->show();
            if (popup->m_tab == Tab::Journal) {
                if (popup->m_openFolder >= 0) {
                    if (popup->m_openFolder >= static_cast<int>(j.folders().size())) {
                        popup->m_openFolder = -1;
                        popup->m_currentParentFolderId.clear();
                    } else {
                        popup->m_currentParentFolderId = j.folders()[popup->m_openFolder].id;
                    }
                } else {
                    popup->m_currentParentFolderId.clear();
                }
                popup->rebuildJournal();
                popup->updateBottomButtons();
            }
        });
    if (popup) {
        popup->show();
    }
}

void StatsPopup::clearSearch() {
    m_searchQuery.clear();
    if (m_searchInput) {
        m_searchInput->setString("", false);
    }
    if (m_tab == Tab::Journal && m_openFolder < 0) {
        this->rebuildJournal();
        if (m_selectMode) {
            this->updateBottomButtons();
        }
    }
}

void StatsPopup::toggleSelectMode() {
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
    this->rebuildJournal();
    this->updateBottomButtons();
}

void StatsPopup::toggleSelectAll() {
    if (!m_selectMode) return;
    auto& journal = Journal::get();
    if (m_openFolder < 0) {
        std::vector<int> visible = this->filteredFolderIndices();
        this->updateSelectionButtons();
        bool allSelected = !visible.empty()
            && std::all_of(visible.begin(), visible.end(),
                [this](int idx) { return this->isFolderSelected(idx); });
        m_selectedFolders.clear();
        if (!allSelected) {
            m_selectedFolders = visible;
        }
        this->rebuildJournal();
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
    this->rebuildJournal();
    this->updateBottomButtons();
}

void StatsPopup::toggleEntrySelected(int entryIndex, size_t position) {
    if (!m_selectMode) return;
    auto it = std::find(m_selectedEntries.begin(), m_selectedEntries.end(), entryIndex);
    bool nowSelected = false;
    if (it != m_selectedEntries.end()) {
        m_selectedEntries.erase(it);
    } else {
        m_selectedEntries.push_back(entryIndex);
        nowSelected = true;
    }

    if (position < m_entryChecks.size()) {
        if (auto* check = m_entryChecks[position].data()) {
            if (auto* frame = CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(
                    nowSelected ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png")) {
                check->setDisplayFrame(frame);
            }
        }
    }
    this->updateBottomButtons();
}

void StatsPopup::toggleFolderSelected(int folderIndex, size_t position) {
    if (!m_selectMode || m_openFolder >= 0) return;
    auto it = std::find(m_selectedFolders.begin(), m_selectedFolders.end(), folderIndex);
    bool nowSelected = false;
    if (it != m_selectedFolders.end()) {
        m_selectedFolders.erase(it);
    } else {
        m_selectedFolders.push_back(folderIndex);
        nowSelected = true;
    }

    if (position < m_folderChecks.size()) {
        if (auto* check = m_folderChecks[position].data()) {
            if (auto* frame = CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(
                    nowSelected ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png")) {
                check->setDisplayFrame(frame);
            }
        }
    }
    this->updateBottomButtons();
}

void StatsPopup::deleteSelected() {
    if (!m_selectMode) return;
    auto& journal = Journal::get();

    if (m_openFolder < 0) {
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

        WeakRef<StatsPopup> self(this);
        geode::createQuickPopup("Delete Selected Folders", content, "Cancel", "Delete",
            [self, ids](FLAlertLayer*, bool confirmed) {
                if (!confirmed) return;
                auto popup = self.lock();
                if (!popup) return;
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
                popup->m_openFolder = -1;
                popup->m_currentParentFolderId.clear();
                popup->exitSelectMode();
                if (popup->m_tab == Tab::Journal) {
                    popup->rebuildJournal();
                    popup->updateBottomButtons();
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

    WeakRef<StatsPopup> self(this);
    geode::createQuickPopup("Delete Selected Entries", content, "Cancel", "Delete",
        [self, folderIndex, indices](FLAlertLayer*, bool confirmed) {
            if (!confirmed) return;
            auto popup = self.lock();
            if (!popup) return;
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
            popup->exitSelectMode();
            if (popup->m_openFolder == folderIndex) {
                popup->rebuildJournal();
                popup->updateBottomButtons();
            }
            Notification::create(
                fmt::format("Deleted {} entries!", deleted),
                NotificationIcon::Success,
                2.5f
            )->show();
        });
}

void StatsPopup::confirmDeleteEntry(int entryIndex) {
    auto& journal = Journal::get();
    int folderIndex = m_openFolder;
    if (folderIndex < 0 || folderIndex >= static_cast<int>(journal.folders().size())) return;
    auto& entries = journal.folders()[folderIndex].entries;
    if (entryIndex < 0 || entryIndex >= static_cast<int>(entries.size())) return;

    auto const& entry = entries[entryIndex];
    std::string content = fmt::format(
        "Are you sure you want to delete this saved entry (<cy>{} {} - Best: {}%</c>)?",
        entry.date, entry.time, entry.bestPercent
    );

    WeakRef<StatsPopup> self(this);
    geode::createQuickPopup("Delete Entry", content, "Cancel", "Delete",
        [self, folderIndex, entryIndex](FLAlertLayer*, bool confirmed) {
            if (!confirmed) return;
            auto popup = self.lock();
            if (!popup) return;
            auto& j = Journal::get();
            if (folderIndex < 0 || folderIndex >= static_cast<int>(j.folders().size())) return;
            auto& list = j.folders()[folderIndex].entries;
            if (entryIndex < 0 || entryIndex >= static_cast<int>(list.size())) return;

            j.deleteEntry(folderIndex, entryIndex);
            j.save();
            if (popup->m_openFolder == folderIndex) {
                popup->exitSelectMode();
                popup->rebuildJournal();
                popup->updateBottomButtons();
            }
        });
}

void StatsPopup::confirmDeleteFolder(int folderIndex) {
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

    WeakRef<StatsPopup> self(this);
    geode::createQuickPopup("Delete Folder", content, "Cancel", "Delete",
        [self, folderId](FLAlertLayer*, bool confirmed) {
            if (!confirmed) return;
            auto popup = self.lock();
            if (!popup) return;
            auto& j = Journal::get();
            std::string browsingId;
            if (popup->m_openFolder >= 0 && popup->m_openFolder < static_cast<int>(j.folders().size())) {
                browsingId = j.folders()[popup->m_openFolder].id;
            }
            int idx = j.folderIndexById(folderId);
            if (idx >= 0) {
                j.deleteFolder(idx);
            }
            j.save();

            popup->exitSelectMode();
            if (!browsingId.empty()) {
                int newIdx = j.folderIndexById(browsingId);
                popup->m_openFolder = newIdx;
                if (newIdx >= 0) {
                    popup->m_currentParentFolderId = j.folders()[newIdx].id;
                } else {
                    popup->m_currentParentFolderId.clear();
                }
            } else {
                popup->m_openFolder = -1;
                popup->m_currentParentFolderId.clear();
            }
            if (popup->m_tab == Tab::Journal) {
                popup->rebuildJournal();
                popup->updateBottomButtons();
            }
        });
}

void StatsPopup::copyJournal() {
    std::string text = Journal::get().buildDiaryText(dpj::session());
    geode::utils::clipboard::write(text);
    Notification::create("Journal copied to clipboard!", NotificationIcon::Success, 2.0f)->show();
}

}

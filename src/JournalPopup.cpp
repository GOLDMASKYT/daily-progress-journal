#include "JournalPopup.hpp"
#include "Journal.hpp"

#include <algorithm>
#include <cctype>

#include <Geode/Geode.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/ui/Layout.hpp>
#include <fmt/format.h>

using namespace geode::prelude;

namespace dpj {
namespace {

constexpr float kContentWidth = 392.f;
constexpr float kBodyHeight = 164.f;
constexpr float kRowWidth = 372.f;
constexpr float kListHeight = 128.f;

std::string lower(std::string value) {
    for (char& ch : value) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return value;
}

ButtonSprite* textButton(std::string const& text, float scale = 0.5f) {
    return ButtonSprite::create(text.c_str(), "bigFont.fnt", "GJ_button_04.png", scale);
}

}

JournalPopup* JournalPopup::create() {
    auto* popup = new JournalPopup();
    if (popup->init()) {
        popup->autorelease();
        return popup;
    }
    delete popup;
    return nullptr;
}

bool JournalPopup::init() {
    if (!Popup::init(420.f, 260.f)) return false;
    this->setTitle("Daily Progress Journal");
    this->setID("journal-popup"_spr);

    auto* content = CCNode::create();
    content->setID("content"_spr);
    content->setContentSize({kContentWidth, 196.f});
    content->setLayout(
        ColumnLayout::create()
            ->setGap(6.f)
            ->setAxisReverse(true)
            ->setAxisAlignment(AxisAlignment::Center)
            ->setCrossAxisAlignment(AxisAlignment::Center)
    );
    m_mainLayer->addChildAtPosition(content, Anchor::Center, {0.f, -10.f});

    auto* tabs = CCNode::create();
    tabs->setID("tabs"_spr);
    tabs->setContentSize({kContentWidth, 26.f});
    tabs->setLayout(
        RowLayout::create()
            ->setGap(10.f)
            ->setAxisAlignment(AxisAlignment::Center)
            ->setCrossAxisAlignment(AxisAlignment::Center)
    );
    m_sessionTab = Button::createWithNode(textButton("Current Session"), [this](Button*) {
        this->showSession();
    });
    m_sessionTab->setID("session-tab-button"_spr);
    m_foldersTab = Button::createWithNode(textButton("Folders"), [this](Button*) {
        this->showFolders();
    });
    m_foldersTab->setID("folders-tab-button"_spr);
    tabs->addChild(m_sessionTab);
    tabs->addChild(m_foldersTab);
    tabs->updateLayout();
    content->addChild(tabs);

    auto* body = CCNode::create();
    body->setID("body"_spr);
    body->setContentSize({kContentWidth, kBodyHeight});
    content->addChild(body);

    m_sessionView = this->createSessionView();
    m_foldersView = this->createFoldersView();
    m_folderView = this->createFolderView();
    body->addChildAtPosition(m_sessionView, Anchor::Center);
    body->addChildAtPosition(m_foldersView, Anchor::Center);
    body->addChildAtPosition(m_folderView, Anchor::Center);
    content->updateLayout();

    this->showSession();
    return true;
}

cocos2d::CCNode* JournalPopup::createSessionView() {
    auto* view = CCNode::create();
    view->setID("session-view"_spr);
    view->setContentSize({kContentWidth, kBodyHeight});
    view->setLayout(
        ColumnLayout::create()
            ->setGap(3.f)
            ->setAxisReverse(true)
            ->setAxisAlignment(AxisAlignment::Center)
            ->setCrossAxisAlignment(AxisAlignment::Start)
            ->setPadding(Padding(8.f, 0.f, 8.f, 0.f))
    );

    m_sessionTitle = Label::create("No active session", "bigFont.fnt");
    m_sessionTitle->setID("session-title"_spr);
    m_sessionTitle->setColor({255, 224, 130});
    m_sessionTitle->setLimitLabelWidth(kContentWidth - 16.f, 0.48f, 0.25f);

    m_sessionStats = Label::create("", "chatFont.fnt");
    m_sessionStats->setID("session-stats"_spr);
    m_sessionStats->setColor({225, 225, 238});
    m_sessionStats->setLimitLabelWidth(kContentWidth - 16.f, 0.7f, 0.35f);

    auto* deathLabel = Label::create("Death Map", "bigFont.fnt");
    deathLabel->setID("death-map-label"_spr);
    deathLabel->setColor({170, 170, 190});
    deathLabel->setScale(0.32f);

    m_deathBar = CCNode::create();
    m_deathBar->setID("death-map-bar"_spr);
    m_deathBar->setContentSize({kContentWidth - 16.f, 22.f});
    m_deathBar->setLayout(
        RowLayout::create()
            ->setGap(0.5f)
            ->setAxisAlignment(AxisAlignment::Center)
            ->setCrossAxisAlignment(AxisAlignment::Start)
            ->setAutoScale(false)
    );

    auto* runsLabel = Label::create("Top Runs", "bigFont.fnt");
    runsLabel->setID("top-runs-label"_spr);
    runsLabel->setColor({170, 170, 190});
    runsLabel->setScale(0.32f);

    m_topRuns = Label::create("No runs yet", "chatFont.fnt");
    m_topRuns->setID("top-runs"_spr);
    m_topRuns->setColor({245, 245, 250});
    m_topRuns->setAlignment(Label::Alignment::Left);
    m_topRuns->setLimitLabelWidth(kContentWidth - 16.f, 0.65f, 0.3f);

    view->addChild(m_sessionTitle);
    view->addChild(m_sessionStats);
    view->addChild(deathLabel);
    view->addChild(m_deathBar);
    view->addChild(runsLabel);
    view->addChild(m_topRuns);
    view->updateLayout();
    return view;
}

cocos2d::CCNode* JournalPopup::createFoldersView() {
    auto* view = CCNode::create();
    view->setID("folders-view"_spr);
    view->setContentSize({kContentWidth, kBodyHeight});
    view->setLayout(
        ColumnLayout::create()
            ->setGap(4.f)
            ->setAxisReverse(true)
            ->setAxisAlignment(AxisAlignment::Center)
            ->setCrossAxisAlignment(AxisAlignment::Center)
    );

    m_searchInput = TextInput::create(kContentWidth - 32.f, "Search folders...");
    m_searchInput->setID("folder-search"_spr);
    m_searchInput->setCommonFilter(CommonFilter::Text);
    m_searchInput->setMaxCharCount(32);
    m_searchInput->setAlignment(Label::Alignment::Left);
    m_searchInput->setCallback([this](std::string const&) {
        this->rebuildFolderList();
    });

    m_folderList = ScrollLayer::create({kRowWidth, kListHeight});
    m_folderList->setID("folder-list"_spr);
    m_folderList->m_contentLayer->setLayout(
        ColumnLayout::create()
            ->setGap(2.f)
            ->setAxisReverse(true)
            ->setAxisAlignment(AxisAlignment::End)
            ->setCrossAxisAlignment(AxisAlignment::Center)
            ->setAutoGrowAxis(0.f)
    );

    view->addChild(m_searchInput);
    view->addChild(m_folderList);
    view->updateLayout();
    return view;
}

cocos2d::CCNode* JournalPopup::createFolderView() {
    auto* view = CCNode::create();
    view->setID("folder-view"_spr);
    view->setContentSize({kContentWidth, kBodyHeight});
    view->setLayout(
        ColumnLayout::create()
            ->setGap(4.f)
            ->setAxisReverse(true)
            ->setAxisAlignment(AxisAlignment::Center)
            ->setCrossAxisAlignment(AxisAlignment::Center)
    );

    m_folderHeader = CCNode::create();
    m_folderHeader->setID("folder-header"_spr);
    m_folderHeader->setContentSize({kRowWidth, 24.f});
    m_folderHeader->setLayout(
        RowLayout::create()
            ->setGap(8.f)
            ->setAxisAlignment(AxisAlignment::Center)
            ->setCrossAxisAlignment(AxisAlignment::Center)
            ->setAutoScale(false)
    );
    auto* backButton = Button::createWithNode(textButton("< Back", 0.42f), [this](Button*) {
        this->showFolders();
    });
    backButton->setID("back-button"_spr);
    m_folderTitle = Label::create("", "bigFont.fnt");
    m_folderTitle->setID("folder-title"_spr);
    m_folderTitle->setColor({255, 224, 130});
    m_folderTitle->setLimitLabelWidth(280.f, 0.42f, 0.2f);
    m_folderHeader->addChild(backButton);
    m_folderHeader->addChild(m_folderTitle);
    m_folderHeader->updateLayout();

    m_entryList = ScrollLayer::create({kRowWidth, kListHeight});
    m_entryList->setID("entry-list"_spr);
    m_entryList->m_contentLayer->setLayout(
        ColumnLayout::create()
            ->setGap(2.f)
            ->setAxisReverse(true)
            ->setAxisAlignment(AxisAlignment::End)
            ->setCrossAxisAlignment(AxisAlignment::Center)
            ->setAutoGrowAxis(0.f)
    );

    view->addChild(m_folderHeader);
    view->addChild(m_entryList);
    view->updateLayout();
    return view;
}

void JournalPopup::updateTabs(int active) {
    static_cast<ButtonSprite*>(m_sessionTab->getDisplayNode())->updateBGImage(
        active == 0 ? "GJ_button_01.png" : "GJ_button_04.png"
    );
    static_cast<ButtonSprite*>(m_foldersTab->getDisplayNode())->updateBGImage(
        active == 1 ? "GJ_button_01.png" : "GJ_button_04.png"
    );
}

void JournalPopup::showSession() {
    if (m_searchInput->isFocused()) m_searchInput->unfocus();
    m_sessionView->setVisible(true);
    m_foldersView->setVisible(false);
    m_folderView->setVisible(false);
    this->updateTabs(0);
    this->refreshSession();
}

void JournalPopup::showFolders() {
    m_sessionView->setVisible(false);
    m_foldersView->setVisible(true);
    m_folderView->setVisible(false);
    this->updateTabs(1);
    this->rebuildFolderList();
}

void JournalPopup::openFolder(std::string const& name, int levelID) {
    if (m_searchInput->isFocused()) m_searchInput->unfocus();
    m_openFolderName = name;
    m_openFolderLevelID = levelID;
    m_sessionView->setVisible(false);
    m_foldersView->setVisible(false);
    m_folderView->setVisible(true);
    this->updateTabs(1);
    this->rebuildEntryList();
}

void JournalPopup::refreshSession() {
    auto const& current = session();
    if (!current.active) {
        m_sessionTitle->setText("No active session");
        m_sessionStats->setText("Start a level to track progress.");
        m_topRuns->setText("No runs yet");
    } else {
        std::string name = current.levelName.empty() ? "Unnamed Level" : current.levelName;
        m_sessionTitle->setText(fmt::format("Session: {}", name));
        m_sessionStats->setText(fmt::format(
            "Best: {}%   |   Valid Attempts: {}/{}   |   Completed: {}",
            current.bestPercent,
            current.validAttempts,
            current.totalAttempts,
            current.completed ? "Yes" : "No"
        ));
        auto top = topRuns(sessionRuns(current), 5);
        if (top.empty()) {
            m_topRuns->setText("No runs yet");
        } else {
            std::string text;
            for (size_t i = 0; i < top.size(); ++i) {
                if (i > 0) text += "\n";
                text += fmt::format("#{}  {}% -> {}%", i + 1, top[i].from, top[i].to);
            }
            m_topRuns->setText(text);
        }
    }
    m_sessionTitle->setLimitLabelWidth(kContentWidth - 16.f, 0.48f, 0.25f);
    m_sessionStats->setLimitLabelWidth(kContentWidth - 16.f, 0.7f, 0.35f);
    m_topRuns->setLimitLabelWidth(kContentWidth - 16.f, 0.65f, 0.3f);
    this->rebuildDeathBar();
    m_sessionView->updateLayout();
}

void JournalPopup::rebuildDeathBar() {
    m_deathBar->removeAllChildren();
    auto const& deaths = session().deathMap;
    int maxDeaths = 0;
    for (int count : deaths) {
        maxDeaths = std::max(maxDeaths, count);
    }
    constexpr float gap = 0.5f;
    float width = (m_deathBar->getContentWidth() - gap * (kDeathBuckets - 1)) / kDeathBuckets;
    for (int i = 0; i < kDeathBuckets; ++i) {
        int count = deaths[i];
        float height = 2.f;
        ccColor3B color{55, 55, 68};
        if (count > 0 && maxDeaths > 0) {
            float ratio = static_cast<float>(count) / static_cast<float>(maxDeaths);
            height = 4.f + 18.f * ratio;
            color = {
                static_cast<GLubyte>(236.f + (232.f - 236.f) * ratio),
                static_cast<GLubyte>(204.f + (72.f - 204.f) * ratio),
                static_cast<GLubyte>(110.f + (60.f - 110.f) * ratio)
            };
        }
        auto* bar = CCLayerColor::create(ccc4(color.r, color.g, color.b, 255), width, height);
        bar->setID(fmt::format("{}-{}", "death-bar"_spr, i));
        m_deathBar->addChild(bar);
    }
    m_deathBar->updateLayout();
}

void JournalPopup::rebuildFolderList() {
    auto* content = m_folderList->m_contentLayer;
    content->removeAllChildren();

    auto const& folders = Journal::get().folders();
    std::string query = lower(m_searchInput->getString());
    WeakRef<JournalPopup> self(this);
    size_t shown = 0;

    for (auto const& folder : folders) {
        if (!query.empty() && lower(folder.name).find(query) == std::string::npos) continue;

        auto* row = CCNode::create();
        row->setID("folder-row"_spr);
        row->setContentSize({kRowWidth, 26.f});
        row->setLayout(
            RowLayout::create()
                ->setGap(4.f)
                ->setAxisAlignment(AxisAlignment::Center)
                ->setCrossAxisAlignment(AxisAlignment::Center)
                ->setAutoScale(false)
        );

        auto* labelNode = CCNode::create();
        labelNode->setID("folder-label"_spr);
        labelNode->setContentSize({kRowWidth - 34.f, 24.f});
        labelNode->setLayout(
            RowLayout::create()
                ->setGap(8.f)
                ->setAxisAlignment(AxisAlignment::Center)
                ->setCrossAxisAlignment(AxisAlignment::Center)
                ->setAutoScale(false)
        );

        auto* nameLabel = Label::create(folder.name, "bigFont.fnt");
        nameLabel->setID("folder-name"_spr);
        nameLabel->setColor({255, 224, 130});
        nameLabel->setLimitLabelWidth(180.f, 0.42f, 0.2f);

        auto* infoLabel = Label::create(
            fmt::format("Best: {}%   |   Saves: {}", Journal::get().folderBest(folder), folder.entries.size()),
            "chatFont.fnt"
        );
        infoLabel->setID("folder-info"_spr);
        infoLabel->setColor({205, 205, 220});
        infoLabel->setLimitLabelWidth(150.f, 0.6f, 0.3f);

        labelNode->addChild(nameLabel);
        labelNode->addChild(infoLabel);
        labelNode->updateLayout();

        auto* openButton = Button::createWithNode(labelNode, [self, name = folder.name, level = folder.levelID](Button*) {
            if (auto popup = self.lock()) {
                popup->openFolder(name, level);
            }
        });
        openButton->setID("open-folder-button"_spr);

        std::string folderName = folder.name;
        int folderLevel = folder.levelID;
        size_t saves = folder.entries.size();
        auto* deleteButton = Button::createWithNode(textButton("X", 0.42f), [self, folderName, folderLevel, saves](Button*) {
            createQuickPopup(
                "Delete Folder",
                fmt::format("Delete folder <cy>{}</c> with its {} saves?", folderName, saves),
                "No",
                "Yes",
                [self, folderName, folderLevel](FLAlertLayer*, bool yes) {
                    if (!yes) return;
                    auto popup = self.lock();
                    if (!popup) return;
                    auto& journal = Journal::get();
                    journal.eraseFolder(folderName, folderLevel);
                    journal.save();
                    popup->rebuildFolderList();
                }
            );
        });
        deleteButton->setID("delete-folder-button"_spr);

        row->addChild(openButton);
        row->addChild(deleteButton);
        row->updateLayout();
        content->addChild(row);
        ++shown;
    }

    if (shown == 0) {
        auto* empty = Label::create(
            folders.empty() ? "No saved folders yet" : "No matching folders",
            "chatFont.fnt"
        );
        empty->setID("empty-folders-label"_spr);
        empty->setColor({180, 180, 196});
        empty->setScale(0.75f);
        content->addChild(empty);
    }

    content->updateLayout();
    m_folderList->scrollToTop();
}

void JournalPopup::rebuildEntryList() {
    auto const* folder = Journal::get().findFolder(m_openFolderName, m_openFolderLevelID);
    if (!folder) {
        this->showFolders();
        return;
    }

    m_folderTitle->setText(folder->name);
    m_folderTitle->setLimitLabelWidth(280.f, 0.42f, 0.2f);
    m_folderHeader->updateLayout();

    auto* content = m_entryList->m_contentLayer;
    content->removeAllChildren();
    WeakRef<JournalPopup> self(this);

    for (auto const& entry : folder->entries) {
        auto* row = CCNode::create();
        row->setID("entry-row"_spr);
        row->setContentSize({kRowWidth, 32.f});
        row->setLayout(
            RowLayout::create()
                ->setGap(4.f)
                ->setAxisAlignment(AxisAlignment::Center)
                ->setCrossAxisAlignment(AxisAlignment::Center)
                ->setAutoScale(false)
        );

        auto* info = CCNode::create();
        info->setID("entry-info"_spr);
        info->setContentSize({kRowWidth - 34.f, 30.f});
        info->setLayout(
            ColumnLayout::create()
                ->setGap(0.f)
                ->setAxisReverse(true)
                ->setAxisAlignment(AxisAlignment::End)
                ->setCrossAxisAlignment(AxisAlignment::Start)
                ->setAutoScale(false)
        );

        auto* header = Label::create(
            fmt::format(
                "{}{}   |   Best: {}%   |   Valid: {}/{}",
                entry.date,
                entry.completed ? "   [COMPLETED]" : "",
                entry.bestPercent,
                entry.validAttempts,
                entry.totalAttempts
            ),
            "chatFont.fnt"
        );
        header->setID("entry-header"_spr);
        header->setColor(entry.completed ? ccColor3B{255, 224, 130} : ccColor3B{235, 235, 245});
        header->setLimitLabelWidth(kRowWidth - 40.f, 0.6f, 0.3f);

        auto* runs = Label::create("Runs: " + formatRuns(entry.runs, 3), "chatFont.fnt");
        runs->setID("entry-runs"_spr);
        runs->setColor({170, 170, 190});
        runs->setLimitLabelWidth(kRowWidth - 40.f, 0.5f, 0.28f);

        info->addChild(header);
        info->addChild(runs);
        info->updateLayout();

        std::string folderName = folder->name;
        int folderLevel = folder->levelID;
        long long stamp = entry.timestamp;
        std::string date = entry.date;
        auto* deleteButton = Button::createWithNode(textButton("X", 0.42f), [self, folderName, folderLevel, stamp, date](Button*) {
            createQuickPopup(
                "Delete Save",
                fmt::format("Delete the save from <cy>{}</c>?", date),
                "No",
                "Yes",
                [self, folderName, folderLevel, stamp](FLAlertLayer*, bool yes) {
                    if (!yes) return;
                    auto popup = self.lock();
                    if (!popup) return;
                    auto& journal = Journal::get();
                    journal.eraseEntry(folderName, folderLevel, stamp);
                    journal.save();
                    popup->rebuildEntryList();
                }
            );
        });
        deleteButton->setID("delete-entry-button"_spr);

        row->addChild(info);
        row->addChild(deleteButton);
        row->updateLayout();
        content->addChild(row);
    }

    if (folder->entries.empty()) {
        auto* empty = Label::create("No saves yet", "chatFont.fnt");
        empty->setID("empty-entries-label"_spr);
        empty->setColor({180, 180, 196});
        empty->setScale(0.75f);
        content->addChild(empty);
    }

    content->updateLayout();
    m_entryList->scrollToTop();
}

void openJournal() {
    if (auto* popup = JournalPopup::create()) {
        popup->show();
    }
}

}

#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/TextInput.hpp>

#include <array>
#include <string>
#include <vector>

namespace dpj {

struct Session;

class StatsPopup : public geode::Popup {
public:
    static StatsPopup* create();

private:
    enum class Tab {
        Session,
        Journal
    };

    bool init();

    void rebuildAll();
    void rebuildJournal();
    void buildSessionView();
    void buildFolderListView();
    void buildFolderDetailView();

    void buildSessionSummary(cocos2d::CCNode* root, Session const& s, std::array<int, 20> const& buckets, int maxCount);
    void buildDeathMap(cocos2d::CCNode* root, std::array<int, 20> const& buckets, int maxCount);
    void buildSessionStats(cocos2d::CCNode* root, Session const& s, std::array<int, 20> const& buckets);
    void buildTopRuns(cocos2d::CCNode* root, Session const& s);
    void buildAdvancedAnalytics(cocos2d::CCNode* root, Session const& s, float topY);

    void createFolderCard(
        cocos2d::CCNode* parent,
        int folderIndex,
        float x,
        float bottom,
        float width,
        float height,
        cocos2d::CCMenu* openMenu,
        cocos2d::CCMenu* deleteMenu,
        cocos2d::CCMenu* moveMenu,
        cocos2d::CCMenu* selectMenu,
        bool allowSelect
    );
    void createEntryCard(
        cocos2d::CCNode* parent,
        int entryIndex,
        size_t position,
        float x,
        float bottom,
        float width,
        float height,
        cocos2d::CCMenu* trashMenu,
        cocos2d::CCMenu* selectMenu
    );
    cocos2d::CCMenu* createRowMenu(std::string const& id, float width, float height);

    void selectTab(Tab tab);
    void saveSession();
    void openNewFolder();
    void openFolder(int folderIndex);
    void goBack();
    void openMoveFolder(int folderIndex);
    void clearSearch();
    void toggleSelectMode();
    void toggleSelectAll();
    void toggleEntrySelected(int entryIndex, size_t position);
    void toggleFolderSelected(int folderIndex, size_t position);
    void deleteSelected();
    void confirmDeleteEntry(int entryIndex);
    void confirmDeleteFolder(int folderIndex);
    void copyJournal();

    void updateTabButtons();
    void updateBottomButtons();
    void updateSelectionButtons();
    void layoutBottomBar();
    void exitSelectMode();
    bool isEntrySelected(int entryIndex) const;
    bool isFolderSelected(int folderIndex) const;
    std::vector<int> filteredFolderIndices() const;

    Tab m_tab = Tab::Session;
    cocos2d::CCNode* m_sessionTab = nullptr;
    cocos2d::CCNode* m_journalTab = nullptr;
    cocos2d::CCNode* m_journalBody = nullptr;

    CCMenuItemSpriteExtra* m_tabSessionBtn = nullptr;
    CCMenuItemSpriteExtra* m_tabJournalBtn = nullptr;
    ButtonSprite* m_tabSessionSpr = nullptr;
    ButtonSprite* m_tabJournalSpr = nullptr;

    CCMenuItemSpriteExtra* m_saveBtn = nullptr;
    CCMenuItemSpriteExtra* m_newFolderBtn = nullptr;
    CCMenuItemSpriteExtra* m_backBtn = nullptr;
    CCMenuItemSpriteExtra* m_copyBtn = nullptr;
    CCMenuItemSpriteExtra* m_selectBtn = nullptr;
    CCMenuItemSpriteExtra* m_selectAllBtn = nullptr;
    CCMenuItemSpriteExtra* m_deleteSelectedBtn = nullptr;
    ButtonSprite* m_selectSpr = nullptr;
    ButtonSprite* m_selectAllSpr = nullptr;
    ButtonSprite* m_deleteSelectedSpr = nullptr;

    geode::TextInput* m_searchInput = nullptr;
    cocos2d::CCMenu* m_searchMenu = nullptr;
    std::string m_searchQuery;

    geode::ScrollLayer* m_scroll = nullptr;
    geode::ScrollLayer* m_sessionScroll = nullptr;
    int m_openFolder = -1;
    std::string m_currentParentFolderId;

    bool m_selectMode = false;
    std::vector<int> m_selectedEntries;
    std::vector<int> m_selectedFolders;
    std::vector<geode::Ref<cocos2d::CCSprite>> m_folderChecks;
    std::vector<geode::Ref<cocos2d::CCSprite>> m_entryChecks;
    std::string m_selectAllText = "Select All";
    std::string m_deleteSelectedText = "Delete Selected (0)";
};

}

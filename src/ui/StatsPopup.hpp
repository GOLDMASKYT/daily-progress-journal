#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/TextInput.hpp>

#include <string>
#include <vector>

namespace dpj {

class StatsPopup : public geode::Popup {
protected:
    enum class Tab {
        Session,
        Journal
    };

    Tab m_tab = Tab::Session;
    cocos2d::CCNode* m_sessionTab = nullptr;
    cocos2d::CCNode* m_journalTab = nullptr;
    cocos2d::CCNode* m_journalBody = nullptr;

    cocos2d::CCNode* m_tabSessionBtn = nullptr;
    cocos2d::CCNode* m_tabJournalBtn = nullptr;
    cocos2d::CCNode* m_tabSessionSpr = nullptr;
    cocos2d::CCNode* m_tabJournalSpr = nullptr;

    cocos2d::CCNode* m_saveBtn = nullptr;
    cocos2d::CCNode* m_newFolderBtn = nullptr;
    cocos2d::CCNode* m_backBtn = nullptr;
    cocos2d::CCNode* m_copyBtn = nullptr;
    cocos2d::CCNode* m_selectBtn = nullptr;
    cocos2d::CCNode* m_selectBtnSpr = nullptr;
    cocos2d::CCNode* m_selectAllBtn = nullptr;
    cocos2d::CCNode* m_selectAllBtnSpr = nullptr;
    cocos2d::CCNode* m_deleteSelectedBtn = nullptr;
    cocos2d::CCNode* m_deleteSelectedBtnSpr = nullptr;

    geode::TextInput* m_searchInput = nullptr;
    cocos2d::CCNode* m_searchMenu = nullptr;
    std::string m_searchQuery;

    geode::ScrollLayer* m_scroll = nullptr;
    geode::ScrollLayer* m_sessionScroll = nullptr;
    int m_openFolder = -1;
    std::string m_currentParentFolderId;

    bool m_selectMode = false;
    std::vector<int> m_selectedEntries;
    std::vector<int> m_selectedFolders;
    std::string m_selectAllText = "Select All";
    std::string m_deleteSelectedText = "Delete Selected (0)";

    bool init();
    void rebuildAll();
    void rebuildSessionTab();
    void rebuildJournalTab();
    void buildFolderRow(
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
    );
    void updateTabButtons();
    void updateBottomButtons();
    void updateSelectionButtons();
    void layoutBottomBar();
    void exitSelectMode();
    bool isEntrySelected(int entryIndex) const;
    bool isFolderSelected(int folderIndex) const;
    std::vector<int> filteredFolderIndices() const;
    void clearNode(cocos2d::CCNode* node);

    void onTabSession(CCObject* sender);
    void onTabJournal(CCObject* sender);
    void onSaveSession(CCObject* sender);
    void onNewFolder(CCObject* sender);
    void onOpenFolder(CCObject* sender);
    void onBackToFolders(CCObject* sender);
    void onMoveFolder(CCObject* sender);
    void onDeleteEntry(CCObject* sender);
    void onDeleteFolder(CCObject* sender);
    void onCopyDiary(CCObject* sender);
    void onClearSearch(CCObject* sender);
    void onSelectMode(CCObject* sender);
    void onToggleSelectAll(CCObject* sender);
    void onToggleEntrySelect(CCObject* sender);
    void onToggleFolderSelect(CCObject* sender);
    void onDeleteSelected(CCObject* sender);

public:
    static StatsPopup* create();
};

} // namespace dpj

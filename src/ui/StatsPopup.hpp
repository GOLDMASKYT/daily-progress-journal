#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/ScrollLayer.hpp>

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

    cocos2d::CCNode* m_tabSessionBtn = nullptr;
    cocos2d::CCNode* m_tabJournalBtn = nullptr;
    cocos2d::CCNode* m_tabSessionSpr = nullptr;
    cocos2d::CCNode* m_tabJournalSpr = nullptr;

    cocos2d::CCNode* m_saveBtn = nullptr;
    cocos2d::CCNode* m_newFolderBtn = nullptr;
    cocos2d::CCNode* m_backBtn = nullptr;
    cocos2d::CCNode* m_copyBtn = nullptr;

    geode::ScrollLayer* m_scroll = nullptr;
    int m_openFolder = -1;

    bool init();
    void rebuildAll();
    void rebuildSessionTab();
    void rebuildJournalTab();
    void updateTabButtons();
    void updateBottomButtons();
    void clearNode(cocos2d::CCNode* node);

    void onTabSession(CCObject* sender);
    void onTabJournal(CCObject* sender);
    void onSaveSession(CCObject* sender);
    void onNewFolder(CCObject* sender);
    void onOpenFolder(CCObject* sender);
    void onBackToFolders(CCObject* sender);
    void onDeleteEntry(CCObject* sender);
    void onDeleteFolder(CCObject* sender);
    void onCopyDiary(CCObject* sender);

public:
    static StatsPopup* create();
};

} // namespace dpj

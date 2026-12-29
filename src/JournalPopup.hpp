#pragma once

#include <string>

#include <Geode/ui/Label.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/TextInput.hpp>

namespace dpj {

class JournalPopup : public geode::Popup {
public:
    static JournalPopup* create();

private:
    bool init();

    void showSession();
    void showFolders();
    void openFolder(std::string const& name, int levelID);
    void refreshSession();
    void rebuildDeathBar();
    void rebuildFolderList();
    void rebuildEntryList();
    void updateTabs(int active);

    cocos2d::CCNode* createSessionView();
    cocos2d::CCNode* createFoldersView();
    cocos2d::CCNode* createFolderView();

    cocos2d::CCNode* m_sessionView = nullptr;
    cocos2d::CCNode* m_foldersView = nullptr;
    cocos2d::CCNode* m_folderView = nullptr;
    cocos2d::CCNode* m_deathBar = nullptr;
    cocos2d::CCNode* m_folderHeader = nullptr;
    geode::Label* m_sessionTitle = nullptr;
    geode::Label* m_sessionStats = nullptr;
    geode::Label* m_topRuns = nullptr;
    geode::Label* m_folderTitle = nullptr;
    geode::TextInput* m_searchInput = nullptr;
    geode::ScrollLayer* m_folderList = nullptr;
    geode::ScrollLayer* m_entryList = nullptr;
    geode::Button* m_sessionTab = nullptr;
    geode::Button* m_foldersTab = nullptr;
    std::string m_openFolderName;
    int m_openFolderLevelID = 0;
};

void openJournal();

}

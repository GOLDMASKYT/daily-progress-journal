#pragma once

#include <array>
#include <string>
#include <vector>

#include "Session.hpp"

namespace dpj {

struct JournalEntry {
    std::string id;
    std::string date; // YYYY-MM-DD
    std::string time; // HH:MM
    long long timestamp = 0;
    int bestPercent = 0;
    bool completed = false;
    int totalAttempts = 0;
    int validAttempts = 0;
    std::vector<RunRecord> runs;
    std::array<int, 100> deathMap{};
    std::array<int, kGameModeCount> deathsByMode{};
};

struct Folder {
    std::string id;
    std::string parentId; // empty = top-level folder, otherwise id of the parent folder
    std::string name;
    int levelID = 0;
    long long createdAt = 0;
    std::vector<JournalEntry> entries;
};

int maxRunsPerEntry();

class Journal {
public:
    static Journal& get();

    bool loaded() const { return m_loaded; }
    void load();
    void save();

    std::vector<Folder>& folders() { return m_folders; }
    std::vector<Folder> const& folders() const { return m_folders; }

    Folder* findFolderForLevel(int levelID, std::string const& levelName);
    Folder* findFolderByName(std::string const& name);
    Folder* findFolderById(std::string const& id);
    Folder const* findFolderById(std::string const& id) const;
    int folderIndexById(std::string const& id) const;
    std::vector<int> childFolderIndices(std::string const& parentId) const;
    std::vector<int> descendantFolderIndices(int folderIndex) const;
    int folderTotalEntries(Folder const& folder) const;
    bool moveFolder(int folderIndex, std::string const& newParentId);
    Folder* createFolder(std::string const& name, int levelID = 0, std::string const& parentId = "");
    Folder* getOrCreateLevelFolder(std::string const& levelName, int levelID);
    bool saveSession(Session const& session, Folder& folder);
    void deleteEntry(int folderIndex, int entryIndex);
    void deleteFolder(int folderIndex);
    int folderBest(Folder const& folder) const;
    std::string buildDiaryText(Session const& session) const;

private:
    Journal() = default;

    std::vector<Folder> m_folders;
    bool m_loaded = false;
};

std::string trimText(std::string const& input);

} // namespace dpj

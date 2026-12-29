#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace dpj {

constexpr int kDeathBuckets = 100;

struct Run {
    int from = 0;
    int to = 0;
};

struct Entry {
    long long timestamp = 0;
    std::string date;
    int bestPercent = 0;
    bool completed = false;
    int totalAttempts = 0;
    int validAttempts = 0;
    std::array<int, kDeathBuckets> deathMap{};
    std::vector<Run> runs;
};

struct Folder {
    std::string name;
    int levelID = 0;
    std::vector<Entry> entries;
};

struct Session {
    bool active = false;
    std::string levelName;
    int levelID = 0;
    int bestPercent = 0;
    bool completed = false;
    int totalAttempts = 0;
    int validAttempts = 0;
    std::array<int, kDeathBuckets> deathMap{};
    std::vector<Run> runs;

    int attemptStart = 0;
    int attemptBest = 0;
    bool attemptStarted = false;
    bool attemptRecorded = false;

    int handledBest = 0;
    int handledValid = 0;
    bool handledCompleted = false;

    bool hasUnsaved() const;
    void markHandled();
};

Session& session();
int minValidPercent();

void beginSession(std::string const& levelName, int levelID);
void endSession();
void onLivePercent(int percent);
void onDeath(int percent);
void onComplete();
void onReset();

class Journal {
public:
    static Journal& get();

    void load();
    void save();

    std::vector<Folder> const& folders() const { return m_folders; }
    Folder const* findFolder(std::string const& name, int levelID) const;
    void recordSession(Session const& session);
    void eraseFolder(std::string const& name, int levelID);
    void eraseEntry(std::string const& folderName, int folderLevelID, long long timestamp);
    int folderBest(Folder const& folder) const;

private:
    Journal() = default;

    int findFolderIndex(std::string const& name, int levelID) const;
    Folder* findOrCreateFolder(std::string const& name, int levelID);

    std::vector<Folder> m_folders;
};

void saveActiveSession();
std::vector<Run> sessionRuns(Session const& session);
std::vector<Run> topRuns(std::vector<Run> const& runs, size_t maxCount);
std::string formatRuns(std::vector<Run> const& runs, size_t maxCount);

}

#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

class PlayLayer;
class PlayerObject;

namespace dpj {

constexpr int kGameModeCount = 8;

struct RunRecord {
    int fromPercent = 0;
    int toPercent = 0;
    bool practice = false;
};

struct Session {
    bool active = false;
    std::string levelName;
    int levelID = 0;
    float computedLevelLength = 0.f;

    int bestPercent = 0;
    bool completed = false;
    int totalAttempts = 0;
    int validAttempts = 0;
    std::array<int, 100> deathMap{};
    std::array<int, kGameModeCount> deathsByMode{};
    std::vector<RunRecord> runs;
    // Effective time spent playing the level during this session (pause excluded).
    float playtimeSeconds = 0.f;

    int attemptStartPercent = 0;
    int currentAttemptPercent = 0;
    int currentAttemptMaxPercent = 0;
    int currentAttemptMode = 0;
    bool currentAttemptPractice = false;
    bool attemptRecorded = false;

    // True as soon as the session has valid progress that has not been saved or declined yet.
    bool hasUnsavedSessionProgress = false;

    // Internal acknowledgement state used to avoid re-prompting for the same progress.
    int acknowledgedBest = 0;
    int acknowledgedValidAttempts = 0;
    bool acknowledgedCompleted = false;
};

Session& session();

int minValidPercentGain();

void beginSession(std::string const& levelName, int levelID);
void setActiveLayer(PlayLayer* layer);
void ensureLevelLength(PlayLayer* layer);
void captureLevelLength(PlayLayer* layer);

int readLivePercent(PlayLayer* layer, PlayerObject* player = nullptr);

void accumulatePlaytime(float dt);
float recentValidRunsAverage(Session const& s, size_t maxCount = 20);

void syncLiveProgress();
void onLiveFrame(int percent, int gameMode, bool practice);
void onAttemptReset(PlayLayer* layer, int knownPercent = -1);
void onAttemptStarted(int startPercent);
void onCheckpointLoaded(int percent, bool practice, int gameMode);
void onPlayerDeath(int percent, int gameMode, bool practice);
void onLevelComplete(int gameMode, bool practice);
void onQuit(PlayLayer* layer);

void markSessionSaved();
void clearUnsavedProgress();

int detectGameMode(PlayerObject* player);
char const* gameModeName(int index);
int mostCriticalGameMode(Session const& s);
std::vector<RunRecord> topRuns(Session const& s, size_t maxCount = 3);
std::vector<int> significantRunPercents(Session const& s, size_t maxCount = 3);

} // namespace dpj

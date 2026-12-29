#include "Session.hpp"

#include <algorithm>
#include <cmath>

#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace dpj {
namespace {
PlayLayer* g_activeLayer = nullptr;
Session g_session;
int g_scannedObjectCount = -1;

char const* const kGameModeNames[kGameModeCount] = {
    "Cube", "Ship", "UFO", "Ball", "Wave", "Robot", "Spider", "Swing"
};

int clampPercent(int value) {
    return std::clamp(value, 0, 100);
}

int clampMode(int mode) {
    return (mode < 0 || mode >= kGameModeCount) ? 0 : mode;
}

// Extracts the integer part of a percentage label such as "17%", "17.42%" or " 100%".
int parsePercentText(char const* text) {
    if (!text) return 0;

    int value = 0;
    bool seenDigit = false;
    for (char const* p = text; *p; ++p) {
        char ch = *p;
        if (ch >= '0' && ch <= '9') {
            seenDigit = true;
            value = value * 10 + (ch - '0');
            if (value >= 1000) {
                value = 1000;
                break;
            }
        } else if (seenDigit) {
            // Integer part complete: stop at '.', '%' or any trailing character.
            break;
        }
    }

    if (!seenDigit) return 0;
    return clampPercent(value);
}

int percentFromLabel(PlayLayer* layer) {
    if (!layer || !layer->m_percentageLabel) return 0;
    return parsePercentText(layer->m_percentageLabel->getString());
}

int percentFromLegacyPosition(PlayLayer* layer, PlayerObject* target) {
    if (!layer || !target) return 0;

    float playerX = target->getPositionX();
    if (target->m_position.x > playerX) playerX = target->m_position.x;
    if (playerX <= 0.f) return 0;

    float denominator = 0.f;
    if (layer->m_endPortal) {
        float endX = layer->m_endPortal->getPositionX();
        if (endX > 100.f) denominator = endX;
    }
    if (denominator <= 0.f && layer->m_levelLength > 100.f) {
        denominator = layer->m_levelLength;
    }
    if (denominator <= 0.f) return 0;

    float posPercent = (playerX / denominator) * 100.f;
    return clampPercent(static_cast<int>(std::floor(std::clamp(posPercent, 0.f, 100.f))));
}

// Builds the level length directly from the level objects (max X + 300),
// or from the end portal position when it is available and valid.
float ensureComputedLevelLength(PlayLayer* layer) {
    if (!layer) return 0.f;
    Session& s = g_session;

    if (layer->m_endPortal) {
        float endX = layer->m_endPortal->getPositionX();
        if (endX > 100.f) {
            s.computedLevelLength = endX;
            return endX;
        }
    }

    int objectCount = layer->m_objects ? static_cast<int>(layer->m_objects->count()) : 0;
    bool needsScan = s.computedLevelLength <= 0.f
        || (objectCount > 0 && objectCount != g_scannedObjectCount);

    if (needsScan && layer->m_objects) {
        float maxObjectX = 0.f;
        for (GameObject* obj : CCArrayExt<GameObject*>(layer->m_objects)) {
            if (!obj) continue;
            float x = obj->getPositionX();
            if (x > maxObjectX) maxObjectX = x;
        }
        g_scannedObjectCount = objectCount;

        if (maxObjectX > 100.f) {
            float length = maxObjectX + 300.f;
            if (length > s.computedLevelLength) {
                s.computedLevelLength = length;
            }
        }
    }

    return s.computedLevelLength;
}

// Robust current percent reader for GD 2.2091, independent from UI mods:
// 1) player X / computed level length (with native API only if higher),
// 2) fallbacks: native API, percentage label, legacy fields.
int safeCurrentPercent(PlayLayer* layer, PlayerObject* player) {
    if (!layer) return 0;

    PlayerObject* target = player ? player : layer->m_player1;
    float length = ensureComputedLevelLength(layer);

    int nativePercent = std::max(
        layer->getCurrentPercentInt(),
        static_cast<int>(layer->getCurrentPercent())
    );

    if (target && length > 0.f) {
        float playerX = target->getPositionX();
        if (playerX <= 0.f && target->m_position.x > 0.f) {
            playerX = target->m_position.x;
        }
        if (playerX > 0.f) {
            float rawPct = (playerX / length) * 100.f;
            int pct = clampPercent(static_cast<int>(std::floor(rawPct)));
            if (nativePercent > pct) pct = nativePercent;
            return pct;
        }
    }

    int percent = nativePercent;
    percent = std::max(percent, percentFromLabel(layer));
    if (percent > 0) return clampPercent(percent);

    return percentFromLegacyPosition(layer, target);
}

int percentGain(Session const& s, int endPercent) {
    return endPercent - s.attemptStartPercent;
}

void addProgressRun(Session& s, int from, int to, bool practice) {
    from = clampPercent(from);
    to = clampPercent(to);
    if (to - from >= minValidPercentGain()) {
        s.runs.push_back(RunRecord{from, to, practice});
    }
}

void refreshUnsavedFlag(Session& s) {
    if (!s.active) {
        s.hasUnsavedSessionProgress = false;
        return;
    }
    bool hasNewProgress = s.bestPercent > s.acknowledgedBest
        || s.validAttempts > s.acknowledgedValidAttempts
        || (s.completed && !s.acknowledgedCompleted);
    if (hasNewProgress) {
        s.hasUnsavedSessionProgress = true;
    }
}

void acknowledgeCurrentProgress(Session& s) {
    s.hasUnsavedSessionProgress = false;
    s.acknowledgedBest = std::max(s.acknowledgedBest, s.bestPercent);
    int pendingValid = (!s.attemptRecorded && s.currentAttemptPercent - s.attemptStartPercent >= minValidPercentGain()) ? 1 : 0;
    s.acknowledgedValidAttempts = std::max(s.acknowledgedValidAttempts, s.validAttempts + pendingValid);
    if (s.completed) {
        s.acknowledgedCompleted = true;
    }
}

bool ignorePracticeEnabled() {
    return Mod::get()->getSettingValue<bool>("ignore-practice-mode");
}

bool shouldIgnorePractice(PlayLayer* layer) {
    return layer && layer->m_isPracticeMode && ignorePracticeEnabled();
}

bool shouldIgnorePracticeFlag(bool practice) {
    return practice && ignorePracticeEnabled();
}
} // namespace

Session& session() {
    return g_session;
}

int minValidPercentGain() {
    int value = static_cast<int>(Mod::get()->getSettingValue<int64_t>("min-valid-percent"));
    return std::clamp(value, 1, 100);
}

// Accumulated from PlayLayer::postUpdate() only while the game is not paused.
void accumulatePlaytime(float dt) {
    Session& s = g_session;
    if (!s.active || dt <= 0.f) return;
    // Clamp frame hitches so a lag spike cannot inflate the tracked playtime.
    s.playtimeSeconds += std::min(dt, 0.1f);
}

// Average end percentage of the last `maxCount` valid runs (including the current live
// attempt if it already gained enough). Returns -1 when there are no valid runs yet.
float recentValidRunsAverage(Session const& s, size_t maxCount) {
    if (maxCount == 0) return -1.f;
    int minGain = minValidPercentGain();
    std::vector<RunRecord> all = s.runs;
    if (!s.attemptRecorded && s.currentAttemptPercent - s.attemptStartPercent >= minGain) {
        all.push_back(RunRecord{s.attemptStartPercent, s.currentAttemptPercent, s.currentAttemptPractice});
    }

    double sum = 0.0;
    size_t count = 0;
    for (auto it = all.rbegin(); it != all.rend() && count < maxCount; ++it) {
        if (it->toPercent - it->fromPercent < minGain) continue;
        sum += it->toPercent;
        ++count;
    }
    if (count == 0) return -1.f;
    return static_cast<float>(sum / static_cast<double>(count));
}

void beginSession(std::string const& levelName, int levelID) {
    g_session = Session{};
    g_session.active = true;
    g_session.levelName = levelName;
    g_session.levelID = levelID;
    g_scannedObjectCount = -1;
}

void setActiveLayer(PlayLayer* layer) {
    g_activeLayer = layer;
}

void ensureLevelLength(PlayLayer* layer) {
    (void)ensureComputedLevelLength(layer);
}

// Called from PlayLayer::setupHasCompleted(), when all level objects and the
// level length have finished loading. Stores the biggest valid length source.
void captureLevelLength(PlayLayer* layer) {
    if (!layer) return;
    Session& s = g_session;

    float gameLength = (layer->m_levelLength > 100.f) ? layer->m_levelLength : 0.f;

    float portalX = 0.f;
    if (layer->m_endPortal) {
        float endX = layer->m_endPortal->getPositionX();
        if (endX > 100.f) portalX = endX;
    }

    float maxObjectX = 0.f;
    int objectCount = 0;
    if (layer->m_objects) {
        objectCount = static_cast<int>(layer->m_objects->count());
        for (GameObject* obj : CCArrayExt<GameObject*>(layer->m_objects)) {
            if (!obj) continue;
            float x = obj->getPositionX();
            if (x > maxObjectX) maxObjectX = x;
        }
        g_scannedObjectCount = objectCount;
    }
    float objectsLength = (maxObjectX > 100.f) ? (maxObjectX + 300.f) : 0.f;

    float best = std::max({s.computedLevelLength, gameLength, portalX, objectsLength});
    s.computedLevelLength = best;
}

int detectGameMode(PlayerObject* player) {
    if (!player) return 0;
    if (player->m_isShip) return 1;
    if (player->m_isBird) return 2;
    if (player->m_isBall) return 3;
    if (player->m_isDart) return 4;
    if (player->m_isRobot) return 5;
    if (player->m_isSpider) return 6;
    if (player->m_isSwing) return 7;
    return 0;
}

char const* gameModeName(int index) {
    return kGameModeNames[clampMode(index)];
}

int readLivePercent(PlayLayer* layer, PlayerObject* player) {
    return safeCurrentPercent(layer, player);
}

void syncLiveProgress() {
    if (!g_activeLayer) return;
    Session& s = g_session;
    if (!s.active) return;

    // With Ignore Practice Mode enabled, never let a live practice run (or a
    // checkpoint percent) leak into the tracked session statistics.
    if (shouldIgnorePractice(g_activeLayer)) {
        refreshUnsavedFlag(s);
        return;
    }

    if (!s.attemptRecorded) {
        int live = safeCurrentPercent(g_activeLayer, g_activeLayer->m_player1);
        s.currentAttemptMaxPercent = std::max(s.currentAttemptMaxPercent, live);
        s.currentAttemptPercent = std::max(s.currentAttemptPercent, s.currentAttemptMaxPercent);
        s.currentAttemptMaxPercent = std::max(s.currentAttemptMaxPercent, s.currentAttemptPercent);
        s.currentAttemptPractice = g_activeLayer->m_isPracticeMode;
        s.currentAttemptMode = detectGameMode(g_activeLayer->m_player1);
    }

    int pct = s.currentAttemptPercent;
    if (pct > s.bestPercent) s.bestPercent = pct;
    if (pct >= 100) s.completed = true;
    refreshUnsavedFlag(s);
}

void onLiveFrame(int percent, int gameMode, bool practice) {
    Session& s = g_session;
    if (!s.active || s.attemptRecorded) return;
    if (shouldIgnorePracticeFlag(practice)) return;

    int pct = clampPercent(percent);
    s.currentAttemptPractice = practice;
    s.currentAttemptMode = clampMode(gameMode);

    if (pct > s.currentAttemptMaxPercent) s.currentAttemptMaxPercent = pct;
    if (s.currentAttemptMaxPercent > s.currentAttemptPercent) {
        s.currentAttemptPercent = s.currentAttemptMaxPercent;
    }

    int best = std::max(pct, s.currentAttemptMaxPercent);
    if (best > s.bestPercent) s.bestPercent = best;
    if (s.currentAttemptMaxPercent >= 100) s.completed = true;
    refreshUnsavedFlag(s);
}

void onAttemptReset(PlayLayer* layer, int knownPercent) {
    Session& s = g_session;
    if (!s.active || s.attemptRecorded) return;
    if (shouldIgnorePractice(layer)) return;

    int pct = std::max(s.currentAttemptPercent, s.currentAttemptMaxPercent);
    if (knownPercent >= 0) {
        pct = std::max(pct, knownPercent);
    } else if (layer) {
        pct = std::max(pct, safeCurrentPercent(layer, layer->m_player1));
    }
    pct = clampPercent(pct);

    s.attemptRecorded = true;
    s.currentAttemptPercent = pct;
    s.currentAttemptMaxPercent = 0;

    if (percentGain(s, pct) >= minValidPercentGain()) {
        s.totalAttempts++;
        s.validAttempts++;
        addProgressRun(s, s.attemptStartPercent, pct, s.currentAttemptPractice);
        if (pct > s.bestPercent) s.bestPercent = pct;
        if (pct >= 100) s.completed = true;
    }
    refreshUnsavedFlag(s);
}

void onAttemptStarted(int startPercent) {
    Session& s = g_session;
    if (!s.active) return;
    if (shouldIgnorePractice(g_activeLayer)) return;

    s.attemptStartPercent = clampPercent(startPercent);
    s.currentAttemptPercent = s.attemptStartPercent;
    s.currentAttemptMaxPercent = s.attemptStartPercent;
    s.attemptRecorded = false;
    s.currentAttemptPractice = g_activeLayer ? g_activeLayer->m_isPracticeMode : false;
    s.currentAttemptMode = g_activeLayer ? detectGameMode(g_activeLayer->m_player1) : 0;
}

void onCheckpointLoaded(int percent, bool practice, int gameMode) {
    Session& s = g_session;
    if (!s.active) return;
    if (shouldIgnorePracticeFlag(practice)) return;

    int pct = clampPercent(percent);
    s.attemptStartPercent = pct;
    s.currentAttemptPercent = pct;
    s.currentAttemptMaxPercent = pct;
    s.currentAttemptPractice = practice;
    s.currentAttemptMode = clampMode(gameMode);
    s.attemptRecorded = false;
    if (pct > s.bestPercent) s.bestPercent = pct;
    refreshUnsavedFlag(s);
}

void onPlayerDeath(int percent, int gameMode, bool practice) {
    Session& s = g_session;
    if (!s.active || s.attemptRecorded) return;
    if (shouldIgnorePracticeFlag(practice)) return;

    // Never go below the highest percent observed live during this attempt.
    int pct = clampPercent(std::max(percent, s.currentAttemptMaxPercent));
    int mode = clampMode(gameMode);

    s.attemptRecorded = true;
    s.currentAttemptPercent = pct;
    s.currentAttemptMaxPercent = pct;
    s.currentAttemptMode = mode;
    s.currentAttemptPractice = practice;
    s.totalAttempts++;
    s.deathsByMode[mode]++;

    if (percentGain(s, pct) >= minValidPercentGain()) {
        s.validAttempts++;
        s.deathMap[std::min(pct, 99)]++;
        addProgressRun(s, s.attemptStartPercent, pct, practice);
        if (pct > s.bestPercent) s.bestPercent = pct;
        if (pct >= 100) s.completed = true;
    }
    refreshUnsavedFlag(s);
}

void onLevelComplete(int gameMode, bool practice) {
    Session& s = g_session;
    if (!s.active) return;
    if (shouldIgnorePracticeFlag(practice)) return;

    int mode = clampMode(gameMode);
    if (!s.attemptRecorded) {
        s.attemptRecorded = true;
        s.totalAttempts++;
        s.validAttempts++;
        s.runs.push_back(RunRecord{clampPercent(s.attemptStartPercent), 100, practice});
    }
    s.bestPercent = 100;
    s.completed = true;
    s.currentAttemptPercent = 100;
    s.currentAttemptMaxPercent = 100;
    s.currentAttemptMode = mode;
    s.currentAttemptPractice = practice;
    refreshUnsavedFlag(s);
}

void onQuit(PlayLayer* layer) {
    Session& s = g_session;
    if (s.active && layer && !shouldIgnorePractice(layer)) {
        onAttemptReset(layer);
    }
    if (g_activeLayer == layer) {
        g_activeLayer = nullptr;
    }
    if (s.active) {
        s.active = false;
    }
}

void markSessionSaved() {
    acknowledgeCurrentProgress(g_session);
}

void clearUnsavedProgress() {
    acknowledgeCurrentProgress(g_session);
}

int mostCriticalGameMode(Session const& s) {
    int bestIndex = -1;
    int bestCount = 0;
    for (int i = 0; i < kGameModeCount; ++i) {
        if (s.deathsByMode[i] > bestCount) {
            bestCount = s.deathsByMode[i];
            bestIndex = i;
        }
    }
    return bestIndex;
}

std::vector<RunRecord> topRuns(Session const& s, size_t maxCount) {
    int minGain = minValidPercentGain();
    std::vector<RunRecord> all = s.runs;
    if (!s.attemptRecorded && s.currentAttemptPercent - s.attemptStartPercent >= minGain) {
        all.push_back(RunRecord{s.attemptStartPercent, s.currentAttemptPercent, s.currentAttemptPractice});
    }

    std::sort(all.begin(), all.end(), [](RunRecord const& a, RunRecord const& b) {
        if (a.toPercent != b.toPercent) return a.toPercent > b.toPercent;
        if (a.fromPercent != b.fromPercent) return a.fromPercent < b.fromPercent;
        return static_cast<int>(a.practice) < static_cast<int>(b.practice);
    });

    std::vector<RunRecord> out;
    for (auto const& run : all) {
        if (run.toPercent - run.fromPercent < minGain) continue;
        bool duplicate = false;
        for (auto const& existing : out) {
            if (existing.toPercent == run.toPercent) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) continue;
        out.push_back(run);
        if (out.size() >= maxCount) break;
    }

    if (out.empty() && s.bestPercent >= minGain) {
        out.push_back(RunRecord{0, clampPercent(s.bestPercent), false});
    }
    return out;
}

std::vector<int> significantRunPercents(Session const& s, size_t maxCount) {
    int minGain = minValidPercentGain();
    std::vector<int> percents;
    auto pushUnique = [&percents](int to) {
        if (to < 1) return;
        if (std::find(percents.begin(), percents.end(), to) != percents.end()) return;
        percents.push_back(to);
    };

    for (auto const& run : s.runs) {
        if (run.toPercent - run.fromPercent >= minGain) {
            pushUnique(run.toPercent);
        }
    }
    if (!s.attemptRecorded && s.currentAttemptPercent - s.attemptStartPercent >= minGain) {
        pushUnique(s.currentAttemptPercent);
    }
    if (percents.empty() && s.bestPercent >= minGain) {
        pushUnique(s.bestPercent);
    }

    std::sort(percents.begin(), percents.end());
    if (percents.size() > maxCount) {
        percents.erase(percents.begin(), percents.end() - static_cast<long>(maxCount));
    }
    return percents;
}

} // namespace dpj

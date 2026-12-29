#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
#include <cmath>

#include "../Journal.hpp"
#include "../Session.hpp"

using namespace geode::prelude;

namespace {
struct PercentSample {
    float playerX = 0.f;
    float levelLen = 0.f;
    int pct = 0;
};

// Percentage independent from GD's percent API and from other UI mods:
// physical player X (m_position.x is the real physics coordinate) divided by
// the biggest valid level length source.
PercentSample sampleGeometry(PlayLayer* layer, PlayerObject* player) {
    PercentSample out;
    if (!layer) return out;

    PlayerObject* target = player ? player : layer->m_player1;
    if (!target) return out;

    out.playerX = std::max(target->m_position.x, target->getPositionX());

    float portalX = 0.f;
    if (layer->m_endPortal) {
        float endX = layer->m_endPortal->getPositionX();
        if (endX > 0.f) portalX = endX;
    }

    out.levelLen = std::max({
        layer->m_levelLength,
        dpj::session().computedLevelLength,
        portalX
    });

    if (out.levelLen > 10.f) {
        float raw = (out.playerX / out.levelLen) * 100.f;
        out.pct = std::clamp(static_cast<int>(std::round(raw)), 0, 100);
    }
    return out;
}
} // namespace

class $modify(DpjPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay) {
        if (level) {
            dpj::beginSession(level->m_levelName, static_cast<int>(level->m_levelID));
        }
        if (!PlayLayer::init(level, useReplay)) {
            return false;
        }
        dpj::setActiveLayer(this);
        return true;
    }

    // At this point all level objects and the level length have finished loading.
    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        dpj::captureLevelLength(this);
    }

    // Track the live percentage every frame when the hook is available.
    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!this->m_isPaused) {
            dpj::accumulatePlaytime(dt);
        }

        PlayerObject* player = this->m_player1;
        if (!player) return;

        auto& s = dpj::session();
        if (!s.active || s.attemptRecorded) return;
        if (player->m_isDead) return;

        auto sample = sampleGeometry(this, player);
        int percent = sample.pct;
        percent = std::max(percent, this->getCurrentPercentInt());
        percent = std::max(percent, dpj::readLivePercent(this, player));
        if (percent <= 0) return;

        dpj::onLiveFrame(
            percent,
            dpj::detectGameMode(player),
            this->m_isPracticeMode
        );
    }

    void resetLevel() {
        auto& s = dpj::session();
        int knownPercent = -1;
        if (s.active) {
            auto sample = sampleGeometry(this, this->m_player1);
            knownPercent = std::max({
                sample.pct,
                this->getCurrentPercentInt(),
                s.currentAttemptMaxPercent
            });
        }
        dpj::onAttemptReset(this, knownPercent);
        PlayLayer::resetLevel();
        // Only resets the attempt state; session.bestPercent is never touched here.
        dpj::onAttemptStarted(0);
    }

    void loadFromCheckpoint(CheckpointObject* object) {
        PlayLayer::loadFromCheckpoint(object);
        auto sample = sampleGeometry(this, this->m_player1);
        int percent = std::max({
            sample.pct,
            this->getCurrentPercentInt(),
            dpj::readLivePercent(this, this->m_player1)
        });
        dpj::onCheckpointLoaded(
            percent,
            this->m_isPracticeMode,
            dpj::detectGameMode(this->m_player1)
        );
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        // Only player 1 deaths are relevant (dual mode calls destroyPlayer for both players).
        bool isPlayer1 = (player == this->m_player1) && this->m_player1 != nullptr;

        bool wasDead = false;
        PercentSample sample;
        int currentPercentInt = 0;
        if (isPlayer1) {
            wasDead = this->m_playerDied;
            sample = sampleGeometry(this, this->m_player1);
            currentPercentInt = this->getCurrentPercentInt();
        }

        PlayLayer::destroyPlayer(player, object);

        if (!isPlayer1) return;

        // GD 2.2 PlayLayer::destroyPlayer() starts with:
        //   if (m_player1->m_isLocked || m_playerDied) return;
        // While the player is locked at the start of an attempt, GD (or other mods)
        // still calls destroyPlayer every frame; those calls must not be recorded as
        // 0% deaths. A real death always flips m_playerDied from false to true inside
        // PlayLayer::destroyPlayer().
        bool nowDead = this->m_playerDied;
        if (!nowDead || wasDead) {
            return;
        }

        auto& s = dpj::session();
        int endPercent = std::max({
            sample.pct,
            currentPercentInt,
            s.currentAttemptMaxPercent
        });

        int mode = dpj::detectGameMode(player);
        dpj::onPlayerDeath(endPercent, mode, this->m_isPracticeMode);
    }

    void levelComplete() {
        int mode = dpj::detectGameMode(this->m_player1);
        bool practice = this->m_isPracticeMode;
        dpj::onLevelComplete(mode, practice);

        if (!practice && Mod::get()->getSettingValue<bool>("auto-save-on-complete")) {
            auto& s = dpj::session();
            auto& journal = dpj::Journal::get();
            if (!journal.loaded()) journal.load();
            if (auto* folder = journal.getOrCreateLevelFolder(s.levelName, s.levelID)) {
                journal.saveSession(s, *folder);
                journal.save();
                dpj::markSessionSaved();
            }
        }

        PlayLayer::levelComplete();
    }

    void onQuit() {
        dpj::onQuit(this);
        PlayLayer::onQuit();
    }
};

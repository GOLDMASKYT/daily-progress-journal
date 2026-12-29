#include "Journal.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <ctime>
#include <utility>

#include <Geode/Geode.hpp>
#include <Geode/utils/file.hpp>
#include <fmt/format.h>

using namespace geode::prelude;

namespace dpj {
namespace {

Session g_session;

std::string lower(std::string value) {
    for (char& ch : value) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return value;
}

std::string trimmed(std::string const& value) {
    size_t begin = 0;
    while (begin < value.size() && std::isspace(static_cast<unsigned char>(value[begin]))) {
        ++begin;
    }
    size_t end = value.size();
    while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1]))) {
        --end;
    }
    return value.substr(begin, end - begin);
}

std::string nowDate() {
    auto now = std::chrono::system_clock::now();
    std::time_t stamp = std::chrono::system_clock::to_time_t(now);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &stamp);
#else
    localtime_r(&stamp, &local);
#endif
    return fmt::format(
        "{:04d}-{:02d}-{:02d} {:02d}:{:02d}",
        local.tm_year + 1900,
        local.tm_mon + 1,
        local.tm_mday,
        local.tm_hour,
        local.tm_min
    );
}

long long nowMilliseconds() {
    auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
}

int readInt(matjson::Value const& value) {
    return static_cast<int>(value.asInt().unwrapOr(0));
}

}

Session& session() {
    return g_session;
}

int minValidPercent() {
    return std::clamp(static_cast<int>(Mod::get()->getSettingValue<int64_t>("min-valid-percent")), 1, 100);
}

bool Session::hasUnsaved() const {
    if (!active) return false;
    bool pending = !attemptRecorded && attemptStarted && attemptBest - attemptStart >= minValidPercent();
    return bestPercent > handledBest
        || validAttempts + (pending ? 1 : 0) > handledValid
        || (completed && !handledCompleted);
}

void Session::markHandled() {
    bool pending = !attemptRecorded && attemptStarted && attemptBest - attemptStart >= minValidPercent();
    handledBest = bestPercent;
    handledValid = std::max(handledValid, validAttempts + (pending ? 1 : 0));
    handledCompleted = completed;
}

void beginSession(std::string const& levelName, int levelID) {
    g_session = Session{};
    g_session.active = true;
    g_session.levelName = levelName;
    g_session.levelID = levelID;
}

void endSession() {
    g_session.active = false;
}

void onLivePercent(int percent) {
    auto& current = g_session;
    if (!current.active || current.attemptRecorded) return;
    percent = std::clamp(percent, 0, 100);
    if (!current.attemptStarted) {
        current.attemptStarted = true;
        current.attemptStart = percent;
        current.attemptBest = percent;
    } else if (percent > current.attemptBest) {
        current.attemptBest = percent;
    }
    if (current.attemptBest > current.bestPercent) {
        current.bestPercent = current.attemptBest;
    }
    if (current.bestPercent >= 100) {
        current.completed = true;
    }
}

void onDeath(int percent) {
    auto& current = g_session;
    if (!current.active || current.attemptRecorded) return;
    current.attemptRecorded = true;
    current.totalAttempts++;
    int start = current.attemptStarted ? current.attemptStart : 0;
    int end = std::clamp(std::max(percent, current.attemptBest), 0, 100);
    if (end - start >= minValidPercent()) {
        current.validAttempts++;
        current.deathMap[std::min(end, kDeathBuckets - 1)]++;
        current.runs.push_back({start, end});
    }
    if (end > current.bestPercent) {
        current.bestPercent = end;
    }
    if (current.bestPercent >= 100) {
        current.completed = true;
    }
}

void onComplete() {
    auto& current = g_session;
    if (!current.active) return;
    if (!current.attemptRecorded) {
        current.attemptRecorded = true;
        current.totalAttempts++;
        current.validAttempts++;
        current.runs.push_back({current.attemptStarted ? current.attemptStart : 0, 100});
    }
    current.bestPercent = 100;
    current.completed = true;
}

void onReset() {
    auto& current = g_session;
    current.attemptStarted = false;
    current.attemptRecorded = false;
    current.attemptStart = 0;
    current.attemptBest = 0;
}

std::vector<Run> sessionRuns(Session const& session) {
    std::vector<Run> runs = session.runs;
    if (!session.attemptRecorded && session.attemptStarted && session.attemptBest - session.attemptStart >= minValidPercent()) {
        runs.push_back({session.attemptStart, std::clamp(session.attemptBest, 0, 100)});
    }
    return runs;
}

std::vector<Run> topRuns(std::vector<Run> const& runs, size_t maxCount) {
    std::vector<Run> sorted = runs;
    std::sort(sorted.begin(), sorted.end(), [](Run const& a, Run const& b) {
        if (a.to != b.to) return a.to > b.to;
        return a.from < b.from;
    });

    std::vector<Run> result;
    for (auto const& run : sorted) {
        bool duplicate = false;
        for (auto const& existing : result) {
            if (existing.to == run.to) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) continue;
        result.push_back(run);
        if (result.size() >= maxCount) break;
    }
    return result;
}

std::string formatRuns(std::vector<Run> const& runs, size_t maxCount) {
    auto top = topRuns(runs, maxCount);
    if (top.empty()) return "none";
    std::string out;
    for (size_t i = 0; i < top.size(); ++i) {
        if (i > 0) out += ", ";
        out += fmt::format("{}% -> {}%", top[i].from, top[i].to);
    }
    return out;
}

Journal& Journal::get() {
    static Journal instance;
    return instance;
}

int Journal::findFolderIndex(std::string const& name, int levelID) const {
    if (levelID != 0) {
        for (size_t i = 0; i < m_folders.size(); ++i) {
            if (m_folders[i].levelID == levelID) return static_cast<int>(i);
        }
    }
    std::string wanted = lower(trimmed(name));
    for (size_t i = 0; i < m_folders.size(); ++i) {
        if (lower(m_folders[i].name) == wanted) return static_cast<int>(i);
    }
    return -1;
}

Folder* Journal::findOrCreateFolder(std::string const& name, int levelID) {
    int index = this->findFolderIndex(name, levelID);
    if (index >= 0) return &m_folders[index];
    Folder folder;
    folder.name = trimmed(name);
    if (folder.name.empty()) folder.name = "Unnamed Level";
    folder.levelID = levelID;
    m_folders.push_back(std::move(folder));
    return &m_folders.back();
}

Folder const* Journal::findFolder(std::string const& name, int levelID) const {
    int index = this->findFolderIndex(name, levelID);
    return index >= 0 ? &m_folders[index] : nullptr;
}

int Journal::folderBest(Folder const& folder) const {
    int best = 0;
    for (auto const& entry : folder.entries) {
        best = std::max(best, entry.completed ? 100 : entry.bestPercent);
    }
    return best;
}

void Journal::recordSession(Session const& current) {
    Folder* folder = this->findOrCreateFolder(current.levelName, current.levelID);
    if (!folder) return;

    int pendingBest = (!current.attemptRecorded && current.attemptStarted)
        ? std::clamp(current.attemptBest, 0, 100)
        : 0;
    bool pendingValid = !current.attemptRecorded
        && current.attemptStarted
        && pendingBest - current.attemptStart >= minValidPercent();

    Entry entry;
    entry.timestamp = nowMilliseconds();
    entry.date = nowDate();
    entry.bestPercent = std::clamp(std::max(current.bestPercent, pendingBest), 0, 100);
    entry.completed = current.completed || entry.bestPercent >= 100;
    entry.totalAttempts = current.totalAttempts + (pendingValid ? 1 : 0);
    entry.validAttempts = current.validAttempts + (pendingValid ? 1 : 0);
    entry.deathMap = current.deathMap;
    entry.runs = topRuns(sessionRuns(current), 5);
    folder->entries.insert(folder->entries.begin(), std::move(entry));
}

void Journal::eraseFolder(std::string const& name, int levelID) {
    int index = this->findFolderIndex(name, levelID);
    if (index >= 0) {
        m_folders.erase(m_folders.begin() + index);
    }
}

void Journal::eraseEntry(std::string const& folderName, int folderLevelID, long long timestamp) {
    int index = this->findFolderIndex(folderName, folderLevelID);
    if (index < 0) return;
    auto& entries = m_folders[index].entries;
    auto it = std::find_if(entries.begin(), entries.end(), [timestamp](Entry const& entry) {
        return entry.timestamp == timestamp;
    });
    if (it != entries.end()) {
        entries.erase(it);
    }
}

void Journal::load() {
    m_folders.clear();

    auto path = Mod::get()->getSaveDir() / "journal.json";
    auto content = geode::utils::file::readString(path);
    if (!content) return;

    auto parsed = matjson::parse(content.unwrap());
    if (!parsed) return;

    auto root = parsed.unwrap();
    if (!root.isObject()) return;

    auto foldersValue = root["folders"];
    if (!foldersValue.isArray()) return;
    auto foldersResult = foldersValue.asArray();
    if (!foldersResult) return;

    for (auto const& folderValue : foldersResult.unwrap()) {
        if (!folderValue.isObject()) continue;

        Folder folder;
        folder.name = folderValue["name"].asString().unwrapOr("Unnamed Level");
        if (trimmed(folder.name).empty()) folder.name = "Unnamed Level";
        folder.levelID = readInt(folderValue["levelId"]);

        auto entriesValue = folderValue["entries"];
        if (entriesValue.isArray()) {
            auto entriesResult = entriesValue.asArray();
            if (entriesResult) {
                for (auto const& entryValue : entriesResult.unwrap()) {
                    if (!entryValue.isObject()) continue;

                    Entry entry;
                    entry.timestamp = static_cast<long long>(entryValue["timestamp"].asDouble().unwrapOr(0.0));
                    entry.date = entryValue["date"].asString().unwrapOr("");
                    std::string time = entryValue["time"].asString().unwrapOr("");
                    if (!time.empty()) {
                        if (!entry.date.empty()) entry.date += " ";
                        entry.date += time;
                    }
                    entry.bestPercent = std::clamp(readInt(entryValue["bestPercent"]), 0, 100);
                    entry.completed = entryValue["completed"].asBool().unwrapOr(false) || entry.bestPercent >= 100;
                    entry.totalAttempts = std::max(0, readInt(entryValue["totalAttempts"]));
                    entry.validAttempts = std::max(0, readInt(entryValue["validAttempts"]));

                    auto deathMapValue = entryValue["deathMap"];
                    if (deathMapValue.isArray()) {
                        auto deathMapResult = deathMapValue.asArray();
                        if (deathMapResult) {
                            auto const& values = deathMapResult.unwrap();
                            for (size_t i = 0; i < entry.deathMap.size() && i < values.size(); ++i) {
                                entry.deathMap[i] = std::max(0, readInt(values[i]));
                            }
                        }
                    }

                    auto runsValue = entryValue["runs"];
                    if (runsValue.isArray()) {
                        auto runsResult = runsValue.asArray();
                        if (runsResult) {
                            for (auto const& runValue : runsResult.unwrap()) {
                                if (!runValue.isObject()) continue;
                                Run run;
                                run.from = std::clamp(readInt(runValue["from"]), 0, 100);
                                run.to = std::clamp(readInt(runValue["to"]), 0, 100);
                                entry.runs.push_back(run);
                            }
                        }
                    }

                    folder.entries.push_back(std::move(entry));
                }
            }
        }

        m_folders.push_back(std::move(folder));
    }
}

void Journal::save() {
    matjson::Value root = matjson::Value::object();
    root["version"] = 1;

    matjson::Value foldersValue = matjson::Value::array();
    for (auto const& folder : m_folders) {
        matjson::Value folderValue = matjson::Value::object();
        folderValue["name"] = folder.name;
        folderValue["levelId"] = folder.levelID;

        matjson::Value entriesValue = matjson::Value::array();
        for (auto const& entry : folder.entries) {
            matjson::Value entryValue = matjson::Value::object();
            entryValue["timestamp"] = static_cast<double>(entry.timestamp);
            entryValue["date"] = entry.date;
            entryValue["bestPercent"] = entry.bestPercent;
            entryValue["completed"] = entry.completed;
            entryValue["totalAttempts"] = entry.totalAttempts;
            entryValue["validAttempts"] = entry.validAttempts;

            matjson::Value deathMapValue = matjson::Value::array();
            for (int count : entry.deathMap) {
                deathMapValue.push(count);
            }
            entryValue["deathMap"] = deathMapValue;

            matjson::Value runsValue = matjson::Value::array();
            for (auto const& run : entry.runs) {
                matjson::Value runValue = matjson::Value::object();
                runValue["from"] = run.from;
                runValue["to"] = run.to;
                runsValue.push(runValue);
            }
            entryValue["runs"] = runsValue;

            entriesValue.push(entryValue);
        }
        folderValue["entries"] = entriesValue;
        foldersValue.push(folderValue);
    }
    root["folders"] = foldersValue;

    auto dir = Mod::get()->getSaveDir();
    (void)geode::utils::file::createDirectoryAll(dir);
    auto written = geode::utils::file::writeStringSafe(dir / "journal.json", root.dump(2));
    if (!written) {
        log::warn("Failed to write journal.json");
    }
}

void saveActiveSession() {
    auto& current = session();
    if (!current.active) return;
    auto& journal = Journal::get();
    journal.recordSession(current);
    journal.save();
    current.markHandled();
}

}

#include "Journal.hpp"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <ctime>
#include <optional>
#include <utility>

#include <Geode/Geode.hpp>
#include <Geode/utils/file.hpp>
#include <fmt/format.h>

using namespace geode::prelude;

namespace dpj {
namespace {

int g_entrySerial = 0;
int g_folderSerial = 0;

std::tm localNowTm() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    return tm;
}

long long nowMilliseconds() {
    auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
}

long long nowSeconds() {
    auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
}

std::string formatDate(std::tm const& tm) {
    return fmt::format("{:04d}-{:02d}-{:02d}", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
}

std::string formatTime(std::tm const& tm) {
    return fmt::format("{:02d}:{:02d}", tm.tm_hour, tm.tm_min);
}

std::string toLower(std::string value) {
    for (char& ch : value) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return value;
}

bool sameRun(RunRecord const& a, RunRecord const& b) {
    return a.fromPercent == b.fromPercent && a.toPercent == b.toPercent && a.practice == b.practice;
}

std::string runsSummary(std::vector<RunRecord> const& runs, size_t maxCount) {
    int minGain = minValidPercentGain();
    std::string out;
    size_t shown = 0;
    for (auto const& run : runs) {
        if (shown >= maxCount) break;
        if (run.toPercent - run.fromPercent < minGain) continue;
        if (!out.empty()) out += ", ";
        out += fmt::format("{}% -> {}%{}", run.fromPercent, run.toPercent, run.practice ? " (Practice)" : "");
        ++shown;
    }
    return out.empty() ? "none" : out;
}

asp::fs::Path journalFilePath() {
    return Mod::get()->getSaveDir() / "journal.json";
}

std::string makeFolderId() {
    return fmt::format("f-{}-{}", nowMilliseconds(), ++g_folderSerial);
}

int readInt(matjson::Value const& value) {
    return static_cast<int>(value.asInt().unwrapOr(0));
}

RunRecord parseRun(matjson::Value const& value) {
    RunRecord run;
    run.fromPercent = std::clamp(readInt(value["from"]), 0, 100);
    run.toPercent = std::clamp(readInt(value["to"]), 0, 100);
    run.practice = value["practice"].asBool().unwrapOr(false);
    return run;
}

template <size_t N>
void readIntArray(matjson::Value const& value, std::array<int, N>& out) {
    if (!value.isArray()) return;
    auto array = value.asArray();
    if (!array) return;
    auto const& items = array.unwrap();
    for (size_t i = 0; i < N && i < items.size(); ++i) {
        out[i] = std::max(0, readInt(items[i]));
    }
}

std::optional<JournalEntry> parseEntry(matjson::Value const& value) {
    if (!value.isObject()) return std::nullopt;

    JournalEntry entry;
    entry.id = value["id"].asString().unwrapOr("");
    entry.date = value["date"].asString().unwrapOr("");
    entry.time = value["time"].asString().unwrapOr("");
    entry.timestamp = static_cast<long long>(value["timestamp"].asDouble().unwrapOr(0.0));
    entry.bestPercent = std::clamp(readInt(value["bestPercent"]), 0, 100);
    entry.completed = value["completed"].asBool().unwrapOr(false);
    entry.totalAttempts = std::max(0, readInt(value["totalAttempts"]));
    entry.validAttempts = std::max(0, readInt(value["validAttempts"]));

    auto runsVal = value["runs"];
    if (runsVal.isArray()) {
        auto runsRes = runsVal.asArray();
        if (runsRes) {
            for (auto const& runVal : runsRes.unwrap()) {
                if (runVal.isObject()) entry.runs.push_back(parseRun(runVal));
            }
        }
    }

    auto deathMapVal = value["deathMap"];
    readIntArray(deathMapVal, entry.deathMap);
    auto deathsByModeVal = value["deathsByMode"];
    readIntArray(deathsByModeVal, entry.deathsByMode);
    return entry;
}

std::optional<Folder> parseFolder(matjson::Value const& value) {
    if (!value.isObject()) return std::nullopt;

    Folder folder;
    folder.id = value["id"].asString().unwrapOr("");
    folder.parentId = value["parentId"].asString().unwrapOr("");
    folder.name = value["name"].asString().unwrapOr("Folder");
    if (trimText(folder.name).empty()) folder.name = "Folder";
    folder.levelID = readInt(value["levelId"]);
    folder.createdAt = static_cast<long long>(value["createdAt"].asDouble().unwrapOr(0.0));

    auto entriesVal = value["entries"];
    if (entriesVal.isArray()) {
        auto entriesRes = entriesVal.asArray();
        if (entriesRes) {
            for (auto const& entryVal : entriesRes.unwrap()) {
                if (auto entry = parseEntry(entryVal)) {
                    folder.entries.push_back(std::move(*entry));
                }
            }
        }
    }
    return folder;
}

matjson::Value runToJson(RunRecord const& run) {
    matjson::Value value = matjson::Value::object();
    value["from"] = run.fromPercent;
    value["to"] = run.toPercent;
    value["practice"] = run.practice;
    return value;
}

template <size_t N>
matjson::Value intArrayToJson(std::array<int, N> const& values) {
    matjson::Value array = matjson::Value::array();
    for (int value : values) {
        array.push(value);
    }
    return array;
}

matjson::Value entryToJson(JournalEntry const& entry) {
    matjson::Value value = matjson::Value::object();
    value["id"] = entry.id;
    value["date"] = entry.date;
    value["time"] = entry.time;
    value["timestamp"] = static_cast<double>(entry.timestamp);
    value["bestPercent"] = entry.bestPercent;
    value["completed"] = entry.completed;
    value["totalAttempts"] = entry.totalAttempts;
    value["validAttempts"] = entry.validAttempts;

    matjson::Value runs = matjson::Value::array();
    for (auto const& run : entry.runs) {
        runs.push(runToJson(run));
    }
    value["runs"] = runs;
    value["deathMap"] = intArrayToJson(entry.deathMap);
    value["deathsByMode"] = intArrayToJson(entry.deathsByMode);
    return value;
}

void assignFolderIds(std::vector<Folder>& folders) {
    auto hasId = [&folders](std::string const& id) {
        if (id.empty()) return false;
        for (auto const& folder : folders) {
            if (folder.id == id) return true;
        }
        return false;
    };

    std::vector<std::string> assigned;
    for (auto& folder : folders) {
        bool duplicate = !folder.id.empty()
            && std::find(assigned.begin(), assigned.end(), folder.id) != assigned.end();
        if (folder.id.empty() || duplicate) {
            std::string newId;
            do {
                newId = makeFolderId();
            } while (hasId(newId)
                || std::find(assigned.begin(), assigned.end(), newId) != assigned.end());
            folder.id = newId;
        }
        assigned.push_back(folder.id);
    }
}

void repairFolderParents(std::vector<Folder>& folders) {
    auto indexOf = [&folders](std::string const& id) -> int {
        for (size_t i = 0; i < folders.size(); ++i) {
            if (folders[i].id == id) return static_cast<int>(i);
        }
        return -1;
    };

    for (auto& folder : folders) {
        if (folder.parentId.empty()) continue;
        if (folder.parentId == folder.id) {
            folder.parentId.clear();
            continue;
        }
        if (indexOf(folder.parentId) < 0) {
            folder.parentId.clear();
            continue;
        }
        bool cycle = false;
        std::string current = folder.parentId;
        for (size_t guard = 0; guard <= folders.size() && !current.empty(); ++guard) {
            if (current == folder.id) {
                cycle = true;
                break;
            }
            int idx = indexOf(current);
            if (idx < 0) break;
            current = folders[idx].parentId;
        }
        if (cycle) folder.parentId.clear();
    }
}

}

std::string trimText(std::string const& input) {
    size_t start = 0;
    while (start < input.size() && std::isspace(static_cast<unsigned char>(input[start]))) {
        ++start;
    }
    size_t end = input.size();
    while (end > start && std::isspace(static_cast<unsigned char>(input[end - 1]))) {
        --end;
    }
    return input.substr(start, end - start);
}

int maxRunsPerEntry() {
    int value = static_cast<int>(Mod::get()->getSettingValue<int64_t>("max-runs-in-entry"));
    return std::clamp(value, 1, 15);
}

Journal& Journal::get() {
    static Journal instance;
    return instance;
}

void Journal::load() {
    m_folders.clear();
    m_loaded = true;

    auto fileRes = geode::utils::file::readString(journalFilePath());
    if (!fileRes) return;

    auto parseRes = matjson::parse(fileRes.unwrap());
    if (!parseRes) {
        log::warn("Daily Progress Journal: impossible to parse journal.json");
        return;
    }

    auto root = parseRes.unwrap();
    if (!root.isObject()) return;

    auto foldersVal = root["folders"];
    if (!foldersVal.isArray()) return;

    auto foldersRes = foldersVal.asArray();
    if (!foldersRes) return;

    for (auto const& folderVal : foldersRes.unwrap()) {
        if (auto folder = parseFolder(folderVal)) {
            m_folders.push_back(std::move(*folder));
        }
    }

    assignFolderIds(m_folders);
    repairFolderParents(m_folders);
}

void Journal::save() {
    matjson::Value root = matjson::Value::object();
    root["version"] = 2;

    matjson::Value foldersArray = matjson::Value::array();
    for (auto const& folder : m_folders) {
        matjson::Value folderObj = matjson::Value::object();
        folderObj["id"] = folder.id;
        folderObj["parentId"] = folder.parentId;
        folderObj["name"] = folder.name;
        folderObj["levelId"] = folder.levelID;
        folderObj["createdAt"] = static_cast<double>(folder.createdAt);

        matjson::Value entriesArray = matjson::Value::array();
        for (auto const& entry : folder.entries) {
            entriesArray.push(entryToJson(entry));
        }
        folderObj["entries"] = entriesArray;
        foldersArray.push(folderObj);
    }
    root["folders"] = foldersArray;

    auto saveDir = Mod::get()->getSaveDir();
    (void)geode::utils::file::createDirectoryAll(saveDir);
    auto writeRes = geode::utils::file::writeStringSafe(journalFilePath(), root.dump(2));
    if (!writeRes) {
        log::warn("Daily Progress Journal: impossible to write journal.json");
    }
}

Folder* Journal::findFolderForLevel(int levelID, std::string const& levelName) {
    if (levelID != 0) {
        for (auto& folder : m_folders) {
            if (folder.levelID == levelID) return &folder;
        }
    }
    if (!levelName.empty()) {
        for (auto& folder : m_folders) {
            if (folder.name == levelName) return &folder;
        }
    }
    return nullptr;
}

Folder* Journal::findFolderByName(std::string const& name) {
    std::string lowered = toLower(trimText(name));
    if (lowered.empty()) return nullptr;
    for (auto& folder : m_folders) {
        if (toLower(folder.name) == lowered) return &folder;
    }
    return nullptr;
}

Folder* Journal::findFolderById(std::string const& id) {
    if (id.empty()) return nullptr;
    for (auto& folder : m_folders) {
        if (folder.id == id) return &folder;
    }
    return nullptr;
}

Folder const* Journal::findFolderById(std::string const& id) const {
    if (id.empty()) return nullptr;
    for (auto const& folder : m_folders) {
        if (folder.id == id) return &folder;
    }
    return nullptr;
}

int Journal::folderIndexById(std::string const& id) const {
    if (id.empty()) return -1;
    for (size_t i = 0; i < m_folders.size(); ++i) {
        if (m_folders[i].id == id) return static_cast<int>(i);
    }
    return -1;
}

std::vector<int> Journal::childFolderIndices(std::string const& parentId) const {
    std::vector<int> out;
    for (size_t i = 0; i < m_folders.size(); ++i) {
        if (m_folders[i].parentId == parentId) out.push_back(static_cast<int>(i));
    }
    return out;
}

std::vector<int> Journal::descendantFolderIndices(int folderIndex) const {
    std::vector<int> out;
    if (folderIndex < 0 || folderIndex >= static_cast<int>(m_folders.size())) return out;

    std::vector<std::string> queue;
    queue.push_back(m_folders[folderIndex].id);
    while (!queue.empty()) {
        std::string current = queue.back();
        queue.pop_back();
        for (size_t i = 0; i < m_folders.size(); ++i) {
            if (static_cast<int>(i) == folderIndex) continue;
            if (m_folders[i].parentId != current) continue;
            if (std::find(out.begin(), out.end(), static_cast<int>(i)) != out.end()) continue;
            out.push_back(static_cast<int>(i));
            queue.push_back(m_folders[i].id);
        }
    }
    return out;
}

int Journal::folderTotalEntries(Folder const& folder) const {
    int total = static_cast<int>(folder.entries.size());
    std::vector<std::string> stack;
    std::vector<std::string> visited;
    if (!folder.id.empty()) {
        stack.push_back(folder.id);
        visited.push_back(folder.id);
    }
    while (!stack.empty()) {
        std::string current = stack.back();
        stack.pop_back();
        for (auto const& child : m_folders) {
            if (child.parentId != current) continue;
            if (std::find(visited.begin(), visited.end(), child.id) != visited.end()) continue;
            visited.push_back(child.id);
            total += static_cast<int>(child.entries.size());
            stack.push_back(child.id);
        }
    }
    return total;
}

bool Journal::moveFolder(int folderIndex, std::string const& newParentId) {
    if (folderIndex < 0 || folderIndex >= static_cast<int>(m_folders.size())) return false;
    if (!newParentId.empty()) {
        if (newParentId == m_folders[folderIndex].id) return false;
        int destination = folderIndexById(newParentId);
        if (destination < 0 || destination == folderIndex) return false;
        auto descendants = descendantFolderIndices(folderIndex);
        if (std::find(descendants.begin(), descendants.end(), destination) != descendants.end()) {
            return false;
        }
    }

    std::string lowered = toLower(trimText(m_folders[folderIndex].name));
    for (size_t i = 0; i < m_folders.size(); ++i) {
        if (static_cast<int>(i) == folderIndex) continue;
        if (m_folders[i].parentId == newParentId && toLower(m_folders[i].name) == lowered) {
            return false;
        }
    }

    m_folders[folderIndex].parentId = newParentId;
    return true;
}

Folder* Journal::createFolder(std::string const& rawName, int levelID, std::string const& parentId) {
    std::string name = trimText(rawName);
    if (name.empty()) return nullptr;
    if (name.size() > 32) name = name.substr(0, 32);

    if (!parentId.empty() && folderIndexById(parentId) < 0) return nullptr;

    std::string lowered = toLower(name);
    for (auto const& folder : m_folders) {
        if (folder.parentId == parentId && toLower(folder.name) == lowered) return nullptr;
    }

    Folder folder;
    do {
        folder.id = makeFolderId();
    } while (folderIndexById(folder.id) >= 0);
    folder.parentId = parentId;
    folder.name = name;
    folder.levelID = levelID;
    folder.createdAt = nowSeconds();
    m_folders.push_back(std::move(folder));
    return &m_folders.back();
}

Folder* Journal::getOrCreateLevelFolder(std::string const& levelName, int levelID) {
    if (auto* existing = findFolderForLevel(levelID, levelName)) {
        return existing;
    }
    std::string name = trimText(levelName);
    if (name.empty()) name = "Unnamed Level";
    if (auto* existingByName = findFolderByName(name)) {
        return existingByName;
    }
    return createFolder(name, levelID);
}

bool Journal::saveSession(Session const& session, Folder& folder) {
    std::tm tm = localNowTm();
    long long timestamp = nowMilliseconds();
    int minGain = minValidPercentGain();
    bool pendingValid = !session.attemptRecorded && session.currentAttemptPercent - session.attemptStartPercent >= minGain;

    JournalEntry entry;
    entry.id = fmt::format("{}-{}", timestamp, ++g_entrySerial);
    entry.date = formatDate(tm);
    entry.time = formatTime(tm);
    entry.timestamp = timestamp;
    entry.bestPercent = std::clamp(std::max(session.bestPercent, session.currentAttemptPercent), 0, 100);
    entry.completed = session.completed || entry.bestPercent >= 100;
    entry.totalAttempts = session.totalAttempts + (pendingValid ? 1 : 0);
    entry.validAttempts = session.validAttempts + (pendingValid ? 1 : 0);

    auto appendRun = [&entry, minGain](RunRecord const& run) {
        if (run.toPercent - run.fromPercent < minGain) return;
        for (auto const& existingRun : entry.runs) {
            if (sameRun(existingRun, run)) return;
        }
        entry.runs.push_back(run);
    };

    for (auto const& run : session.runs) {
        appendRun(run);
    }
    if (!session.attemptRecorded && session.currentAttemptPercent - session.attemptStartPercent >= minGain) {
        appendRun(RunRecord{session.attemptStartPercent, session.currentAttemptPercent, session.currentAttemptPractice});
    }
    if (entry.runs.empty() && entry.bestPercent >= minGain) {
        appendRun(RunRecord{0, entry.bestPercent, session.currentAttemptPractice});
    }

    entry.deathMap = session.deathMap;
    entry.deathsByMode = session.deathsByMode;

    std::sort(entry.runs.begin(), entry.runs.end(), [](RunRecord const& a, RunRecord const& b) {
        if (a.toPercent != b.toPercent) return a.toPercent > b.toPercent;
        if (a.fromPercent != b.fromPercent) return a.fromPercent < b.fromPercent;
        return static_cast<int>(a.practice) < static_cast<int>(b.practice);
    });
    size_t maxRuns = static_cast<size_t>(maxRunsPerEntry());
    if (entry.runs.size() > maxRuns) {
        entry.runs.resize(maxRuns);
    }

    folder.entries.insert(folder.entries.begin(), std::move(entry));
    return true;
}

void Journal::deleteEntry(int folderIndex, int entryIndex) {
    if (folderIndex < 0 || folderIndex >= static_cast<int>(m_folders.size())) return;
    auto& entries = m_folders[folderIndex].entries;
    if (entryIndex < 0 || entryIndex >= static_cast<int>(entries.size())) return;
    entries.erase(entries.begin() + entryIndex);
}

void Journal::deleteFolder(int folderIndex) {
    if (folderIndex < 0 || folderIndex >= static_cast<int>(m_folders.size())) return;
    auto all = descendantFolderIndices(folderIndex);
    all.push_back(folderIndex);
    std::sort(all.begin(), all.end());
    all.erase(std::unique(all.begin(), all.end()), all.end());
    for (auto it = all.rbegin(); it != all.rend(); ++it) {
        if (*it >= 0 && *it < static_cast<int>(m_folders.size())) {
            m_folders.erase(m_folders.begin() + *it);
        }
    }
}

int Journal::folderBest(Folder const& folder) const {
    auto ownBest = [](Folder const& f) {
        int best = 0;
        for (auto const& entry : f.entries) {
            best = std::max(best, entry.bestPercent);
            if (entry.completed) best = std::max(best, 100);
        }
        return best;
    };

    int best = ownBest(folder);
    std::vector<std::string> stack;
    std::vector<std::string> visited;
    if (!folder.id.empty()) {
        stack.push_back(folder.id);
        visited.push_back(folder.id);
    }
    while (!stack.empty()) {
        std::string current = stack.back();
        stack.pop_back();
        for (auto const& child : m_folders) {
            if (child.parentId != current) continue;
            if (std::find(visited.begin(), visited.end(), child.id) != visited.end()) continue;
            visited.push_back(child.id);
            best = std::max(best, ownBest(child));
            stack.push_back(child.id);
        }
    }
    return best;
}

std::string Journal::buildDiaryText(Session const& session) const {
    std::string out = "=== DAILY PROGRESS JOURNAL ===\n";

    std::string levelName = session.levelName.empty() ? "No active session" : session.levelName;
    out += fmt::format("Current session: {}\n", levelName);
    out += fmt::format("Best progress: {}% (valid attempts: {}/{})\n",
        std::clamp(session.bestPercent, 0, 100), session.validAttempts, session.totalAttempts);

    int critical = mostCriticalGameMode(session);
    if (critical >= 0) {
        out += fmt::format("Critical gamemode: {} ({} deaths)\n", gameModeName(critical), session.deathsByMode[critical]);
    } else {
        out += "Critical gamemode: none\n";
    }

    auto top = topRuns(session, 1);
    if (!top.empty()) {
        auto const& run = top.front();
        out += fmt::format("Top run: {}% -> {}%{}\n", run.fromPercent, run.toPercent, run.practice ? " (Practice)" : "");
    } else {
        out += "Top run: none\n";
    }

    auto significant = significantRunPercents(session, 6);
    if (!significant.empty()) {
        out += "Significant runs: ";
        for (size_t i = 0; i < significant.size(); ++i) {
            if (i > 0) out += ", ";
            out += fmt::format("{}%", significant[i]);
        }
        out += "\n";
    }

    out += fmt::format("\nFolders ({}):\n", m_folders.size());
    if (m_folders.empty()) {
        out += "  (no saved folders)\n";
    }

    for (auto const& folder : m_folders) {
        out += fmt::format("\nFolder: {} (Best: {}%, {} {})\n",
            folder.name, folderBest(folder), folder.entries.size(),
            folder.entries.size() == 1 ? "entry" : "entries");
        if (folder.entries.empty()) {
            out += "  (no saved entries)\n";
        }
        for (auto const& entry : folder.entries) {
            std::string runsText = runsSummary(entry.runs, static_cast<size_t>(maxRunsPerEntry()));
            if (runsText == "none" && entry.bestPercent >= minValidPercentGain()) {
                runsText = fmt::format("0% -> {}%", entry.bestPercent);
            }
            out += fmt::format("  [{} {}] Best: {}%{} | Valid attempts: {}/{} | Runs: {}\n",
                entry.date, entry.time, entry.bestPercent, entry.completed ? " (COMPLETED)" : "",
                entry.validAttempts, entry.totalAttempts, runsText);
        }
    }

    return out;
}

}

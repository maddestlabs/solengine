#include "solengine/stats_manager.hpp"
#include "solengine/json_parser.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <sstream>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

namespace solengine {

namespace {

int64_t currentUnixSeconds() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

std::string formatDateStamp(int64_t ts) {
    std::time_t t = static_cast<std::time_t>(ts);
    std::tm tmBuf{};
#if defined(_WIN32)
    localtime_s(&tmBuf, &t);
#else
    localtime_r(&t, &tmBuf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%Y-%m-%d");
    return oss.str();
}

json::Object serializeRecord(const MatchRecord& r) {
    json::Object o;
    o["ts"] = r.timestamp;
    o["gid"] = r.gameId;
    if (!r.gameName.empty()) o["gn"] = r.gameName;
    o["v"] = static_cast<int>(r.variant);
    o["s"] = r.seed;
    if (r.layoutSeed != 0u) o["ls"] = r.layoutSeed;
    o["o"] = static_cast<int>(r.outcome);
    o["m"] = r.moves;
    if (r.undos != 0u) o["u"] = r.undos;
    if (r.hints != 0u) o["h"] = r.hints;
    o["d"] = std::round(r.durationSec * 10.0f) / 10.0f;
    o["sc"] = r.score;
    if (r.flags != 0u) o["f"] = r.flags;
    return o;
}

bool deserializeRecord(const json::Value& v, MatchRecord& out) {
    if (!v.isObject()) return false;
    if (!v.contains("gid") || !v["gid"].isString()) return false;
    out = MatchRecord{};
    out.timestamp = static_cast<int64_t>(v["ts"].asDouble(0.0));
    out.gameId = v["gid"].asString();
    out.gameName = v.contains("gn") ? v["gn"].asString() : out.gameId;
    out.variant = static_cast<uint8_t>(std::clamp(v["v"].asInt(0), 0, 255));
    out.seed = v["s"].asUInt(0u);
    out.layoutSeed = v.contains("ls") ? v["ls"].asUInt(0u) : 0u;
    const int outcomeInt = std::clamp(v["o"].asInt(3), 1, 3);
    out.outcome = static_cast<MatchOutcome>(outcomeInt);
    out.moves = v["m"].asUInt(0u);
    out.undos = v.contains("u") ? v["u"].asUInt(0u) : 0u;
    out.hints = v.contains("h") ? v["h"].asUInt(0u) : 0u;
    out.durationSec = std::max(0.0f, v["d"].asFloat(0.0f));
    out.score = v["sc"].asInt(0);
    out.flags = v.contains("f") ? v["f"].asUInt(0u) : 0u;
    return !out.gameId.empty();
}

struct RecordDedupKey {
    int64_t ts;
    std::string gid;
    uint32_t seed;
    uint32_t moves;
    uint8_t outcome;

    bool operator<(const RecordDedupKey& o) const noexcept {
        if (ts != o.ts) return ts < o.ts;
        if (seed != o.seed) return seed < o.seed;
        if (moves != o.moves) return moves < o.moves;
        if (outcome != o.outcome) return outcome < o.outcome;
        return gid < o.gid;
    }
};

RecordDedupKey makeDedupKey(const MatchRecord& r) {
    return RecordDedupKey{r.timestamp, r.gameId, r.seed, r.moves, static_cast<uint8_t>(r.outcome)};
}

} // namespace

StatsManager::StatsManager()
    : sessionStartTimestamp_(currentUnixSeconds()) {}

StatsManager& StatsManager::instance() {
    static StatsManager sInstance;
    return sInstance;
}

std::string StatsManager::getStatsFilePath() const {
#if defined(_WIN32)
    const char* appData = std::getenv("APPDATA");
    if (appData && *appData) {
        std::filesystem::path p(appData);
        return (p / "SolEngine" / "stats_history.json").string();
    }
#elif !defined(__EMSCRIPTEN__)
    const char* home = std::getenv("HOME");
    if (home && *home) {
        std::filesystem::path p(home);
        return (p / ".config" / "solengine" / "stats_history.json").string();
    }
#endif
    return "stats_history.json";
}

void StatsManager::ensureLoaded() {
    if (!loaded_) {
        load();
    }
}

bool StatsManager::matchesQuery(const MatchRecord& rec, const StatsQueryOptions& opts) const noexcept {
    if (!opts.gameId.empty() && rec.gameId != opts.gameId) return false;
    if (opts.sessionOnly && rec.timestamp < sessionStartTimestamp_) return false;
    if (opts.puristOnly && rec.isAssisted()) return false;
    return true;
}

std::string StatsManager::exportJson() const {
    json::Object root;
    root["version"] = 1;
    root["exportedAt"] = currentUnixSeconds();

    json::Array arr;
    arr.reserve(history_.size());
    for (const auto& rec : history_) {
        arr.push_back(serializeRecord(rec));
    }
    root["records"] = std::move(arr);
    return json::stringify(json::Value{std::move(root)});
}

bool StatsManager::importJson(const std::string& jsonStr, bool merge) {
    if (jsonStr.empty()) return false;
    try {
        json::Value root = json::parse(jsonStr);
        if (!root.isObject() || !root.contains("records") || !root["records"].isArray()) {
            return false;
        }

        std::vector<MatchRecord> parsed;
        const auto& arr = root["records"].asArray();
        parsed.reserve(arr.size());
        for (const auto& item : arr) {
            MatchRecord rec;
            if (deserializeRecord(item, rec)) {
                parsed.push_back(std::move(rec));
            }
        }

        if (!merge) {
            history_ = std::move(parsed);
        } else {
            std::set<RecordDedupKey> seen;
            for (const auto& existing : history_) {
                seen.insert(makeDedupKey(existing));
            }
            for (auto& rec : parsed) {
                auto key = makeDedupKey(rec);
                if (seen.insert(key).second) {
                    history_.push_back(std::move(rec));
                }
            }
        }

        std::stable_sort(history_.begin(), history_.end(), [](const MatchRecord& a, const MatchRecord& b) {
            return a.timestamp < b.timestamp;
        });

        ++revision_;
        return true;
    } catch (const std::exception& e) {
        std::cerr << "[SolEngine] Failed to parse stats JSON: " << e.what() << "\n";
        return false;
    }
}

bool StatsManager::load() {
    loaded_ = true;

#if defined(__EMSCRIPTEN__)
    // Kick off async IndexedDB hydration (falls back to localStorage if IDB is unavailable).
    MAIN_THREAD_EM_ASM({
        (function() {
            var deliver = function(str) {
                if (!str || typeof Module === 'undefined' || !Module.ccall) return;
                try {
                    Module.ccall('solengine_on_web_stats_loaded', null, ['string'], [str]);
                } catch (err) {
                    console.error('[SolEngine] Stats hydration callback failed:', err);
                }
            };
            var fallbackLS = function() {
                try {
                    var ls = localStorage.getItem('solengine_stats_v1');
                    if (ls) deliver(ls);
                } catch (_) {}
            };
            if (typeof indexedDB === 'undefined') {
                fallbackLS();
                return;
            }
            try {
                var req = indexedDB.open('solengine_stats_db', 1);
                req.onupgradeneeded = function(ev) {
                    var db = ev.target.result;
                    if (!db.objectStoreNames.contains('kv')) {
                        db.createObjectStore('kv');
                    }
                };
                req.onsuccess = function(ev) {
                    var db = ev.target.result;
                    try {
                        var tx = db.transaction('kv', 'readonly');
                        var getReq = tx.objectStore('kv').get('history_json');
                        getReq.onsuccess = function() {
                            if (typeof getReq.result === 'string' && getReq.result.length > 0) {
                                deliver(getReq.result);
                            } else {
                                fallbackLS();
                            }
                        };
                        getReq.onerror = fallbackLS;
                    } catch (_) {
                        fallbackLS();
                    }
                };
                req.onerror = fallbackLS;
            } catch (_) {
                fallbackLS();
            }
        })();
    });
    return true;
#else
    const std::string path = getStatsFilePath();
    std::string content;
    try {
        std::ifstream ifs(path);
        if (ifs.is_open()) {
            std::stringstream ss;
            ss << ifs.rdbuf();
            content = ss.str();
        }
    } catch (...) {}

    if (content.empty()) return false;
    return importJson(content, false);
#endif
}

bool StatsManager::save() {
    const std::string jsonStr = exportJson();

#if defined(__EMSCRIPTEN__)
    MAIN_THREAD_EM_ASM({
        (function(payload) {
            // Request persistent storage once so PWA/browser doesn't evict lifetime stats
            if (!window.__solStatsPersistRequested && navigator.storage && navigator.storage.persist) {
                window.__solStatsPersistRequested = true;
                try { navigator.storage.persist().catch(function() {}); } catch (_) {}
            }
            var fallbackLS = function() {
                try { localStorage.setItem('solengine_stats_v1', payload); } catch (_) {}
            };
            if (typeof indexedDB === 'undefined') {
                fallbackLS();
                return;
            }
            try {
                var req = indexedDB.open('solengine_stats_db', 1);
                req.onupgradeneeded = function(ev) {
                    var db = ev.target.result;
                    if (!db.objectStoreNames.contains('kv')) {
                        db.createObjectStore('kv');
                    }
                };
                req.onsuccess = function(ev) {
                    var db = ev.target.result;
                    try {
                        var tx = db.transaction('kv', 'readwrite');
                        tx.objectStore('kv').put(payload, 'history_json');
                        tx.onerror = fallbackLS;
                    } catch (_) {
                        fallbackLS();
                    }
                };
                req.onerror = fallbackLS;
            } catch (_) {
                fallbackLS();
            }
        })(UTF8ToString($0));
    }, jsonStr.c_str());
    return true;
#else
    const std::string path = getStatsFilePath();
    try {
        std::filesystem::path p(path);
        if (p.has_parent_path()) {
            std::filesystem::create_directories(p.parent_path());
        }
        std::ofstream ofs(path, std::ios::trunc);
        if (ofs.is_open()) {
            ofs << jsonStr;
            return true;
        }
    } catch (const std::exception& e) {
        std::cerr << "[SolEngine] Failed to write stats to " << path << ": " << e.what() << "\n";
    }
    return false;
#endif
}

void StatsManager::onWebStorageLoaded(const std::string& jsonStr) {
    if (jsonStr.empty()) return;
    // Merge with any records played before async IndexedDB hydration returned.
    importJson(jsonStr, true);
}

void StatsManager::recordMatch(MatchRecord rec) {
    ensureLoaded();
    if (rec.gameId.empty()) return;
    if (rec.timestamp <= 0) {
        rec.timestamp = currentUnixSeconds();
    }
    if (rec.gameName.empty()) {
        rec.gameName = rec.gameId;
    }
    if (rec.undos > 0u) rec.flags |= StatsFlag_UsedUndo;
    if (rec.hints > 0u) rec.flags |= StatsFlag_UsedHint;

    history_.push_back(std::move(rec));
    ++revision_;
    save();
}

GameStatsSummary StatsManager::computeSummary(const StatsQueryOptions& opts) const {
    GameStatsSummary s;
    s.gameId = opts.gameId;
    s.gameName = opts.gameId.empty() ? "All Games" : opts.gameId;

    double sumWinTime = 0.0;
    double sumWinMoves = 0.0;
    double sumScore = 0.0;
    int32_t curWinStreak = 0;
    int32_t curLossStreak = 0;

    std::vector<bool> winSeries;
    for (const auto& rec : history_) {
        if (!matchesQuery(rec, opts)) continue;

        if (!opts.gameId.empty() && !rec.gameName.empty()) {
            s.gameName = rec.gameName;
        }

        ++s.played;
        s.totalTimeSec += rec.durationSec;
        s.totalMoves += rec.moves;
        s.lastPlayedTimestamp = std::max(s.lastPlayedTimestamp, rec.timestamp);

        if (!s.hasScore || rec.score > s.bestScore) {
            s.bestScore = rec.score;
            s.hasScore = true;
        }
        sumScore += static_cast<double>(rec.score);

        if (!rec.isAssisted()) ++s.purePlayed;
        if (rec.isSolvableDeal()) ++s.solvablePlayed;
        else ++s.randomPlayed;

        if (rec.outcome == MatchOutcome::Won) {
            ++s.won;
            if (!rec.isAssisted()) ++s.pureWon;
            if (rec.isSolvableDeal()) ++s.solvableWon;
            else ++s.randomWon;

            if (s.bestWinTimeSec <= 0.0f || (rec.durationSec > 0.0f && rec.durationSec < s.bestWinTimeSec)) {
                s.bestWinTimeSec = rec.durationSec;
            }
            sumWinTime += static_cast<double>(rec.durationSec);

            if (s.fewestWinMoves == 0u || (rec.moves > 0u && rec.moves < s.fewestWinMoves)) {
                s.fewestWinMoves = rec.moves;
            }
            sumWinMoves += static_cast<double>(rec.moves);

            ++curWinStreak;
            curLossStreak = 0;
            s.currentStreak = curWinStreak;
            s.bestWinStreak = std::max(s.bestWinStreak, static_cast<uint32_t>(curWinStreak));
            winSeries.push_back(true);
        } else {
            if (rec.outcome == MatchOutcome::Lost) ++s.lost;
            else ++s.abandoned;

            ++curLossStreak;
            curWinStreak = 0;
            s.currentStreak = -curLossStreak;
            s.worstLossStreak = std::max(s.worstLossStreak, static_cast<uint32_t>(curLossStreak));
            winSeries.push_back(false);
        }
    }

    if (s.won > 0u) {
        s.avgWinTimeSec = static_cast<float>(sumWinTime / static_cast<double>(s.won));
        s.avgWinMoves = static_cast<float>(sumWinMoves / static_cast<double>(s.won));
    }
    if (s.played > 0u) {
        s.avgScore = static_cast<float>(sumScore / static_cast<double>(s.played));
    }

    // Build compact 24-point rolling win-rate sparkline (cumulative over sequence)
    if (!winSeries.empty()) {
        const size_t n = winSeries.size();
        const size_t samples = std::min<size_t>(n, 24u);
        s.recentWinRateSparkline.reserve(samples);
        uint32_t cumWins = 0u;
        size_t nextSample = 0u;
        for (size_t i = 0; i < n; ++i) {
            if (winSeries[i]) ++cumWins;
            const size_t targetIdx = (samples == 1u)
                ? (n - 1u)
                : ((nextSample * (n - 1u)) / (samples - 1u));
            if (i == targetIdx) {
                s.recentWinRateSparkline.push_back(
                    100.0f * static_cast<float>(cumWins) / static_cast<float>(i + 1u)
                );
                ++nextSample;
            }
        }
    }

    return s;
}

std::vector<MatchRecord> StatsManager::queryHistory(const StatsQueryOptions& opts, bool newestFirst) const {
    std::vector<MatchRecord> out;
    for (const auto& rec : history_) {
        if (matchesQuery(rec, opts)) {
            out.push_back(rec);
        }
    }
    if (newestFirst) {
        std::reverse(out.begin(), out.end());
    }
    return out;
}

std::vector<MatchRecord> StatsManager::queryTopFastestWins(const StatsQueryOptions& opts, size_t limit) const {
    std::vector<MatchRecord> wins;
    for (const auto& rec : history_) {
        if (rec.isWin() && rec.durationSec > 0.0f && matchesQuery(rec, opts)) {
            wins.push_back(rec);
        }
    }
    std::stable_sort(wins.begin(), wins.end(), [](const MatchRecord& a, const MatchRecord& b) {
        return a.durationSec < b.durationSec;
    });
    if (wins.size() > limit) wins.resize(limit);
    return wins;
}

std::vector<MatchRecord> StatsManager::queryTopFewestMoves(const StatsQueryOptions& opts, size_t limit) const {
    std::vector<MatchRecord> wins;
    for (const auto& rec : history_) {
        if (rec.isWin() && rec.moves > 0u && matchesQuery(rec, opts)) {
            wins.push_back(rec);
        }
    }
    std::stable_sort(wins.begin(), wins.end(), [](const MatchRecord& a, const MatchRecord& b) {
        if (a.moves != b.moves) return a.moves < b.moves;
        return a.durationSec < b.durationSec;
    });
    if (wins.size() > limit) wins.resize(limit);
    return wins;
}

std::vector<MatchRecord> StatsManager::queryTopScores(const StatsQueryOptions& opts, size_t limit) const {
    std::vector<MatchRecord> rows;
    for (const auto& rec : history_) {
        if (matchesQuery(rec, opts)) {
            rows.push_back(rec);
        }
    }
    std::stable_sort(rows.begin(), rows.end(), [](const MatchRecord& a, const MatchRecord& b) {
        if (a.score != b.score) return a.score > b.score;
        return a.durationSec < b.durationSec;
    });
    if (rows.size() > limit) rows.resize(limit);
    return rows;
}

std::vector<std::pair<std::string, std::string>> StatsManager::listPlayedGames(bool sessionOnly) const {
    struct Entry {
        std::string name;
        uint32_t count{0u};
    };
    std::map<std::string, Entry> counts;
    for (const auto& rec : history_) {
        if (sessionOnly && rec.timestamp < sessionStartTimestamp_) continue;
        auto& e = counts[rec.gameId];
        ++e.count;
        if (!rec.gameName.empty()) e.name = rec.gameName;
        else if (e.name.empty()) e.name = rec.gameId;
    }

    std::vector<std::pair<std::string, Entry>> sorted(counts.begin(), counts.end());
    std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) {
        if (a.second.count != b.second.count) return a.second.count > b.second.count;
        return a.second.name < b.second.name;
    });

    std::vector<std::pair<std::string, std::string>> out;
    out.reserve(sorted.size());
    for (const auto& [gid, e] : sorted) {
        out.emplace_back(gid, e.name);
    }
    return out;
}

bool StatsManager::triggerExport(std::string* outMessage) const {
    const std::string jsonStr = exportJson();
    const std::string filename = "solengine_stats_" + formatDateStamp(currentUnixSeconds()) + ".json";

#if defined(__EMSCRIPTEN__)
    MAIN_THREAD_EM_ASM({
        try {
            var data = UTF8ToString($0);
            var fname = UTF8ToString($1);
            var blob = new Blob([data], { type: 'application/json' });
            var url = URL.createObjectURL(blob);
            var a = document.createElement('a');
            a.href = url;
            a.download = fname;
            document.body.appendChild(a);
            a.click();
            document.body.removeChild(a);
            setTimeout(function() { URL.revokeObjectURL(url); }, 1000);
        } catch (err) {
            console.error('[SolEngine] Stats export failed:', err);
        }
    }, jsonStr.c_str(), filename.c_str());
    if (outMessage) *outMessage = "Downloaded " + filename;
    return true;
#else
    try {
        std::filesystem::path basePath(getStatsFilePath());
        std::filesystem::path exportPath = basePath.has_parent_path()
            ? (basePath.parent_path() / filename)
            : std::filesystem::path(filename);
        if (exportPath.has_parent_path()) {
            std::filesystem::create_directories(exportPath.parent_path());
        }
        std::ofstream ofs(exportPath, std::ios::trunc);
        if (ofs.is_open()) {
            ofs << jsonStr;
            if (outMessage) *outMessage = "Exported: " + exportPath.filename().string();
            return true;
        }
    } catch (...) {}
    if (outMessage) *outMessage = "Export failed";
    return false;
#endif
}

void StatsManager::triggerWebImport() {
#if defined(__EMSCRIPTEN__)
    MAIN_THREAD_EM_ASM({
        try {
            var input = document.createElement('input');
            input.type = 'file';
            input.accept = '.json,application/json';
            input.onchange = function(ev) {
                var file = ev.target && ev.target.files && ev.target.files[0];
                if (!file) return;
                var reader = new FileReader();
                reader.onload = function() {
                    if (typeof reader.result === 'string' && typeof Module !== 'undefined' && Module.ccall) {
                        Module.ccall('solengine_import_stats_json', 'boolean', ['string'], [reader.result]);
                    }
                };
                reader.readAsText(file);
            };
            input.click();
        } catch (err) {
            console.error('[SolEngine] Stats import failed:', err);
        }
    });
#endif
}

void StatsManager::clearGameStats(const std::string& gameId) {
    ensureLoaded();
    if (gameId.empty()) {
        clearAllStats();
        return;
    }
    const size_t before = history_.size();
    history_.erase(
        std::remove_if(history_.begin(), history_.end(), [&](const MatchRecord& r) {
            return r.gameId == gameId;
        }),
        history_.end()
    );
    if (history_.size() != before) {
        ++revision_;
        save();
    }
}

void StatsManager::clearAllStats() {
    ensureLoaded();
    if (!history_.empty()) {
        history_.clear();
        ++revision_;
        save();
    }
}

} // namespace solengine

#if defined(__EMSCRIPTEN__)
extern "C" {

EMSCRIPTEN_KEEPALIVE
void solengine_on_web_stats_loaded(const char* jsonStr) {
    if (jsonStr && *jsonStr) {
        solengine::StatsManager::instance().onWebStorageLoaded(jsonStr);
    }
}

EMSCRIPTEN_KEEPALIVE
bool solengine_import_stats_json(const char* jsonStr) {
    if (!jsonStr || !*jsonStr) return false;
    auto& mgr = solengine::StatsManager::instance();
    if (mgr.importJson(jsonStr, true)) {
        mgr.save();
        return true;
    }
    return false;
}

} // extern "C"
#endif

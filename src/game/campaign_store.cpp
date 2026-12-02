#include "solengine/campaign_store.hpp"
#include "solengine/json_parser.hpp"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

namespace solengine {

namespace {

std::string toLowerKey(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return s;
}

json::Object serializeKV(const CampaignKV& kv) {
    json::Object obj;
    if (!kv.intStats.empty()) {
        json::Object ints;
        for (const auto& [k, v] : kv.intStats) {
            ints[k] = static_cast<int>(v);
        }
        obj["ints"] = std::move(ints);
    }
    if (!kv.strStats.empty()) {
        json::Object strs;
        for (const auto& [k, v] : kv.strStats) {
            strs[k] = v;
        }
        obj["strs"] = std::move(strs);
    }
    return obj;
}

void deserializeKV(const json::Value& val, CampaignKV& out) {
    out.clear();
    if (!val.isObject()) return;
    if (val.contains("ints") && val["ints"].isObject()) {
        for (const auto& [k, v] : val["ints"].asObject()) {
            out.intStats[k] = static_cast<int32_t>(v.asInt(0));
        }
    }
    if (val.contains("strs") && val["strs"].isObject()) {
        for (const auto& [k, v] : val["strs"].asObject()) {
            if (v.isString()) {
                out.strStats[k] = v.asString();
            }
        }
    }
}

} // namespace

CampaignStore& CampaignStore::instance() {
    static CampaignStore sInstance;
    return sInstance;
}

std::string CampaignStore::resolveNamespace(const std::string& seriesId,
                                            const std::string& gameId) {
    if (!seriesId.empty()) return toLowerKey(seriesId);
    if (!gameId.empty()) return toLowerKey(gameId);
    return "default";
}

std::string CampaignStore::getStoreFilePath() const {
#if defined(_WIN32)
    const char* appData = std::getenv("APPDATA");
    if (appData && *appData) {
        std::filesystem::path p(appData);
        return (p / "SolEngine" / "campaign_progress.json").string();
    }
#elif !defined(__EMSCRIPTEN__)
    const char* home = std::getenv("HOME");
    if (home && *home) {
        std::filesystem::path p(home);
        return (p / ".config" / "solengine" / "campaign_progress.json").string();
    }
#endif
    return "campaign_progress.json";
}

void CampaignStore::ensureLoaded() {
    if (!loaded_) {
        load();
    }
}

int32_t CampaignStore::getSeriesInt(const std::string& ns, const std::string& key, int32_t fallback) {
    ensureLoaded();
    auto it = namespaces_.find(ns);
    if (it == namespaces_.end()) return fallback;
    return it->second.series.getInt(key, fallback);
}

void CampaignStore::setSeriesInt(const std::string& ns, const std::string& key, int32_t value) {
    ensureLoaded();
    namespaces_[ns].series.setInt(key, value);
    save();
}

std::string CampaignStore::getSeriesStr(const std::string& ns, const std::string& key, const std::string& fallback) {
    ensureLoaded();
    auto it = namespaces_.find(ns);
    if (it == namespaces_.end()) return fallback;
    return it->second.series.getStr(key, fallback);
}

void CampaignStore::setSeriesStr(const std::string& ns, const std::string& key, const std::string& value) {
    ensureLoaded();
    namespaces_[ns].series.setStr(key, value);
    save();
}

void CampaignStore::clearSeries(const std::string& ns) {
    ensureLoaded();
    auto it = namespaces_.find(ns);
    if (it != namespaces_.end()) {
        it->second.series.clear();
        save();
    }
}

int32_t CampaignStore::getRunInt(const std::string& ns, const std::string& key, int32_t fallback) {
    ensureLoaded();
    auto it = namespaces_.find(ns);
    if (it == namespaces_.end()) return fallback;
    return it->second.run.getInt(key, fallback);
}

void CampaignStore::setRunInt(const std::string& ns, const std::string& key, int32_t value) {
    ensureLoaded();
    namespaces_[ns].run.setInt(key, value);
    save();
}

std::string CampaignStore::getRunStr(const std::string& ns, const std::string& key, const std::string& fallback) {
    ensureLoaded();
    auto it = namespaces_.find(ns);
    if (it == namespaces_.end()) return fallback;
    return it->second.run.getStr(key, fallback);
}

void CampaignStore::setRunStr(const std::string& ns, const std::string& key, const std::string& value) {
    ensureLoaded();
    namespaces_[ns].run.setStr(key, value);
    save();
}

void CampaignStore::clearRun(const std::string& ns) {
    ensureLoaded();
    auto it = namespaces_.find(ns);
    if (it != namespaces_.end()) {
        it->second.run.clear();
        it->second.runRoomSnapshot.clear();
        it->second.hasRoomSnapshot = false;
        save();
    }
}

void CampaignStore::snapshotRunForRoom(const std::string& ns) {
    ensureLoaded();
    auto& entry = namespaces_[ns];
    entry.runRoomSnapshot = entry.run;
    entry.hasRoomSnapshot = true;
    save();
}

bool CampaignStore::restoreRunRoomSnapshot(const std::string& ns) {
    ensureLoaded();
    auto it = namespaces_.find(ns);
    if (it == namespaces_.end() || !it->second.hasRoomSnapshot) return false;
    it->second.run = it->second.runRoomSnapshot;
    save();
    return true;
}

bool CampaignStore::save() {
    json::Object root;
    root["version"] = 1;

    json::Object nsMap;
    for (const auto& [ns, data] : namespaces_) {
        if (data.series.empty() && data.run.empty() && !data.hasRoomSnapshot) continue;
        json::Object entryObj;
        if (!data.series.empty()) {
            entryObj["series"] = serializeKV(data.series);
        }
        if (!data.run.empty()) {
            entryObj["run"] = serializeKV(data.run);
        }
        if (data.hasRoomSnapshot) {
            entryObj["runRoomSnapshot"] = serializeKV(data.runRoomSnapshot);
            entryObj["hasRoomSnapshot"] = true;
        }
        nsMap[ns] = std::move(entryObj);
    }
    root["namespaces"] = std::move(nsMap);

    const std::string jsonStr = json::stringify(json::Value{root});

#if defined(__EMSCRIPTEN__)
    MAIN_THREAD_EM_ASM({
        try {
            localStorage.setItem("solengine_campaign", UTF8ToString($0));
        } catch (e) {
            console.error("Failed to save campaign store to localStorage:", e);
        }
    }, jsonStr.c_str());
    return true;
#else
    const std::string path = getStoreFilePath();
    try {
        std::filesystem::path p(path);
        if (p.has_parent_path()) {
            std::filesystem::create_directories(p.parent_path());
        }
        std::ofstream ofs(path);
        if (ofs.is_open()) {
            ofs << jsonStr;
            return true;
        }
    } catch (const std::exception& e) {
        std::cerr << "[SolEngine] Failed to write campaign store to " << path << ": " << e.what() << "\n";
    }
    return false;
#endif
}

bool CampaignStore::load() {
    loaded_ = true;
    namespaces_.clear();

    std::string content;
#if defined(__EMSCRIPTEN__)
    char* jsVal = reinterpret_cast<char*>(MAIN_THREAD_EM_ASM_PTR({
        try {
            var s = localStorage.getItem("solengine_campaign");
            if (!s) return 0;
            var len = lengthBytesUTF8(s) + 1;
            var buf = _malloc(len);
            stringToUTF8(s, buf, len);
            return buf;
        } catch (e) {
            return 0;
        }
    }));
    if (jsVal) {
        content = jsVal;
        free(jsVal);
    }
#else
    const std::string path = getStoreFilePath();
    try {
        std::ifstream ifs(path);
        if (ifs.is_open()) {
            std::stringstream ss;
            ss << ifs.rdbuf();
            content = ss.str();
        }
    } catch (...) {}
#endif

    if (content.empty()) return false;

    try {
        json::Value root = json::parse(content);
        if (!root.isObject() || !root.contains("namespaces") || !root["namespaces"].isObject()) {
            return false;
        }
        for (const auto& [ns, entryVal] : root["namespaces"].asObject()) {
            if (!entryVal.isObject()) continue;
            CampaignNamespace entry{};
            if (entryVal.contains("series")) {
                deserializeKV(entryVal["series"], entry.series);
            }
            if (entryVal.contains("run")) {
                deserializeKV(entryVal["run"], entry.run);
            }
            if (entryVal.contains("runRoomSnapshot")) {
                deserializeKV(entryVal["runRoomSnapshot"], entry.runRoomSnapshot);
                entry.hasRoomSnapshot = entryVal.contains("hasRoomSnapshot")
                    ? entryVal["hasRoomSnapshot"].asBool(true)
                    : true;
            }
            namespaces_[ns] = std::move(entry);
        }
        return true;
    } catch (const std::exception& e) {
        std::cerr << "[SolEngine] Failed to parse campaign store: " << e.what() << "\n";
        return false;
    }
}

} // namespace solengine

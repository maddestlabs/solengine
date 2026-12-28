#ifndef SOLENGINE_CAMPAIGN_STORE_HPP
#define SOLENGINE_CAMPAIGN_STORE_HPP

#include <cstdint>
#include <string>
#include <unordered_map>

namespace solengine {

struct CampaignKV {
    std::unordered_map<std::string, int32_t> intStats;
    std::unordered_map<std::string, std::string> strStats;

    [[nodiscard]] int32_t getInt(const std::string& key, int32_t fallback = 0) const noexcept {
        auto it = intStats.find(key);
        return it != intStats.end() ? it->second : fallback;
    }

    void setInt(const std::string& key, int32_t value) {
        intStats[key] = value;
    }

    [[nodiscard]] std::string getStr(const std::string& key, const std::string& fallback = "") const {
        auto it = strStats.find(key);
        return it != strStats.end() ? it->second : fallback;
    }

    void setStr(const std::string& key, const std::string& value) {
        strStats[key] = value;
    }

    void clear() noexcept {
        intStats.clear();
        strStats.clear();
    }

    [[nodiscard]] bool empty() const noexcept {
        return intStats.empty() && strStats.empty();
    }
};

struct CampaignNamespace {
    CampaignKV series;
    CampaignKV run;
    CampaignKV runRoomSnapshot;
    bool hasRoomSnapshot{false};
};

/**
 * Persistent key-value storage for EatScript game series and multi-room dungeon campaigns.
 *
 * Each namespace (keyed by series_id when part of a series, or game_id when standalone)
 * maintains two distinct scopes:
 *   - Series / Meta scope: permanent progression across runs (unlocks, best floor, currency).
 *   - Run scope: active multi-room run state (current room, carried stock/score, relics),
 *     with room-entry snapshots so restarting a room cleanly reverts mid-room changes.
 */
class CampaignStore {
public:
    static CampaignStore& instance();

    [[nodiscard]] static std::string resolveNamespace(const std::string& seriesId,
                                                      const std::string& gameId);

    // Series / Meta scope (persists permanently across runs and app restarts)
    [[nodiscard]] int32_t getSeriesInt(const std::string& ns, const std::string& key, int32_t fallback = 0);
    void setSeriesInt(const std::string& ns, const std::string& key, int32_t value);
    [[nodiscard]] std::string getSeriesStr(const std::string& ns, const std::string& key, const std::string& fallback = "");
    void setSeriesStr(const std::string& ns, const std::string& key, const std::string& value);
    void clearSeries(const std::string& ns);

    // Active Run scope (persists across rooms in a run; cleared on New Run)
    [[nodiscard]] int32_t getRunInt(const std::string& ns, const std::string& key, int32_t fallback = 0);
    void setRunInt(const std::string& ns, const std::string& key, int32_t value);
    [[nodiscard]] std::string getRunStr(const std::string& ns, const std::string& key, const std::string& fallback = "");
    void setRunStr(const std::string& ns, const std::string& key, const std::string& value);
    void clearRun(const std::string& ns);

    // Room-entry snapshot helpers for clean Restart Room behavior
    void snapshotRunForRoom(const std::string& ns);
    bool restoreRunRoomSnapshot(const std::string& ns);

    bool load();
    bool save();

    [[nodiscard]] std::string getStoreFilePath() const;

private:
    CampaignStore() = default;
    void ensureLoaded();

    bool loaded_{false};
    std::unordered_map<std::string, CampaignNamespace> namespaces_;
};

} // namespace solengine

#endif // SOLENGINE_CAMPAIGN_STORE_HPP

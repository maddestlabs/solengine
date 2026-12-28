#ifndef SOLENGINE_STATS_MANAGER_HPP
#define SOLENGINE_STATS_MANAGER_HPP

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace solengine {

enum class MatchOutcome : uint8_t {
    Won       = 1,
    Lost      = 2,
    Abandoned = 3
};

enum StatsFlags : uint32_t {
    StatsFlag_None         = 0u,
    StatsFlag_SolvableDeal = 1u << 0,
    StatsFlag_UsedUndo     = 1u << 1,
    StatsFlag_UsedHint     = 1u << 2,
    StatsFlag_UsedAutoPlay = 1u << 3,
    StatsFlag_CustomSeed   = 1u << 4
};

struct MatchRecord {
    int64_t timestamp{0};
    std::string gameId;
    std::string gameName;
    uint8_t variant{0};
    uint32_t seed{0u};
    uint32_t layoutSeed{0u};
    MatchOutcome outcome{MatchOutcome::Abandoned};
    uint32_t moves{0u};
    uint32_t undos{0u};
    uint32_t hints{0u};
    float durationSec{0.0f};
    int32_t score{0};
    uint32_t flags{StatsFlag_None};

    [[nodiscard]] bool isWin() const noexcept { return outcome == MatchOutcome::Won; }
    [[nodiscard]] bool isAssisted() const noexcept {
        return (flags & (StatsFlag_UsedUndo | StatsFlag_UsedHint | StatsFlag_UsedAutoPlay)) != 0u;
    }
    [[nodiscard]] bool isSolvableDeal() const noexcept {
        return (flags & StatsFlag_SolvableDeal) != 0u;
    }
};

struct GameStatsSummary {
    std::string gameId;
    std::string gameName;
    uint32_t played{0u};
    uint32_t won{0u};
    uint32_t lost{0u};
    uint32_t abandoned{0u};
    uint32_t purePlayed{0u};
    uint32_t pureWon{0u};
    uint32_t solvablePlayed{0u};
    uint32_t solvableWon{0u};
    uint32_t randomPlayed{0u};
    uint32_t randomWon{0u};
    int32_t currentStreak{0};     // >0 = win streak, <0 = loss/abandon streak
    uint32_t bestWinStreak{0u};
    uint32_t worstLossStreak{0u};
    float bestWinTimeSec{0.0f};
    float avgWinTimeSec{0.0f};
    float totalTimeSec{0.0f};
    uint32_t fewestWinMoves{0u};
    float avgWinMoves{0.0f};
    uint64_t totalMoves{0u};
    int32_t bestScore{0};
    bool hasScore{false};
    float avgScore{0.0f};
    int64_t lastPlayedTimestamp{0};
    std::vector<float> recentWinRateSparkline; // 0..100 values

    [[nodiscard]] float winRate() const noexcept {
        return played > 0u ? (100.0f * static_cast<float>(won) / static_cast<float>(played)) : 0.0f;
    }
    [[nodiscard]] float pureWinRate() const noexcept {
        return purePlayed > 0u ? (100.0f * static_cast<float>(pureWon) / static_cast<float>(purePlayed)) : 0.0f;
    }
    [[nodiscard]] float solvableWinRate() const noexcept {
        return solvablePlayed > 0u ? (100.0f * static_cast<float>(solvableWon) / static_cast<float>(solvablePlayed)) : 0.0f;
    }
    [[nodiscard]] float randomWinRate() const noexcept {
        return randomPlayed > 0u ? (100.0f * static_cast<float>(randomWon) / static_cast<float>(randomPlayed)) : 0.0f;
    }
};

struct StatsQueryOptions {
    std::string gameId; // empty = All Games
    bool sessionOnly{false};
    bool puristOnly{false};
};

class StatsManager {
public:
    static StatsManager& instance();

    void ensureLoaded();
    bool load();
    bool save();

    void recordMatch(MatchRecord rec);

    [[nodiscard]] GameStatsSummary computeSummary(const StatsQueryOptions& opts) const;
    [[nodiscard]] std::vector<MatchRecord> queryHistory(const StatsQueryOptions& opts, bool newestFirst = true) const;
    [[nodiscard]] std::vector<MatchRecord> queryTopFastestWins(const StatsQueryOptions& opts, size_t limit = 10) const;
    [[nodiscard]] std::vector<MatchRecord> queryTopFewestMoves(const StatsQueryOptions& opts, size_t limit = 10) const;
    [[nodiscard]] std::vector<MatchRecord> queryTopScores(const StatsQueryOptions& opts, size_t limit = 10) const;

    /// Returns (gameId, displayName) sorted by play count descending.
    [[nodiscard]] std::vector<std::pair<std::string, std::string>> listPlayedGames(bool sessionOnly = false) const;

    [[nodiscard]] std::string exportJson() const;
    bool importJson(const std::string& jsonStr, bool merge = true);

    /// Triggers a portable backup export (Web: browser download; Native: writes backup JSON beside stats file).
    bool triggerExport(std::string* outMessage = nullptr) const;
    /// On Web: opens browser file picker to import a stats JSON file.
    void triggerWebImport();

    void clearGameStats(const std::string& gameId);
    void clearAllStats();

    /// Called by Emscripten IndexedDB async loader once hydration completes.
    void onWebStorageLoaded(const std::string& jsonStr);

    [[nodiscard]] uint64_t revision() const noexcept { return revision_; }
    [[nodiscard]] size_t totalRecordCount() const noexcept { return history_.size(); }
    [[nodiscard]] std::string getStatsFilePath() const;

private:
    StatsManager();
    [[nodiscard]] bool matchesQuery(const MatchRecord& rec, const StatsQueryOptions& opts) const noexcept;

    bool loaded_{false};
    int64_t sessionStartTimestamp_{0};
    uint64_t revision_{1u};
    std::vector<MatchRecord> history_;
};

} // namespace solengine

#endif // SOLENGINE_STATS_MANAGER_HPP

#ifndef SOLENGINE_STATS_DIALOG_HPP
#define SOLENGINE_STATS_DIALOG_HPP

#include "eatsbits/ui/batch_renderer_2d.hpp"
#include "solengine/stats_manager.hpp"
#include "solengine/ui/kinetic_scroller.hpp"
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace solengine {

class AudioFoleyEngine;
struct ThemePalette;

class StatsDialog {
public:
    enum class Tab : uint8_t {
        Overview = 0,
        Graphs   = 1,
        Records  = 2,
        History  = 3
    };

    enum class GraphMetric : uint8_t {
        WinRate = 0,
        Moves   = 1,
        Time    = 2,
        Score   = 3
    };

    enum class RecordBoard : uint8_t {
        FastestWins = 0,
        FewestMoves = 1,
        HighScore   = 2
    };

    StatsDialog() = default;
    ~StatsDialog() = default;

    void open(const std::string& currentGameId, const std::string& currentGameName);
    void close() noexcept { isOpen_ = false; }
    void update(float dt) noexcept;
    [[nodiscard]] bool isOpen() const noexcept { return isOpen_; }
    [[nodiscard]] bool isVisible() const noexcept { return isOpen_ || openAnim_ > 0.001f; }

    void render(
        eatsbits::ui::BatchRenderer2D& r,
        float screenW,
        float screenH,
        float mouseX,
        float mouseY,
        const ThemePalette& pal,
        float timeSec
    );

    bool handleMouseButton(
        int button,
        int action,
        float mouseX,
        float mouseY,
        AudioFoleyEngine& foley
    );

    bool handleMouseMove(float mouseX, float mouseY);
    bool handleScroll(float yoffset);
    bool handleKey(int key, int action, int mods, AudioFoleyEngine& foley);

    std::function<void(uint32_t seed, uint32_t layoutSeed, const std::string& gameId)> onReplaySeed;

private:
    struct Rect {
        float x{0.0f}, y{0.0f}, w{0.0f}, h{0.0f};
        [[nodiscard]] bool contains(float px, float py) const noexcept {
            return w > 0.0f && h > 0.0f && px >= x && px <= x + w && py >= y && py <= y + h;
        }
    };

    struct RowPlayHit {
        Rect rect;
        uint32_t seed{0u};
        uint32_t layoutSeed{0u};
        std::string gameId;
    };

    void rebuildScopeList();
    void ensureCacheValid();
    void invalidateCache() noexcept { cacheRevision_ = 0u; }

    void renderOverviewTab(eatsbits::ui::BatchRenderer2D& r, float x, float y, float w, float h, float mouseX, float mouseY);
    void renderGraphsTab(eatsbits::ui::BatchRenderer2D& r, float x, float y, float w, float h, float mouseX, float mouseY);
    void renderRecordsTab(eatsbits::ui::BatchRenderer2D& r, float x, float y, float w, float h, float mouseX, float mouseY);
    void renderHistoryTab(eatsbits::ui::BatchRenderer2D& r, float x, float y, float w, float h, float mouseX, float mouseY);

    bool isOpen_{false};
    float openAnim_{0.0f};
    Tab activeTab_{Tab::Overview};
    GraphMetric graphMetric_{GraphMetric::WinRate};
    RecordBoard recordBoard_{RecordBoard::FastestWins};

    bool sessionOnly_{false};
    bool puristOnly_{false};

    // Scope selector entries: index 0 = Current Game, index 1 = All Games, 2+ = other played games
    std::string currentGameId_;
    std::string currentGameName_;
    std::vector<std::pair<std::string, std::string>> scopes_;
    size_t scopeIndex_{0u};

    // Cached query results
    uint64_t cacheRevision_{0u};
    GameStatsSummary cachedSummary_;
    std::vector<MatchRecord> cachedHistory_;
    std::vector<MatchRecord> cachedRecords_;
    std::vector<float> cachedGraphValues_;
    std::vector<float> cachedGraphMA_;
    std::vector<float> cachedHistValues_;

    // Scroll & feedback state
    KineticScroller listScroller_{};
    float statusToastTimer_{0.0f};
    std::string statusToastText_;

    // Layout & hit regions updated during render()
    Rect dialogRect_{};
    Rect closeBtnRect_{};
    Rect scopePrevRect_{};
    Rect scopeNextRect_{};
    Rect sessionToggleRect_{};
    Rect puristToggleRect_{};
    Rect exportBtnRect_{};
    Rect importBtnRect_{};
    Rect tabRects_[4]{};
    Rect subPillRects_[4]{};
    Rect listViewRect_{};
    std::vector<RowPlayHit> rowPlayHits_;
};

} // namespace solengine

#endif // SOLENGINE_STATS_DIALOG_HPP

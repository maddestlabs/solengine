#ifndef SOLENGINE_LIVE_DEMO_STAGE_HPP
#define SOLENGINE_LIVE_DEMO_STAGE_HPP

#include "solengine/game_definition.hpp"
#include "solengine/solitaire_board.hpp"
#include "solengine/auto_play_controller.hpp"
#include "eatsbits/ui/batch_renderer_2d.hpp"
#include <string>
#include <unordered_map>
#include <vector>

namespace solengine {

class AudioFoleyEngine;
struct ThemePalette;

struct LiveDemoStageRenderOptions {
    bool compactTopControls{false}; // Place controls at top-right (mobile Game Library) instead of bottom-right
    bool showSpeedButton{true};
    bool showCollapseButton{false};
    bool rawGameplayOnly{false}; // Render pure animated mini-tabletop with no status text or transport buttons
    const char* titleSuffix{nullptr}; // Optional game name appended to top-left status pill
};

/**
 * Reusable live auto-playing mini-table preview widget.
 * Runs an isolated SolitaireBoard + AutoPlayController (never touches the active game),
 * caches solved move sequences per game+seed, falls back to heuristic stepping when needed,
 * loops automatically on victory/completion, and provides Pause/Play, Speed, and Next Seed controls.
 * Shared by the Game Library dialog and the Help sidebar.
 */
class LiveDemoStage {
public:
    using RenderOptions = LiveDemoStageRenderOptions;

    struct RectF {
        float x{0.0f}, y{0.0f}, w{0.0f}, h{0.0f};
        [[nodiscard]] bool contains(float px, float py) const noexcept {
            return w > 0.0f && h > 0.0f && px >= x && px <= x + w && py >= y && py <= y + h;
        }
    };

    LiveDemoStage() = default;
    ~LiveDemoStage();

    // Load or switch the previewed game (no-op if already showing def.id unless forceNextSeed is true)
    void setGame(const SolitaireGameDef& def, bool forceNextSeed = false, float debounceSec = 0.22f);

    // Stop solver/playback and release active preview board (preserves move cache)
    void stop() noexcept;

    // Reset pause state (e.g. when reopening a dialog)
    void setPaused(bool paused) noexcept;

    // Advance mini-board animations, solver debounce, and auto-play / heuristic stepping
    void update(float dt);

    // Clear cached control hit rects (e.g. when scrolled out of view)
    void clearHitRects() const noexcept;

    // Render the mini-board stage, status pill, and transport controls into [x, y, w, h]
    void render(
        eatsbits::ui::BatchRenderer2D& r,
        float x,
        float y,
        float w,
        float h,
        float mouseX,
        float mouseY,
        const ThemePalette& pal,
        const RenderOptions& opts = {}
    ) const;

    // Handle a primary click/tap at (mouseX, mouseY). Returns true if a control button was hit.
    bool handleClick(
        float mouseX,
        float mouseY,
        AudioFoleyEngine& foley,
        bool* outCollapseClicked = nullptr
    );

    [[nodiscard]] bool hasBoard() const noexcept { return hasBoard_; }
    [[nodiscard]] bool isActive() const noexcept { return hasBoard_ || solvePending_ || autoPlay_.isActive(); }
    [[nodiscard]] const std::string& gameId() const noexcept { return gameId_; }
    [[nodiscard]] uint32_t seed() const noexcept { return seed_; }
    [[nodiscard]] size_t seedCursor() const noexcept { return seedCursor_; }
    [[nodiscard]] const char* statusLabel() const noexcept;
    [[nodiscard]] const RectF& stageRect() const noexcept { return stageRect_; }

private:
    bool stepHeuristic();

    SolitaireBoard board_;
    AutoPlayController autoPlay_;
    SolitaireGameDef def_{};
    std::string gameId_;
    bool hasBoard_{false};
    size_t seedCursor_{0};
    uint32_t seed_{0};
    float debounceTimer_{0.0f};
    bool solvePending_{false};
    bool userPaused_{false};
    bool heuristicMode_{false};
    float heuristicTimer_{0.0f};
    float loopTimer_{0.0f};
    AutoPlaySpeed speed_{AutoPlaySpeed::Fast};
    std::unordered_map<std::string, std::vector<SolverMove>> moveCache_;

    // Hit rects updated during render()
    mutable RectF stageRect_{};
    mutable RectF pauseBtnRect_{};
    mutable RectF speedBtnRect_{};
    mutable RectF nextSeedBtnRect_{};
    mutable RectF collapseBtnRect_{};
};

} // namespace solengine

#endif // SOLENGINE_LIVE_DEMO_STAGE_HPP

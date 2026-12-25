#ifndef SOLENGINE_VICTORY_SCRIPT_RUNTIME_HPP
#define SOLENGINE_VICTORY_SCRIPT_RUNTIME_HPP

#include "solengine/solitaire_board.hpp"
#include "solengine/victory_anim_registry.hpp"
#include "eatsbits/eatscript/evaluator.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace solengine {

struct ScriptedVictoryCard {
    Card card{};
    float startX{0.0f};
    float startY{0.0f};
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
    float yaw{0.0f};
    float pitch{0.0f};
    float roll{0.0f};
    float scale{1.0f};
    float alpha{1.0f};
    bool visible{true};
    uint8_t pileIndex{0};
    size_t cardIndexInPile{0};
};

struct ScriptedVictoryAudioCue {
    std::string soundName;
    float intensity{0.6f};
    float pan{0.0f};
    float pitchScale{1.0f};
};

/**
 * Isolated per-session Eatscript runtime for scripted `sol.define_victory_anim`
 * animations (`on_init` / `on_frame`).
 *
 * Pure-CPU (zero GPU/audio dependencies): produces 3D card transforms and
 * rate-limited audio cue requests consumed by TableRenderer / VictoryAudioDriver.
 */
class VictoryScriptRuntime {
public:
    static constexpr size_t kMaxCards = 256;
    static constexpr size_t kMaxAudioCuesPerFrame = 16;

    VictoryScriptRuntime() = default;
    ~VictoryScriptRuntime() = default;

    VictoryScriptRuntime(const VictoryScriptRuntime&) = delete;
    VictoryScriptRuntime& operator=(const VictoryScriptRuntime&) = delete;

    void reset() noexcept;

    /// Advance the scripted victory animation for the current frame.
    /// Returns true if a scripted animation is active and succeeded (false means
    /// fall back to declarative/built-in stages).
    bool update(
        const SolitaireBoard& board,
        const std::string& overrideAnimId,
        float width,
        float height,
        float dt,
        float mouseX,
        float mouseY,
        bool mouseDown,
        bool gatherActive,
        float previewTimeOverride = -1.0f
    );

    [[nodiscard]] bool isActive() const noexcept { return active_ && !failed_; }
    [[nodiscard]] VictoryCardSource activeSourceMode() const noexcept { return activeSourceMode_; }
    [[nodiscard]] const std::vector<ScriptedVictoryCard>& cards() const noexcept { return cards_; }
    [[nodiscard]] const std::string& lastError() const noexcept { return lastError_; }
    [[nodiscard]] bool trailEnabled() const noexcept { return trailEnabled_; }
    [[nodiscard]] int32_t trailLength() const noexcept { return trailLength_; }
    [[nodiscard]] float trailSpacing() const noexcept { return trailSpacing_; }
    [[nodiscard]] float trailAlpha() const noexcept { return trailAlpha_; }
    [[nodiscard]] const std::deque<std::vector<ScriptedVictoryCard>>& trailSnapshots() const noexcept { return trailSnapshots_; }

    void consumeAudioCues(std::vector<ScriptedVictoryAudioCue>& outCues);

private:
    bool initScript(
        const VictoryAnimDef& def,
        const SolitaireBoard& board,
        float width,
        float height
    );
    void populateInitialCards(
        const VictoryAnimDef& def,
        const SolitaireBoard& board,
        float width,
        float height
    );
    void registerVicBindings();

    std::unique_ptr<eatsbits::eatscript::Evaluator> evaluator_;
    std::vector<ScriptedVictoryCard> cards_;
    std::deque<std::vector<ScriptedVictoryCard>> trailSnapshots_;
    std::vector<ScriptedVictoryAudioCue> pendingAudioCues_;

    std::string activeAnimId_;
    std::string activeGameId_;
    std::string onFrameFn_;
    std::string lastError_;
    VictoryCardSource activeSourceMode_{VictoryCardSource::AllPiles};

    float width_{1280.0f};
    float height_{720.0f};
    float cardW_{88.0f};
    float cardH_{124.0f};
    float time_{0.0f};
    float dt_{0.0f};
    float prevVTime_{-1.0f};
    float mouseX_{0.0f};
    float mouseY_{0.0f};
    bool mouseDown_{false};
    bool active_{false};
    bool failed_{false};
    bool trailEnabled_{false};
    int32_t trailLength_{6};
    float trailSpacing_{0.045f};
    float trailAlpha_{0.42f};
    float trailAccumSec_{0.0f};
};

} // namespace solengine

#endif // SOLENGINE_VICTORY_SCRIPT_RUNTIME_HPP

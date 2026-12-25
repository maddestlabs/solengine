#ifndef SOLENGINE_VICTORY_ANIM_REGISTRY_HPP
#define SOLENGINE_VICTORY_ANIM_REGISTRY_HPP

#include "solengine/solitaire_types.hpp"

#include <mutex>
#include <string>
#include <vector>

namespace eatsbits::eatscript {
struct Value;
}

namespace solengine {

struct VictoryAnimDef {
    std::string id;
    std::string name;
    std::string description;
    std::string author;
    std::string filePath;
    bool isBuiltin{false};
    VictoryChoreography choreography;

    // Optional Eatscript callback mode (Tier 2):
    // When onFrameFn is non-empty, VictoryScriptRuntime evaluates scriptSource
    // in an isolated Evaluator and calls onInitFn() once + onFrameFn(t, dt) per frame.
    std::string scriptSource;
    std::string onInitFn;
    std::string onFrameFn;
    VictoryCardSource scriptSourceMode{VictoryCardSource::AllPiles};
    int32_t scriptCount{0};

    [[nodiscard]] bool isScripted() const noexcept {
        return !scriptSource.empty() && !onFrameFn.empty();
    }
};

[[nodiscard]] VictoryAnimType parseVictoryAnimType(const std::string& typeStr) noexcept;
[[nodiscard]] VictoryCardSource parseVictoryCardSource(const std::string& srcStr) noexcept;
[[nodiscard]] std::string legacyVictoryAnimIdFromInt(int value);

/// Parse a single VictoryStageSpec from an Eatscript dict value.
/// Returns false if dictVal is not a dict.
bool parseVictoryStageFromDict(const eatsbits::eatscript::Value& dictVal, VictoryStageSpec& outSpec);

/**
 * Central registry of built-in and user-defined (.eats) victory animations.
 * Pure-CPU (no GPU or audio dependencies) so it works identically in native,
 * web, and headless targets.
 */
class VictoryAnimRegistry {
public:
    static VictoryAnimRegistry& instance();

    VictoryAnimRegistry();
    ~VictoryAnimRegistry() = default;

    VictoryAnimRegistry(const VictoryAnimRegistry&) = delete;
    VictoryAnimRegistry& operator=(const VictoryAnimRegistry&) = delete;

    /// Register or replace a victory animation definition by its lowercase id.
    /// Returns false if id is empty or choreography has no stages.
    bool registerAnim(VictoryAnimDef def);

    /// Scan a content directory (default: "victory") for *.eats files and register
    /// any `sol.define_victory_anim` definitions found. Returns number of files loaded.
    size_t loadDirectory(const std::string& dirName = "victory");

    /// Normalize an id or legacy alias (e.g. "figure8" -> "figure_eight", "" -> "game_default").
    [[nodiscard]] std::string canonicalId(const std::string& idOrAlias) const;

    /// Look up a registered animation by id or alias (returns nullptr for "game_default" or unknown).
    [[nodiscard]] const VictoryAnimDef* find(const std::string& idOrAlias) const;

    /// Snapshot of all registered victory animations in registration order (built-ins first).
    [[nodiscard]] std::vector<VictoryAnimDef> availableAnims() const;

    /// Resolve the active scripted VictoryAnimDef if either overrideAnimId or
    /// gameChoreography.scriptedAnimId points to a scripted animation (returns nullptr otherwise).
    [[nodiscard]] const VictoryAnimDef* resolveScriptedAnim(
        const std::string& overrideAnimId,
        const VictoryChoreography& gameChoreography
    ) const;

    /// Resolve the active VictoryStageSpec list for rendering/audio given the effective
    /// setting/profile override id and the active game's own choreography.
    void resolveStages(
        const std::string& overrideAnimId,
        const VictoryChoreography& gameChoreography,
        std::vector<VictoryStageSpec>& outStages
    ) const;

private:
    void registerBuiltinsLocked();

    mutable std::mutex mutex_;
    std::vector<VictoryAnimDef> anims_;
};

} // namespace solengine

#endif // SOLENGINE_VICTORY_ANIM_REGISTRY_HPP

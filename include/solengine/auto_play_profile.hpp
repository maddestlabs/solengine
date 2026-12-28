#ifndef SOLENGINE_AUTO_PLAY_PROFILE_HPP
#define SOLENGINE_AUTO_PLAY_PROFILE_HPP

#include <array>
#include <cstddef>
#include <cstdint>

namespace solengine {

enum class AutoPlayContext : uint8_t {
    ShowMe = 0,       // Help tutorials ("Show Me" / LiveDemo / GuidedTutorial)
    Solver = 1,       // Solver Auto-Play & Replays
    History = 2,      // Undo/Redo timeline navigation
    Screensaver = 3,  // Minimal sleepy-time showcase
    AutoFinish = 4,   // Rapid endgame foundation cascade
    Count = 5
};

inline constexpr size_t kAutoPlayContextCount = static_cast<size_t>(AutoPlayContext::Count);

enum class AutoPlaySpeed : uint8_t {
    Normal  = 0, // ~1.50s per move (relaxed learner pace)
    Fast    = 1, // ~0.75s per move
    Hyper   = 2, // ~0.35s per move
    Cascade = 3  // ~0.12s per move (rapid auto-finish cascade)
};

struct AutoPlayProfile {
    AutoPlaySpeed speed{AutoPlaySpeed::Normal};
    bool fxEnabled{true};
    bool fxOutline{true};
    bool fxDim{false};
    bool fxParticles{false};
    bool fxZoomPan{false};
    bool fxRuleNotes{false};
    bool showMoveTrails{true};
    bool showTransportBar{true};
};

[[nodiscard]] inline const char* autoPlayContextKey(AutoPlayContext ctx) noexcept {
    switch (ctx) {
        case AutoPlayContext::ShowMe:      return "showMe";
        case AutoPlayContext::Solver:      return "solver";
        case AutoPlayContext::History:     return "history";
        case AutoPlayContext::Screensaver: return "screensaver";
        case AutoPlayContext::AutoFinish:  return "autoFinish";
        default:                           return "solver";
    }
}

[[nodiscard]] inline const char* autoPlayContextLabel(AutoPlayContext ctx) noexcept {
    switch (ctx) {
        case AutoPlayContext::ShowMe:      return "SHOW ME";
        case AutoPlayContext::Solver:      return "SOLVER";
        case AutoPlayContext::History:     return "HISTORY";
        case AutoPlayContext::Screensaver: return "SCREENSAVER";
        case AutoPlayContext::AutoFinish:  return "AUTO-FINISH";
        default:                           return "AUTO-PLAY";
    }
}

[[nodiscard]] inline const char* autoPlaySpeedLabel(AutoPlaySpeed s) noexcept {
    switch (s) {
        case AutoPlaySpeed::Normal:  return "1x";
        case AutoPlaySpeed::Fast:    return "2x";
        case AutoPlaySpeed::Hyper:   return "4x";
        case AutoPlaySpeed::Cascade: return "MAX";
    }
    return "1x";
}

[[nodiscard]] inline AutoPlayProfile defaultAutoPlayProfile(AutoPlayContext ctx) noexcept {
    AutoPlayProfile p{};
    switch (ctx) {
        case AutoPlayContext::ShowMe:
            p.speed = AutoPlaySpeed::Normal;
            p.fxEnabled = true;
            p.fxOutline = true;
            p.fxDim = true;
            p.fxParticles = true;
            p.fxZoomPan = true;
            p.fxRuleNotes = true;
            p.showMoveTrails = true;
            p.showTransportBar = true;
            break;
        case AutoPlayContext::Solver:
            p.speed = AutoPlaySpeed::Fast;
            p.fxEnabled = true;
            p.fxOutline = true;
            p.fxDim = false;
            p.fxParticles = true;
            p.fxZoomPan = false;
            p.fxRuleNotes = false;
            p.showMoveTrails = true;
            p.showTransportBar = true;
            break;
        case AutoPlayContext::History:
            p.speed = AutoPlaySpeed::Fast;
            p.fxEnabled = true;
            p.fxOutline = true;
            p.fxDim = false;
            p.fxParticles = false;
            p.fxZoomPan = false;
            p.fxRuleNotes = false;
            p.showMoveTrails = false;
            p.showTransportBar = true;
            break;
        case AutoPlayContext::Screensaver:
            p.speed = AutoPlaySpeed::Normal;
            p.fxEnabled = false;
            p.fxOutline = false;
            p.fxDim = false;
            p.fxParticles = false;
            p.fxZoomPan = false;
            p.fxRuleNotes = false;
            p.showMoveTrails = false;
            p.showTransportBar = false;
            break;
        case AutoPlayContext::AutoFinish:
            p.speed = AutoPlaySpeed::Cascade;
            p.fxEnabled = false;
            p.fxOutline = false;
            p.fxDim = false;
            p.fxParticles = false;
            p.fxZoomPan = false;
            p.fxRuleNotes = false;
            p.showMoveTrails = false;
            p.showTransportBar = false;
            break;
        default:
            break;
    }
    return p;
}

[[nodiscard]] inline std::array<AutoPlayProfile, kAutoPlayContextCount> makeDefaultAutoPlayProfiles() noexcept {
    return {
        defaultAutoPlayProfile(AutoPlayContext::ShowMe),
        defaultAutoPlayProfile(AutoPlayContext::Solver),
        defaultAutoPlayProfile(AutoPlayContext::History),
        defaultAutoPlayProfile(AutoPlayContext::Screensaver),
        defaultAutoPlayProfile(AutoPlayContext::AutoFinish)
    };
}

} // namespace solengine

#endif // SOLENGINE_AUTO_PLAY_PROFILE_HPP

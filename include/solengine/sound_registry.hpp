#ifndef SOLENGINE_SOUND_REGISTRY_HPP
#define SOLENGINE_SOUND_REGISTRY_HPP

#include <cmath>
#include <cstdint>
#include <string>

namespace solengine {

using SoundHandle = uint16_t;
static constexpr SoundHandle kInvalidSoundHandle = 0xFFFFu;
static constexpr size_t kMaxRegisteredSounds = 256;

enum class SoundCategory : uint8_t {
    UI         = 0, // Button clicks, tabs, sliders, dialog open/close, keypad
    CardFoley  = 1, // Snap, deal, place, flip, slide, drag, shuffle, texas_pitch
    GameEvent  = 2, // Foundation chime, streak, magic tine, spectre whisper
    GameCustom = 3  // Built-in EatSfxr arcade presets & per-game define_sfx sounds
};

inline const char* soundCategoryLabel(SoundCategory cat) noexcept {
    switch (cat) {
        case SoundCategory::UI:         return "UI";
        case SoundCategory::CardFoley:  return "CARDS";
        case SoundCategory::GameEvent:  return "GAMEPLAY";
        case SoundCategory::GameCustom: return "GAME SFX";
    }
    return "OTHER";
}

inline const char* soundCategoryId(SoundCategory cat) noexcept {
    switch (cat) {
        case SoundCategory::UI:         return "ui";
        case SoundCategory::CardFoley:  return "cards";
        case SoundCategory::GameEvent:  return "gameplay";
        case SoundCategory::GameCustom: return "game_sfx";
    }
    return "other";
}

enum class SoundBackendType : uint8_t {
    BuiltinPhysical = 0, // Built-in physical DSP routine (FoleySound::Snap .. Streak)
    CustomDSP       = 1, // Layered procedural synth (FoleySoundDef with layers)
    Modal           = 2, // Modal resonator + peel/landing physics (FoleySoundDef with modes)
    Sequence        = 3, // Multi-event sequence (FoleySequenceDef)
    EatSfxr         = 4, // Retro synth preset (eatsfxr::Params)
    Alias           = 5  // Delegates to another registered sound ID (pre-resolved before audio thread)
};

struct SoundOverride {
    float gain{1.0f};        // 0.0 .. 1.5 (1.0 = default)
    bool muted{false};
    std::string remapTo;     // Empty = use active pack/default; otherwise target canonical sound ID

    [[nodiscard]] bool isDefault() const noexcept {
        return !muted && remapTo.empty() && std::abs(gain - 1.0f) < 0.005f;
    }
};

// Pre-resolved dense handles for all built-in registered sounds.
// Indices 0..10 match FoleySound::Snap..Streak 1:1 for zero-cost backward compatibility.
namespace SoundHandles {
    // Core Card Foley & Built-in Events (0..10)
    constexpr SoundHandle CardSnap            = 0;
    constexpr SoundHandle CardDeal            = 1;
    constexpr SoundHandle CardPlace           = 2;
    constexpr SoundHandle CardShuffle         = 3;
    constexpr SoundHandle CardTexasPitch      = 4;
    constexpr SoundHandle CardFlip            = 5;
    constexpr SoundHandle CardSlide           = 6;
    constexpr SoundHandle GameSpectreWhisper  = 7;
    constexpr SoundHandle GameMagicTine       = 8;
    constexpr SoundHandle CardDrag            = 9;
    constexpr SoundHandle GameStreak          = 10;

    // Dedicated GUI Sounds (11..18) — decoupled from card.snap
    constexpr SoundHandle UiClick             = 11;
    constexpr SoundHandle UiConfirm           = 12;
    constexpr SoundHandle UiCancel            = 13;
    constexpr SoundHandle UiTab               = 14;
    constexpr SoundHandle UiSlider            = 15;
    constexpr SoundHandle UiOpen              = 16;
    constexpr SoundHandle UiClose             = 17;
    constexpr SoundHandle UiKeypad            = 18;

    // Dedicated Gameplay Event Sounds (19) — decoupled from card.snap
    constexpr SoundHandle GameFoundation      = 19;

    // Built-in Arcade / EatSfxr Presets (20..25)
    constexpr SoundHandle SfxSlash            = 20;
    constexpr SoundHandle SfxHurt             = 21;
    constexpr SoundHandle SfxHeal             = 22;
    constexpr SoundHandle SfxEquip            = 23;
    constexpr SoundHandle SfxFlee             = 24;
    constexpr SoundHandle SfxDefeat           = 25;

    constexpr SoundHandle BuiltinCount        = 26;
} // namespace SoundHandles

} // namespace solengine

#endif // SOLENGINE_SOUND_REGISTRY_HPP

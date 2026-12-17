#ifndef SOLENGINE_DYNAMIC_LIGHT_HPP
#define SOLENGINE_DYNAMIC_LIGHT_HPP

#include "eatsbits/ui/geometry.hpp"
#include "solengine/solitaire_types.hpp"
#include <array>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace solengine {

/**
 * Pendular sway configuration for physical illumination sources.
 * Employs a dual-frequency Lissajous harmonic to create an organic,
 * non-mechanical 2D orbital sway.
 */
struct LightingSwayConfig {
    bool enabled{true};
    float amplitudeX{48.0f};     // Horizontal sway amplitude in pixels
    float amplitudeY{18.0f};     // Vertical / depth sway amplitude in pixels
    float speed{0.65f};          // Oscillation frequency in Hz
    float phaseOffset{0.42f};    // Lissajous phase difference for organic orbit
};

/**
 * Atmospheric flicker modes for dramatic table moods.
 */
enum class FlickerMode : uint8_t {
    None = 0,         // Steady, unvarying studio light
    GentleDraft,      // Subtle ambient breathing (1-3% fluctuation)
    CandleGaslight,   // Organic candle/lamp flame jitter with soft draft flutter
    EerieHorror,      // Ominous flickering gaslamp with sudden nervous brown-outs / dropouts
    CyberpunkGlitch   // Sharp electric voltage dips and rapid micro-jitters
};

/**
 * Parameterization for light flicker, drafts, and unsettling voltage drops.
 */
struct LightingFlickerConfig {
    FlickerMode mode{FlickerMode::None};
    float intensity{0.08f};       // Flutter depth (0.0 = none, 1.0 = heavy)
    float dropoutChance{0.005f};  // Probability per second of an ominous sudden dip
    float dropoutDip{0.42f};      // Depth of sudden light drop (0.42 = drops by 42%)
    float dropoutDuration{0.14f}; // Duration of dropouts in seconds
};

/**
 * Curated lighting presets for one-touch atmospheric control.
 */
enum class LightingPreset : uint8_t {
    GentleChandelier = 0, // Warm, elegant ballroom chandelier with slow pendular sway
    Candlelight,          // Cozy warm gold flame with delicate wind-draft flicker
    HauntedManor,         // Dark eerie amber/green gaslamp with unsettling dropouts & creep
    CyberpunkNeon,        // Electric cyan/magenta pulse with high-frequency neon buzzing
    StudioSteady,         // Perfectly crisp, motionless photographic studio lighting
    MorningWindow,        // Crisp warm morning sunlight with cool ambient shadow fill
    GoldenHour,           // Rich late-afternoon amber sun with soft warm-slate shadows
    Evening,              // Cozy warm tungsten / hearthlight glow
    DarkNight             // Cool silver-blue moonlight with deep indigo shadow fill
};

/**
 * Placement / direction of the primary scene light source.
 */
enum class LightAngle : uint8_t {
    Overhead = 0, // Centered overhead pool
    TopLeft,      // Raking sunlight / lamp from top-left
    TopRight,     // Raking sunlight / lamp from top-right
    LowLeft,      // Dramatic low-angle afternoon sun from far left
    Custom,       // User-positioned via XY trackpad & height
    Count
};

/**
 * Environmental shadow occluder (gobo) projected across the tabletop and cards.
 */
enum class ShadowGobo : uint8_t {
    None = 0,       // Unobstructed light
    WindowFrame,    // Angled window panes & mullions
    VenetianBlinds, // Parallel slatted window blinds
    TreeCanopy,     // Animated dappled woodland foliage & swaying branches
    DungeonGrate,   // Pointed gothic arch & iron portcullis grate
    PalmFronds,     // Animated swaying tropical palm fronds & feathered leaflets
    RainOnGlass,    // Stormy window with running raindrop rivulets
    CeilingFan,     // Slowly rotating overhead ceiling fan blades
    WaterCaustics,  // Animated shimmering water-surface caustic light web
    TrellisLattice, // Diagonal wooden pergola / garden diamond trellis
    SheerCurtain,   // Billowing translucent lace curtain along table edge
    HangingLamp,    // Focused overhead pendant lamp pool with gentle sway
    CathedralRose,  // Ornate radial stained-glass rose window tracery
    TrainWindow,    // Railway carriage window with scrolling trees, poles, bridges & tunnels
    NeonAtelierWindow, // Neo-Victorian arched iron window with brass fan, rain rivulets, steam & street silhouettes
    TransitGantry,  // Overhead riveted iron trusswork, steam pipes, glass canopy & passing elevated monorail
    Count           // Sentinel for total gobo count
};

/**
 * Composable spatial motion track for a key or accent light.
 * Evaluated once per frame on the CPU (zero GPU cost).
 */
enum class LightMotionType : uint8_t {
    Static = 0,       // Fixed anchor position
    LissajousSway,    // Configurable dual/triple-frequency harmonic sway (X/Y/Z) with gust envelope
    Orbit,            // Circular or elliptical orbital path around anchor
    LinearSweep,      // Travels start -> end with optional cooldown pause (passing headlights/trains)
    WaypointPath,     // Smooth Catmull-Rom spline through normalized control points
    WanderNoise       // Smooth organic non-repeating multi-octave drift
};

struct LightMotionConfig {
    LightMotionType type{LightMotionType::Static};
    float ampX{0.0f};            // Normalized viewport ratio amplitude X (or radiusX for Orbit)
    float ampY{0.0f};            // Normalized viewport ratio amplitude Y (or radiusY for Orbit)
    float ampZ{0.0f};            // World-unit elevation bob amplitude Z
    float freqX{0.45f};          // Oscillation frequency X (Hz) or orbit revolutions/sec
    float freqY{0.73f};          // Oscillation frequency Y (Hz)
    float freqZ{0.31f};          // Oscillation frequency Z (Hz)
    float phaseOffset{0.0f};     // Phase offset in radians
    float gustAmount{0.25f};     // 0..1 organic slow-breathing amplitude envelope
    float startX{-0.25f};        // LinearSweep start X ratio
    float startY{0.20f};         // LinearSweep start Y ratio
    float endX{1.25f};           // LinearSweep end X ratio
    float endY{0.75f};           // LinearSweep end Y ratio
    float sweepDuration{2.4f};   // Seconds to cross from start -> end
    float sweepCooldown{5.5f};   // Seconds dark/idle between sweeps
    bool pingPong{false};        // Reverse direction on alternate cycles (LinearSweep / WaypointPath)
    float speed{1.0f};           // Track speed multiplier
    std::vector<std::array<float, 3>> waypoints; // Normalized {xRatio, yRatio, z} control points
};

/**
 * Composable intensity & color modulation envelope for a key or accent light.
 */
enum class LightModulationType : uint8_t {
    Steady = 0,       // Constant intensity & base color
    SinePulse,        // Smooth sinusoidal breathing
    SquareBlink,      // Hard or slew-limited on/off blink with configurable duty cycle
    PatternSequence,  // Step pattern string (e.g. "11101001110") for dying neon / Morse / strobe
    ColorCycle        // Smooth or stepped cycling through a multi-color RGB palette
};

struct LightModulationConfig {
    LightModulationType type{LightModulationType::Steady};
    float period{2.0f};          // Cycle period in seconds
    float dutyCycle{0.5f};       // On-time ratio [0..1] for SquareBlink
    float minIntensity{0.0f};    // Low intensity floor [0..2]
    float maxIntensity{1.0f};    // High intensity peak [0..2]
    float slewSec{0.04f};        // Rise/fall ramp in seconds (0 = hard LED snap, 0.05 = neon tube)
    float phaseOffset{0.0f};     // Normalized cycle phase offset [0..1]
    std::string pattern;         // Step pattern ('0'..'9', where '0'=min, '1'..'9'=scaled up to max)
    std::vector<std::array<float, 3>> colorPalette; // RGB stops for ColorCycle
    bool steppedColor{false};    // true = abrupt color switches; false = smooth interpolation
    float glitchAmount{0.0f};    // 0..1 optional stochastic voltage dip & buzz layered on top
};

/**
 * Authoring definition for a secondary colored point or spotlight.
 */
struct AccentLightDef {
    bool enabled{true};
    float baseXRatio{0.5f};      // Anchor X in viewport ratio (can be off-screen e.g. -0.15 or 1.15)
    float baseYRatio{0.5f};      // Anchor Y in viewport ratio
    float baseZ{260.0f};         // Elevation above table plane
    float radiusRatio{0.58f};    // Falloff radius as fraction of max(viewportW, viewportH)

    float colorR{1.0f};
    float colorG{1.0f};
    float colorB{1.0f};
    float intensity{0.85f};      // Linear intensity multiplier

    bool isSpotlight{false};
    bool aimAlongMotion{false};  // Automatically align spotlight direction with motion velocity
    float spotDirX{0.0f};        // Normalized 2D aim direction X
    float spotDirY{1.0f};        // Normalized 2D aim direction Y
    float spotInnerDeg{18.0f};   // Full-brightness inner cone half-angle (degrees)
    float spotOuterDeg{38.0f};   // Outer falloff cone half-angle (degrees)

    LightMotionConfig motion{};
    LightModulationConfig modulation{};
};

/**
 * Real-time dynamic light controller for SolEngine.
 * Synthesizes physical pendular sway, organic flame micro-flutter, unsettling
 * horror-themed light dropouts, and composable multi-light colored rigs with
 * custom motion paths, sweeps, and blink/pattern sequences.
 */
class DynamicLightController {
public:
    explicit DynamicLightController(LightingPreset initialPreset = LightingPreset::StudioSteady);

    void setPreset(LightingPreset preset);
    void cyclePreset();
    [[nodiscard]] LightingPreset getPreset() const noexcept { return preset_; }
    [[nodiscard]] const char* getPresetName() const noexcept;

    void setSway(const LightingSwayConfig& sway) noexcept { sway_ = sway; }
    [[nodiscard]] const LightingSwayConfig& getSway() const noexcept { return sway_; }

    void setFlicker(const LightingFlickerConfig& flicker) noexcept { flicker_ = flicker; }
    [[nodiscard]] const LightingFlickerConfig& getFlicker() const noexcept { return flicker_; }

    void setAngle(LightAngle angle) noexcept;
    [[nodiscard]] LightAngle getAngle() const noexcept { return angle_; }
    static void getPresetPosition(LightAngle angle, float& outXRatio, float& outYRatio, float& outElevation) noexcept;

    void setWaver(float waver) noexcept;
    [[nodiscard]] float getWaver() const noexcept { return waverLevel_; }

    void setWaverSpeed(float speed) noexcept;
    [[nodiscard]] float getWaverSpeed() const noexcept { return waverSpeed_; }

    void setFlickerLevel(float flicker) noexcept;
    [[nodiscard]] float getFlickerLevel() const noexcept { return flickerLevel_; }

    void setColorPreset(uint8_t preset) noexcept;
    [[nodiscard]] uint8_t getColorPreset() const noexcept { return colorPreset_; }
    static std::array<float, 3> getColorPresetRgb(uint8_t preset) noexcept;

    void setMotionMode(uint8_t mode) noexcept;
    [[nodiscard]] uint8_t getMotionMode() const noexcept { return motionMode_; }

    void setModulationMode(uint8_t mode) noexcept;
    [[nodiscard]] uint8_t getModulationMode() const noexcept { return modulationMode_; }

    void setBasePosition(float xRatio, float yRatio, float elevation) noexcept {
        baseXRatio_ = xRatio;
        baseYRatio_ = yRatio;
        baseZ_ = elevation;
        if (motionMode_ == 3 && !scriptKeyMotionActive_) {
            setMotionMode(3);
        }
    }
    [[nodiscard]] float getBaseXRatio() const noexcept { return baseXRatio_; }
    [[nodiscard]] float getBaseYRatio() const noexcept { return baseYRatio_; }
    [[nodiscard]] float getBaseElevation() const noexcept { return baseZ_; }

    void setBaseColor(float r, float g, float b) noexcept {
        colorR_ = r;
        colorG_ = g;
        colorB_ = b;
    }

    void setAmbientColor(float r, float g, float b) noexcept {
        ambientR_ = r;
        ambientG_ = g;
        ambientB_ = b;
    }

    void setBaseIntensity(float intensity) noexcept {
        baseIntensity_ = intensity;
    }

    /**
     * Optional rich motion & modulation overrides for the primary key light.
     * When type == Static / Steady, falls back to standard waver/flicker settings.
     */
    void setKeyMotion(const LightMotionConfig& motion) { keyMotion_ = motion; scriptKeyMotionActive_ = (motion.type != LightMotionType::Static); }
    [[nodiscard]] const LightMotionConfig& getKeyMotion() const noexcept { return keyMotion_; }
    void setKeyModulation(const LightModulationConfig& mod) { keyModulation_ = mod; scriptKeyModActive_ = (mod.type != LightModulationType::Steady || mod.glitchAmount > 0.005f); }
    [[nodiscard]] const LightModulationConfig& getKeyModulation() const noexcept { return keyModulation_; }

    /**
     * Secondary colored accent lights (up to eatsbits::ui::kMaxAccentLights).
     */
    void setAccentLights(const std::vector<AccentLightDef>& lights);
    void clearAccentLights() noexcept;
    [[nodiscard]] const std::vector<AccentLightDef>& getAccentLights() const noexcept { return accentLights_; }
    [[nodiscard]] bool hasCustomAccentRig() const noexcept { return customAccentRig_; }
    void setCustomAccentRig(const std::vector<AccentLightDef>& lights);
    void clearCustomAccentRig();

    void setAccentLightsEnabled(bool enabled) noexcept { accentLightsEnabled_ = enabled; }
    [[nodiscard]] bool areAccentLightsEnabled() const noexcept { return accentLightsEnabled_; }

    void setAccentIntensityScale(float scale) noexcept { accentIntensityScale_ = scale; }
    [[nodiscard]] float getAccentIntensityScale() const noexcept { return accentIntensityScale_; }

    void setMotionSpeedScale(float scale) noexcept { motionSpeedScale_ = scale; }
    [[nodiscard]] float getMotionSpeedScale() const noexcept { return motionSpeedScale_; }

    /**
     * Advance animation clock and evaluate physical sway, custom motion paths,
     * modulation patterns, and stochastic flicker for key and accent lights.
     */
    void update(float dt);

    /**
     * Compute current effective 3D light source for the given viewport.
     */
    [[nodiscard]] eatsbits::ui::LightSource2D getEffectiveLight(float viewportW, float viewportH) const noexcept;

    /**
     * Compute current effective GPU-ready accent lights for the given viewport.
     * Returns the number of active accent lights written into outLights (0..kMaxAccentLights).
     */
    [[nodiscard]] uint32_t getEffectiveAccentLights(
        float viewportW, float viewportH,
        std::array<eatsbits::ui::AccentLight2D, eatsbits::ui::kMaxAccentLights>& outLights) const noexcept;

    /**
     * Compute steady (un-swayed, un-flickered) base light position for architectural shadows & god rays.
     */
    [[nodiscard]] eatsbits::ui::LightSource2D getSteadyLight(float viewportW, float viewportH) const noexcept;

    /**
     * RGBA light color with dynamic flicker intensity applied to alpha.
     */
    [[nodiscard]] std::array<float, 4> getLightColor() const noexcept;

    /**
     * RGBA ambient baseline color.
     */
    [[nodiscard]] std::array<float, 4> getAmbientColor() const noexcept;

    /**
     * Automatically tune lighting atmosphere to match deck or table theme.
     */
    void applyThemeDefault(TableThemeId theme);

private:
    LightingPreset preset_{LightingPreset::StudioSteady};
    LightAngle angle_{LightAngle::Overhead};
    float waverLevel_{0.0f};
    float waverSpeed_{0.35f};
    float flickerLevel_{0.0f};
    uint8_t colorPreset_{0};
    uint8_t motionMode_{0};
    uint8_t modulationMode_{0};
    bool scriptKeyMotionActive_{false};
    bool scriptKeyModActive_{false};
    LightingSwayConfig sway_{};
    LightingFlickerConfig flicker_{};

    float baseXRatio_{0.50f};
    float baseYRatio_{0.28f};
    float baseZ_{550.0f};
    float baseIntensity_{1.0f};

    float colorR_{1.04f};
    float colorG_{1.00f};
    float colorB_{0.94f};

    float ambientR_{0.35f};
    float ambientG_{0.35f};
    float ambientB_{0.35f};

    float elapsedTime_{0.0f};
    float swayPhase_{0.0f};
    float currentSwayOffsetX_{0.0f};
    float currentSwayOffsetY_{0.0f};
    float currentFlickerMod_{1.0f};

    float dropoutTimer_{0.0f};
    float dropoutActive_{0.0f};

    LightMotionConfig keyMotion_{};
    LightModulationConfig keyModulation_{};
    float keyMotionOffsetXRatio_{0.0f};
    float keyMotionOffsetYRatio_{0.0f};
    float keyMotionOffsetZ_{0.0f};
    float keyModIntensity_{1.0f};
    std::array<float, 3> keyModColor_{1.0f, 1.0f, 1.0f};
    bool keyModHasColor_{false};

    struct AccentRuntimeState {
        float xRatio{0.5f};
        float yRatio{0.5f};
        float z{260.0f};
        float dirX{0.0f};
        float dirY{1.0f};
        float r{1.0f};
        float g{1.0f};
        float b{1.0f};
        float intensity{0.0f};
        float glitchDipTimer{0.0f};
        float glitchDipDepth{0.0f};
    };

    std::vector<AccentLightDef> accentLights_;
    std::vector<AccentRuntimeState> accentStates_;
    bool customAccentRig_{false};
    bool accentLightsEnabled_{true};
    float accentIntensityScale_{1.0f};
    float motionSpeedScale_{1.0f};

    std::mt19937 rng_{42u};
};

} // namespace solengine

#endif // SOLENGINE_DYNAMIC_LIGHT_HPP


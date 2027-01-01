#ifndef SOLENGINE_AUDIO_FOLEY_HPP
#define SOLENGINE_AUDIO_FOLEY_HPP

#include <atomic>
#include <cstdint>
#include <array>
#include <vector>
#include <string>
#include <unordered_map>
#include <algorithm>
#include <mutex>
#include <optional>
#include <string_view>
#include <thread>

#include "eatsfxr/eatsfxr.hpp"
#include "solengine/sound_registry.hpp"

namespace eatsbits::eatscript { struct Value; }

namespace solengine {

namespace FoleySound {
    // Defined core sounds and sound sequences:
    constexpr uint16_t Snap           = 0;  // Dirac Edge Snap (needle transient, card tap/touch)
    constexpr uint16_t Deal           = 1;  // Quick Deal (Snap + 26ms trailing baize slide)
    constexpr uint16_t Place          = 2;  // Card drop / table thud (surface landing with air slap)
    constexpr uint16_t Shuffle        = 3;  // Riffle cascade: 26 micro-interleaved snaps + baize slide
    constexpr uint16_t TexasPitch     = 4;  // Quick deal flurry: 4 dealer tosses with trailing friction
    constexpr uint16_t Flip           = 5;  // Turnover flip: edge peel friction into crisp snap & drop
    constexpr uint16_t Slide          = 6;  // Velvet baize slide across felt
    constexpr uint16_t SpectreWhisper = 7;  // Ethereal ZAngband Spectre Nether-Sight shimmer
    constexpr uint16_t MagicTine      = 8;  // High-frequency crystalline magic particle tine
    constexpr uint16_t Drag           = 9;  // Soft low-pass filtered wind-like card drag across felt
    constexpr uint16_t Streak         = 10; // SNES-like rising powerup arpeggio chime for streaks
    constexpr uint16_t MaxCoreSounds  = 11;

    // Semantic aliases for compatibility across call sites:
    constexpr uint16_t StreakChime     = Streak;
    constexpr uint16_t Powerup         = Streak;
    constexpr uint16_t Tap             = Snap;
    constexpr uint16_t CardSnap        = Snap;
    constexpr uint16_t CardTap         = Snap;
    constexpr uint16_t Drop            = Place;
    constexpr uint16_t CardPlace       = Place;
    constexpr uint16_t DeckShuffle     = Shuffle;
    constexpr uint16_t Riffle          = Shuffle;
    constexpr uint16_t Flurry          = TexasPitch;
    constexpr uint16_t CardSlide       = Slide;
    constexpr uint16_t Sweep           = Slide;
    constexpr uint16_t CardDrag        = Drag;
    constexpr uint16_t WoodClick       = SoundHandles::UiClick;
    constexpr uint16_t FoundationChime = SoundHandles::GameFoundation;
    constexpr uint16_t CardDealSingle  = Deal;
    constexpr uint16_t CardDealAlt     = Deal;
    constexpr uint16_t DealSeries      = Deal;
} // namespace FoleySound

enum class ShuffleStyle : uint8_t {
    Soft = 0, // Gentle cascading brush / gather
    Loud = 1  // Crisp energetic riffle snaps
};

struct PhysicalAcousticParams {
    float velvetDensity{4200.0f};       // Micro-impulses per second (3500 - 6000)
    float edgeSnapCrispness{0.85f};     // Sub-ms Dirac snap mix
    float airBoostDb{5.0f};             // 8kHz - 14kHz shelf boost (dB)
    float combDelayTime{0.00018f};      // ~5.5kHz notch dispersion (0.18 ms)
    float feltDampingCutoff{7500.0f};   // Open frequency ceiling (Hz)
    float cardRigidityFreq{3200.0f};    // Card flexion resonance (Hz)
    float flangerDepth{0.0f};           // Flanger LFO modulation depth in sec (0.0 = disabled)
    float flangerRate{1.5f};            // Flanger LFO sweep rate in Hz
    float flangerFeedback{0.30f};       // Flanger resonance feedback (0.0 - 0.7)
};

namespace FoleyGenerator {
    constexpr uint8_t Noise    = 0;
    constexpr uint8_t Sine     = 1;
    constexpr uint8_t Triangle = 2;
    constexpr uint8_t Square   = 3;
    constexpr uint8_t Saw      = 4;
}

namespace FoleyFilter {
    constexpr uint8_t None     = 0;
    constexpr uint8_t Lowpass  = 1;
    constexpr uint8_t Highpass = 2;
    constexpr uint8_t Bandpass = 3;
}

namespace FoleyEnvelope {
    constexpr uint8_t Exponential   = 0;
    constexpr uint8_t HalfSine      = 1;
    constexpr uint8_t AttackRelease = 2;
    constexpr uint8_t PunchSub      = 3;
    constexpr uint8_t LinearDecay   = 4;
}

struct FoleyLayerDef {
    uint8_t generator{FoleyGenerator::Noise};
    uint8_t filter{FoleyFilter::None};
    uint8_t envelope{FoleyEnvelope::Exponential};

    float freqStartBase{440.0f};
    float freqStartDev{0.0f};
    float freqEndBase{440.0f};
    float freqEndDev{0.0f};

    float filterCutoffBase{1000.0f};
    float filterCutoffDev{0.0f};
    float filterQBase{1.0f};
    float filterQDev{0.0f};

    float attackSec{0.005f};
    float decayRate{2.0f};
    float dutyCycle{0.5f};

    float weightBase{1.0f};
    float weightDev{0.0f};
};

static constexpr size_t kMaxLayersPerSound = 4;

struct FoleyModalModeDef {
    float freqBase{2640.0f};
    float freqDev{0.05f};
    float decayBase{0.015f};
    float decayDev{0.08f};
    float gain{1.0f};
    float q{10.0f};
};

struct FoleyPeelFrictionDef {
    float durationBase{0.016f};
    float durationDev{0.20f};
    float filterCutoff{7200.0f};
    float gainBase{0.35f};
};

struct FoleyLandingDef {
    float delayBase{0.024f};
    float delayDev{0.20f};
    float thudFreq{320.0f};
    float gainBase{0.50f};
    float doubleTapChance{0.45f};
    float doubleTapSplit{0.011f};
};

struct FoleySoundDef {
    std::string name;
    uint16_t soundId{0};
    bool isCustom{false};

    float durationBase{0.060f};
    float durationDev{0.10f};

    float gainBase{1.0f};
    float gainDev{0.05f};

    float panBase{0.0f};
    float panDev{0.05f};

    size_t numLayers{0};
    std::array<FoleyLayerDef, kMaxLayersPerSound> layers{};

    // Physics-based modal resonance & contact modeling:
    bool hasModalResonators{false};
    size_t numModes{0};
    std::array<FoleyModalModeDef, 4> modes{};
    FoleyPeelFrictionDef peelFriction{};
    FoleyLandingDef landing{};
};

struct FoleySequenceDef {
    std::string name;
    uint16_t sequenceId{0};
    bool isCustom{false};

    int minFlips{6};
    int maxFlips{8};

    float baseGapSec{0.056f};
    float gapDev{0.15f};

    float dealToPlaceDelaySec{0.036f};
    float dealToPlaceDelayDev{0.10f};

    float doubleDropChance{0.25f};
    float doubleDropMinSec{0.008f};
    float doubleDropMaxSec{0.014f};

    float stereoAlternation{0.12f};

    uint16_t introSoundId{FoleySound::Sweep};
    float introGain{0.90f};

    uint16_t interspersedSoundId{FoleySound::Sweep};
    float interspersedChance{0.40f};
    int interspersedMaxCount{3};
};

struct FoleySoundBank {
    PhysicalAcousticParams physicalParams{};
    std::array<FoleySoundDef, FoleySound::MaxCoreSounds> coreSounds{};
    std::vector<FoleySoundDef> customSounds{};
    std::array<FoleySequenceDef, FoleySound::MaxCoreSounds> coreSequences{};
    std::vector<FoleySequenceDef> customSequences{};
    float masterVariance{1.0f};
};

struct SoundSpec {
    SoundBackendType backend{SoundBackendType::BuiltinPhysical};
    uint16_t builtinRoutineId{FoleySound::Snap};
    std::string aliasTargetId;
    FoleySoundDef foleyDef{};
    FoleySequenceDef seqDef{};
    eatsfxr::Params sfxrParams{};
    float defaultGain{1.0f};
    float defaultPitch{1.0f};
};

struct SoundDescriptor {
    SoundHandle handle{kInvalidSoundHandle};
    std::string id;
    std::string displayName;
    std::string description;
    SoundCategory category{SoundCategory::CardFoley};
    bool isGameScoped{false};

    SoundSpec defaultSpec{};
    std::optional<SoundSpec> packSpec{};
    std::optional<SoundSpec> gameSpec{};
    SoundOverride userOverride{};
};

struct ResolvedSoundSlot {
    bool valid{false};
    bool muted{false};
    float gainScale{1.0f};
    float pitchScale{1.0f};
    SoundSpec spec{};
};

struct ResolvedSoundTable {
    std::array<ResolvedSoundSlot, kMaxRegisteredSounds> slots{};
};

enum class AmbienceLayerType : uint8_t {
    NoiseBed = 0,
    StochasticGrains = 1,
    ChirpSpawner = 2,
    OceanWave = 3,
    ClockTick = 4,
    MusicBox = 5,
    GearTrain = 6,
    GearMesh = 7,
    TransitPass = 8,
    ClockworkBird = 9
};

enum class AmbienceNoiseColor : uint8_t {
    White = 0,
    Pink = 1,
    Brown = 2
};

struct AmbienceLayerDef {
    std::string id;
    std::string name;
    AmbienceLayerType type{AmbienceLayerType::NoiseBed};
    AmbienceNoiseColor noiseColor{AmbienceNoiseColor::Pink};
    uint8_t filterType{FoleyFilter::Lowpass};

    float gain{0.35f};
    float defaultLevel{1.0f};        // Authored default mixer slider multiplier (0.0 .. kMaxAmbienceLayerGain)
    float cutoff{1000.0f};
    float q{0.707f};

    float lfoRate{0.0f};
    float lfoDepth{0.0f};
    float ampModDepth{0.0f};

    float rate{8.0f};
    float freqMin{800.0f};
    float freqMax{4000.0f};
    float freqSweep{1.0f};
    float attackSec{0.0f};
    float decaySec{0.020f};
    float stereoSpread{0.5f};
    float detuneCents{22.0f};
    bool tonal{false};

    // Optional 3D Binaural Spatialization (spherical coords around listener: 0 deg = front, -90 = left, +90 = right)
    bool spatialEnabled{false};      // For NoiseBed: false = diffuse stereo, true = 3D localized/drifting
    bool hasExplicitAzSpread{false}; // True if azimuth_spread was authored (otherwise derived from stereo_spread)
    float azimuthDeg{0.0f};          // -180..+180 deg horizontal angle
    float azimuthSpreadDeg{0.0f};    // 0..180 deg random spread (grains) or drift bounds
    float elevationDeg{0.0f};        // -90..+90 deg vertical angle (+ = overhead, - = below)
    float elevationSpreadDeg{0.0f};  // 0..90 deg random vertical spread
    float distanceM{2.5f};           // 0.5..50.0 m reference distance (2.5m = unity gain)
    float distanceSpreadM{0.0f};     // 0..30.0 m random distance variation
    float driftRateHz{0.0f};         // Slow azimuth drift LFO rate for NoiseBed layers (Hz)
    float driftArcDeg{0.0f};         // Azimuth drift excursion (+/- degrees)
    float reverbSend{-1.0f};         // <0 = auto (0 for beds, distance-scaled for grains); 0..1 = explicit send
    bool syncToTransitGobo{false};   // True for TransitPass / sync:"transit" layers locked to TransitGantry gobo

    // Procedural OceanWave parameters (3-layer coupled asymmetric wave synthesis)
    float wavePeriodMin{6.0f};       // Minimum interval between waves (sec)
    float wavePeriodMax{11.0f};      // Maximum interval between waves (sec)
    float waveAttackSec{2.8f};       // Swell build-up duration (sec)
    float waveCrestSec{0.65f};       // Breaking crest duration (sec)
    float waveDecaySec{5.5f};        // Exponential recession duration (sec)
    float waveAmpMin{0.48f};         // Minimum per-wave peak amplitude
    float waveAmpMax{1.0f};          // Maximum per-wave peak amplitude
    float waveFloor{0.09f};          // Subtle continuous distant ocean floor
    float waveStereoDelaySec{0.26f}; // L/R timing offset for shoreline roll (sec)

    float waveRumbleGain{0.72f};     // Layer 1: Deep body & impact weight
    float waveRumbleCutMin{80.0f};   // Rumble LP cutoff at trough (Hz)
    float waveRumbleCutMax{360.0f};  // Rumble LP cutoff at breaking peak (Hz)
    float waveRumbleDensity{115.0f}; // Granular churning impulse density (impulses/sec at peak)

    float waveSurfGain{0.58f};       // Layer 2: Crash & surf wash weight
    float waveSurfCutMin{260.0f};    // Surf LP cutoff at trough (Hz)
    float waveSurfCutMax{2100.0f};   // Surf LP cutoff at crest (Hz)

    float waveFizzGain{0.26f};       // Layer 3: Receding foam fizz weight
    float waveFizzCutHz{3600.0f};    // Fizz HP cutoff (Hz)
    float waveFizzDensity{2200.0f};  // Effervescent micro-bubble impulses/sec at peak
};

enum class SurfaceAcousticMaterial : uint8_t {
    Felt    = 0, // Classic tournament baize
    Wood    = 1, // Painted / lacquered wood table
    Stone   = 2, // Marble / slate slab
    Sand    = 3, // Beach sand (heavily damped, zero cabinet resonance, granular grit)
    Moss    = 4, // Forest floor / moss (soft organic damping)
    Leather = 5, // Leather / cowhide (warm firm matte contact)
    Metal   = 6  // Brushed chrome / metal (crisp bright click & smooth glide)
};

enum class SpaceAcousticPreset : uint8_t {
    NeutralRoom = 0, // Default balanced room (ambience off)
    OpenAir     = 1, // Beach / coast / wind: zero wall reflections, dry open-air EQ
    Woodland    = 2, // Forest / riverbed: mostly open air + very sparse soft distant scatter
    WarmRoom    = 3, // Parlor / fireplace / indoor rain: tight warm early reflections (4-24ms)
    StoneHall   = 4  // Catacombs / vault / dungeon: crisp stone early reflections (6-82ms)
};

struct SpaceAcousticProfile {
    SpaceAcousticPreset preset{SpaceAcousticPreset::NeutralRoom};
    bool hasExplicitOverride{false};
    float openAirAmount{0.0f};      // 0.0 = enclosed, 1.0 = wide open sky
    float reflectionGain{0.0f};     // 0.0 (open air) .. 0.55 (stone hall) early-reflection wet level
    float roomSizeMs{0.0f};         // Early reflection span in ms (0..82)
    float wallDampingHz{5200.0f};   // Lowpass cutoff on early reflected energy
    float airCutoffHz{16500.0f};    // Direct-path air absorption lowpass
    float lowMidCutDb{0.0f};        // Low-shelf cut (<= 0 dB) to strip indoor proximity outdoors
    float reverbDecaySec{0.0f};     // Shared 4-line Hadamard FDN late-reverb RT60 (0.0 = off, 0.2..3.5s)
    float reverbGain{0.0f};         // Shared FDN late-reverb wet return level (0.0..0.85)
    float reverbDampingHz{2400.0f}; // Lowpass damping inside the FDN feedback loop (Hz)
    float foleyLateSend{0.22f};     // How much tabletop card foley feeds the late FDN tail (0.0..1.0)
};

struct MusicSceneEffect {
    bool enabled{false};

    // 1. Source character (pre-wall / playback device)
    float drive{0.0f};              // 0.0..1.0 pre-wall PA / tube soft-compression & saturation
    float bassBoostDb{0.0f};        // -12.0..+12.0 dB low-shelf @ 95 Hz (club sub weight vs thin speaker)

    // 2. Barrier / occlusion transmission (dual-path)
    float wallBassHz{0.0f};         // 0 = disabled; 60..450 Hz 4-pole mono structural wall-bleed path
    float wallBassGain{0.85f};      // 0.0..2.0 level of structural wall-bleed path
    float lowpassHz{20000.0f};      // 180..20000 Hz airborne path lowpass cutoff
    float highpassHz{20.0f};        // 20..6000 Hz airborne path highpass cutoff
    float filterQ{0.707f};          // 0.35..4.0 filter Q resonance
    bool steepLowpass{false};       // true = 4-pole (24 dB/oct) cascaded lowpass on airborne path

    // 3. Dynamic world modulation
    float swellRateHz{0.0f};        // 0 = off; avg stochastic swell events/sec (e.g. door open / wind gust)
    float swellOpenHz{3200.0f};     // Target airborne lowpass cutoff at peak of swell (Hz)
    float swellGainBoost{0.35f};    // Fractional airborne gain boost at peak of swell (0.0..1.5)
    float swellHoldSec{2.2f};       // Mean duration of swell hold (sec)
    float transitDuck{0.0f};        // 0.0..0.9 airborne mid-spill ducking synced to TransitGantry pass

    // 4. 3D placement & shared scene space sends
    float azimuthDeg{0.0f};         // Horizontal 3D placement (-180..+180 deg)
    float elevationDeg{0.0f};       // Vertical 3D placement (-90..+90 deg)
    float distanceM{2.5f};          // Virtual distance in meters (0.8..40.0 m)
    float stereoWidth{1.0f};        // 0.0 = mono point source, 1.0 = full stereo
    float reverbSend{0.0f};         // 0.0..1.5 send to shared Scene Space Bus (early reflections)
    float lateReverbSend{-1.0f};    // <0 = match reverbSend; 0.0..1.5 explicit late FDN tail send
    float gainScale{1.0f};          // 0.1..2.5 loudness trim / makeup gain
};

struct AmbienceEnvDef {
    std::string id{"off"};
    std::string name{"Off"};
    std::string filePath;
    float masterGain{1.0f};
    std::vector<AmbienceLayerDef> layers;
    SpaceAcousticProfile acoustics{};
    MusicSceneEffect musicFx{};
};

struct SoundPackDef {
    std::string id;
    std::string name;
    std::string author;
    std::string description;
    std::string filePath;
    std::string scriptSource;
};

struct MusicTrackDef {
    std::string id{"off"};
    std::string name{"Off"};
    std::string filePath;              // Local filesystem path (if available on disk / VFS)
    std::string remoteUrl;             // Optional relative/remote URL for Web lazy-fetch
    std::string sourceLabel;           // e.g. "Local", "PySolFC", "Web", "Embedded", "Custom"
    std::vector<uint8_t> embeddedData; // Optional raw module bytes decoded from .eats base64
};

enum class MusicPlayMode : uint8_t {
    LoopPlaylist    = 0, // Play selected tracks in order, looping the playlist
    ShufflePlaylist = 1, // Shuffle-bag through selected tracks without immediate repeats
    RepeatOne       = 2  // Loop the active track seamlessly forever
};

struct MusicPlaylistDef {
    std::string id;
    std::string name;
    std::string description;
    std::string filePath;
    MusicPlayMode defaultMode{MusicPlayMode::LoopPlaylist};
    std::vector<std::string> tracks;
};

/**
 * Real-Time Multi-Modal Procedural Card & Solitaire Foley Synthesizer.
 * Built on miniaudio with zero sample dependencies: physically synthesizes
 * parchment micro-friction via sparse Velvet Noise micro-impulses, sub-ms Dirac
 * edge transients with comb aperture dispersion, cardboard deflection, and table landings.
 * Fully configurable via declarative Eatscript (.eats) files with bounded organic variance.
 */
class AudioFoleyEngine {
public:
    AudioFoleyEngine();
    ~AudioFoleyEngine();

    bool init(bool enableHardwareDevice = true);
    void shutdown();

    void triggerSound(uint16_t soundId, float intensity = 1.0f, float pan = 0.0f, float pitchScale = 1.0f,
                      float posY = 0.55f, float posZ = 0.0f);
    bool triggerSoundById(std::string_view idOrAlias, float intensity = 1.0f, float pan = 0.0f, float pitchScale = 1.0f,
                          float posY = 0.55f, float posZ = 0.0f);

    // Unified Sound Registry API (semantic IDs, pack/game overrides, user customization)
    [[nodiscard]] SoundHandle resolveSoundHandle(std::string_view idOrAlias) const;
    [[nodiscard]] std::string canonicalSoundId(std::string_view idOrAlias) const;
    SoundHandle registerSound(const SoundDescriptor& desc);
    void registerSoundAlias(const std::string& alias, const std::string& canonicalId);
    bool setPackSoundSpec(std::string_view idOrAlias, const SoundSpec& spec);
    void clearPackSoundSpecs();
    SoundHandle setGameSoundSpec(const std::string& id, const SoundSpec& spec,
                                 const std::string& displayName = "",
                                 const std::string& description = "",
                                 SoundCategory category = SoundCategory::GameCustom);
    void clearGameScopedSounds();
    void setSoundOverride(const std::string& canonicalId, const SoundOverride& ov);
    void applySoundOverrides(const std::unordered_map<std::string, SoundOverride>& overrides);
    void resetSoundOverrides();
    [[nodiscard]] std::vector<SoundDescriptor> listRegisteredSounds(std::optional<SoundCategory> filter = std::nullopt) const;
    [[nodiscard]] std::optional<SoundDescriptor> getSoundDescriptor(std::string_view idOrAlias) const;
    [[nodiscard]] static std::vector<SoundDescriptor> registeredSoundsSnapshot(std::optional<SoundCategory> filter = std::nullopt);

    void registerSfxrPreset(const std::string& name, const eatsfxr::Params& params);
    void clearSfxrPresets();
    bool triggerSfxr(const std::string& name, float intensity = 1.0f, float pan = 0.0f, float pitchScale = 1.0f);
    void triggerSfxrParams(const eatsfxr::Params& params, float intensity = 1.0f, float pan = 0.0f, float pitchScale = 1.0f);
    void mixSamples(float* outInterleavedStereo, uint32_t frameCount, uint32_t sampleRate = 48000) noexcept;

    // External narration / voice-over WAV & PCM playback (mixed cleanly on the audio thread)
    bool playVoiceWav(const std::string& wavPath, float gain = 1.0f);
    bool playVoicePcm(std::vector<float> stereoInterleaved48k, float gain = 1.0f);
    void stopVoiceWav();
    [[nodiscard]] bool isVoicePlaying() const noexcept { return voiceWavActive_.load(std::memory_order_acquire); }

    // Eatscript (.eats) sound pack configuration API
    bool loadFromEatsFile(const std::string& filePath);
    bool loadFromEatsScript(const std::string& script);
    void resetToDefaults();

    void setPhysicalParams(const PhysicalAcousticParams& params);
    [[nodiscard]] PhysicalAcousticParams getPhysicalParams() const noexcept;
    void applyPreset(const std::string& presetName);

    void setShufflePreference(ShuffleStyle style) noexcept { shuffleStyle_.store(style, std::memory_order_relaxed); }
    ShuffleStyle getShufflePreference() const noexcept { return shuffleStyle_.load(std::memory_order_relaxed); }

    void setFoleyVolume(float vol) noexcept { foleyVolume_.store(std::clamp(vol, 0.0f, 1.0f), std::memory_order_relaxed); }
    [[nodiscard]] float getFoleyVolume() const noexcept { return foleyVolume_.load(std::memory_order_relaxed); }
    void setMasterVolume(float vol) noexcept { setFoleyVolume(vol); }
    [[nodiscard]] float getMasterVolume() const noexcept { return getFoleyVolume(); }

    void setMasterVariance(float v) noexcept { masterVariance_.store(std::clamp(v, 0.0f, 3.0f), std::memory_order_relaxed); }
    [[nodiscard]] float getMasterVariance() const noexcept { return masterVariance_.load(std::memory_order_relaxed); }

    void setMuted(bool m) noexcept { muted_.store(m, std::memory_order_relaxed); }
    [[nodiscard]] bool isMuted() const noexcept { return muted_.load(std::memory_order_relaxed); }

    // Master output transition fade (smoothly ducks to silence before heavy preset loads and fades back in)
    void setTransitionFade(float targetGain, float durationSec = 0.12f) noexcept {
        const float clampedTarget = std::clamp(targetGain, 0.0f, 1.0f);
        const float clampedDur = std::max(0.005f, durationSec);
        transitionFadeDuration_.store(clampedDur, std::memory_order_relaxed);
        if (clampedTarget > 0.0005f) {
            transitionSilenceCallbacks_.store(0u, std::memory_order_relaxed);
        }
        transitionFadeTarget_.store(clampedTarget, std::memory_order_release);
    }
    void fadeOutAudio(float durationSec = 0.12f) noexcept { setTransitionFade(0.0f, durationSec); }
    void fadeInAudio(float durationSec = 0.24f) noexcept { setTransitionFade(1.0f, durationSec); }
    [[nodiscard]] float getTransitionFadeGain() const noexcept {
        return transitionFadeGainObserved_.load(std::memory_order_acquire);
    }
    [[nodiscard]] bool isTransitionFadedOut() const noexcept {
        if (!initialized_ || !maDevicePtr_ || muted_.load(std::memory_order_relaxed)) {
            return true;
        }
#if defined(__EMSCRIPTEN__)
        constexpr uint32_t kRequiredSilentCallbacks = 2u;
#else
        constexpr uint32_t kRequiredSilentCallbacks = 1u;
#endif
        return transitionFadeTarget_.load(std::memory_order_acquire) <= 0.0005f &&
               transitionFadeGainObserved_.load(std::memory_order_acquire) <= 0.0005f &&
               transitionSilenceCallbacks_.load(std::memory_order_acquire) >= kRequiredSilentCallbacks;
    }

    // Procedural Environmental Ambience API (/ambience/*.eats)
    bool loadAmbienceFromEatsFile(const std::string& filePath);
    bool loadAmbienceFromEatsScript(const std::string& script);
    bool setAmbience(const std::string& envId);
    void clearAmbience();
    [[nodiscard]] std::string getActiveAmbienceId() const { return activeAmbienceId_; }

    void setAmbienceVolume(float vol) noexcept { ambienceVolume_.store(std::clamp(vol, 0.0f, 1.0f), std::memory_order_relaxed); }
    [[nodiscard]] float getAmbienceVolume() const noexcept { return ambienceVolume_.load(std::memory_order_relaxed); }

    // Per-Layer Ambience Mixer (lock-free relative gain multipliers, 0.0 = muted, 1.0 = authored default, up to 1.5 = boost)
    static constexpr size_t kMaxAmbienceLayers = 12;
    static constexpr float kMaxAmbienceLayerGain = 1.5f;
    void setAmbienceLayerGain(size_t layerIndex, float multiplier) noexcept;
    bool setAmbienceLayerGainByName(const std::string& layerNameOrId, float multiplier) noexcept;
    [[nodiscard]] int findAmbienceLayerIndex(const std::string& layerNameOrId) const noexcept;
    [[nodiscard]] float getAmbienceLayerGain(size_t layerIndex) const noexcept;
    void resetAmbienceLayerGains() noexcept;
    void setAmbienceRateScale(float scale) noexcept { ambienceRateScale_.store(std::clamp(scale, 0.0f, 3.0f), std::memory_order_relaxed); }
    [[nodiscard]] float getAmbienceRateScale() const noexcept { return ambienceRateScale_.load(std::memory_order_relaxed); }

    // Transit Gantry Gobo Audio Sync (lock-free; drives TransitPass ambience layers in phase with overhead monorail)
    void setTransitGoboState(bool active, float cyclePhase, float passWindow = 0.08f) noexcept {
        transitGoboActive_.store(active, std::memory_order_relaxed);
        transitCyclePhase_.store(cyclePhase, std::memory_order_relaxed);
        transitPassWindow_.store(std::clamp(passWindow, 0.01f, 0.45f), std::memory_order_relaxed);
    }
    [[nodiscard]] bool activeAmbienceSupportsTransitSync() const noexcept;
    void applyAmbienceLayerOverrides(const std::unordered_map<std::string, float>& overrides);
    [[nodiscard]] static const AmbienceEnvDef* findAmbience(const std::string& envId);

    // Tabletop Surface Acoustic Material (driven by active background theme)
    void setSurfaceMaterial(SurfaceAcousticMaterial mat) noexcept { surfaceMaterial_.store(mat, std::memory_order_relaxed); }
    void setSurfaceMaterialFromTheme(const std::string& themeSlug) noexcept;
    [[nodiscard]] SurfaceAcousticMaterial getSurfaceMaterial() const noexcept { return surfaceMaterial_.load(std::memory_order_relaxed); }
    static SpaceAcousticProfile spaceAcousticsForPreset(SpaceAcousticPreset preset) noexcept;
    static SpaceAcousticProfile inferSpaceAcoustics(const std::string& envId) noexcept;

    void setSoundPackId(const std::string& packId);
    [[nodiscard]] std::string getSoundPackId() const { return activeSoundPackId_; }

    // Dynamic Registries for Sound Packs & Ambience Environments
    static void scanSoundPacks(const std::string& dir = "sounds");
    static void registerSoundPack(const SoundPackDef& def);
    [[nodiscard]] static const std::vector<SoundPackDef>& availableSoundPacks();

    static void scanAmbiences(const std::string& dir = "ambience");
    static void registerAmbience(const AmbienceEnvDef& def);
    [[nodiscard]] static const std::vector<AmbienceEnvDef>& availableAmbiences();
    static bool parseAmbienceDict(const eatsbits::eatscript::Value& d, AmbienceEnvDef& outEnv);

    // Tracker / MOD Background Music API (.mod, .xm, .it, .s3m via libxmp-lite)
    // Lazy-loaded on demand; automatically scans local /music and existing PySolFC music paths.
    bool loadMusicFromMemory(const void* data, size_t size, const std::string& trackId = "custom",
                             const std::string& displayName = "");
    bool loadMusicFromFile(const std::string& filePath, const std::string& trackId = "");
    bool setMusic(const std::string& trackId);
    void stopMusic();
    [[nodiscard]] std::string getActiveMusicId() const { return activeMusicId_; }
    [[nodiscard]] std::string getActiveMusicTitle() const { return activeMusicTitle_; }
    [[nodiscard]] bool isMusicPlaying() const noexcept { return musicPlaying_.load(std::memory_order_relaxed); }

    void setMusicVolume(float vol) noexcept { musicVolume_.store(std::clamp(vol, 0.0f, 1.0f), std::memory_order_relaxed); }
    [[nodiscard]] float getMusicVolume() const noexcept { return musicVolume_.load(std::memory_order_relaxed); }

    // Multi-track playlist & auto-advance (audio-thread safe: call updateMusicPlayback() once per frame)
    void setMusicPlaylist(const std::vector<std::string>& trackIds);
    [[nodiscard]] const std::vector<std::string>& getMusicPlaylist() const { return musicPlaylist_; }
    void setMusicPlayMode(MusicPlayMode mode);
    [[nodiscard]] MusicPlayMode getMusicPlayMode() const noexcept { return musicPlayMode_; }
    bool nextMusicTrack();
    bool prevMusicTrack();
    void updateMusicPlayback();

    static void scanMusicTracks(const std::string& dir = "music");
    static void registerMusicTrack(const MusicTrackDef& def);
    [[nodiscard]] static const std::vector<MusicTrackDef>& availableMusicTracks();
    [[nodiscard]] static const MusicTrackDef* findMusicTrack(const std::string& trackId);
    [[nodiscard]] static bool isTrackerMusicExtension(const std::string& extOrPath);

    // Named Music Playlists (authored in .eats packages via sol.define_playlist)
    static void registerMusicPlaylist(const MusicPlaylistDef& def);
    [[nodiscard]] static const std::vector<MusicPlaylistDef>& availableMusicPlaylists();
    [[nodiscard]] static const MusicPlaylistDef* findMusicPlaylist(const std::string& playlistId);
    bool applyMusicPlaylistPreset(const std::string& playlistId, bool startPlaying = true);

    struct BiquadCoeffs {
        float b0{1.0f}, b1{0.0f}, b2{0.0f};
        float a1{0.0f}, a2{0.0f};
    };

    struct BiquadFilter {
        BiquadCoeffs c;
        float x1{0.0f}, x2{0.0f};
        float y1{0.0f}, y2{0.0f};

        inline float process(float in) noexcept {
            float out = c.b0 * in + c.b1 * x1 + c.b2 * x2 - c.a1 * y1 - c.a2 * y2;
            x2 = x1;
            x1 = in;
            y2 = y1;
            y1 = out;
            return out;
        }

        void reset() noexcept {
            x1 = x2 = y1 = y2 = 0.0f;
        }
    };

    enum class VoiceType : uint8_t {
        Snap,
        Slide,
        Drop,
        SpectreWhisper,
        CustomDSP,
        ModalCard,
        PeelFriction,
        ShuffleRiffle,
        MagicTine,
        Tap,
        Drag,
        Streak,
        EatSfxr
    };

private:
    struct VoiceLayer {
        bool active{false};
        uint8_t generator{FoleyGenerator::Noise};
        uint8_t filterType{FoleyFilter::None};
        uint8_t envelope{FoleyEnvelope::Exponential};

        float phase{0.0f};
        float fStart{440.0f};
        float fEnd{440.0f};
        float dutyCycle{0.5f};

        float attackSec{0.005f};
        float decayRate{2.0f};
        float weight{1.0f};

        BiquadFilter filter;
    };

    struct Voice {
        bool active{false};
        VoiceType type{VoiceType::Snap};
        uint16_t soundId{0};
        bool isCustomDSP{false};

        float delaySec{0.0f};
        float ageSec{0.0f};
        float durationSec{0.045f};
        float intensity{1.0f};
        float pitchMod{1.0f};
        float pan{0.0f}; // -1.0 left to +1.0 right (board X)
        float posY{0.55f}; // 0.0 top/far edge to 1.0 bottom/near edge
        float posZ{0.0f};  // 0.0 resting on table to 1.0 lifted/arcing high
        float gainL{0.5f};
        float gainR{0.5f};

        // 3D Binaural / Table Spatializer state (micro-ITD + far-ear head shadow + distance air roll-off)
        static constexpr size_t kItdBufferSize = 32; // Up to ~0.66ms at 48kHz
        std::array<float, kItdBufferSize> itdBuf{};
        uint8_t itdWriteIdx{0};
        uint8_t itdDelaySamples{0};
        bool itdDelayRight{false};
        float headShadowAlpha{1.0f};
        float headShadowLp{0.0f};
        float distAirAlpha{1.0f};
        float distAirLp{0.0f};

        // Sweep state & control-rate sub-counter for DSP efficiency
        uint8_t subCounter{0};
        float triFreq{1760.0f};
        float triFreqStep{1.0f};
        float diracFreq{9400.0f};
        float diracFreqStep{1.0f};
        float dropFreq{220.0f};
        float dropFreqStep{1.0f};
        float slideFreq{3400.0f};
        float slideFreqStep{1.0f};

        // Custom DSP layers
        uint8_t numLayers{0};
        uint8_t sfxrSlot{0};
        std::array<VoiceLayer, kMaxLayersPerSound> layers{};

        // Physical Velvet/Dirac modeling state
        float phaseTri{0.0f};
        float phaseDirac{0.0f};
        float phaseSine{0.0f};
        float phaseBody{0.0f};
        float phaseThud{0.0f};

        float velvetIdx{0.0f};
        float velvetPlaybackRate{1.0f};
        float grainIdx{0.0f};
        float grainPlaybackRate{1.35f};
        float continuousIdx{0.0f};

        // Flanger / Comb dispersion delay line (circular buffer)
        static constexpr size_t kCombBufferSize = 256;
        std::array<float, kCombBufferSize> combBuffer{};
        size_t combWriteIdx{0};
        float combDelaySamples{8.64f};
        float lfoPhase{0.0f};

        // Multi-modal biquad filters
        BiquadFilter biquad1; // Snap: felt cutoff / Slide: primary BP / Drop: slap BP / Spectre: bandpass / Modal: Mode 1
        BiquadFilter biquad2; // Snap: snap BP / Slide: felt cutoff / Modal: Mode 2
        BiquadFilter biquad3; // Snap: air shelf / Slide: grain HP / Modal: Mode 3
        BiquadFilter biquad4; // Snap: dirac HP / Slide: grain shelf / Modal: Mode 4
        BiquadFilter biquad5; // Snap: 2nd felt lowpass / Modal: Felt acoustic radiation lowpass

        std::array<float, 4> modeGains{1.0f, 1.0f, 1.0f, 1.0f};
        bool impulseInjected{false};

        // High-order LPC-16 all-pole filter state for authentic paper cardstock resonance
        std::array<float, 16> lpcHistory{};
        uint8_t lpcIdx{0};

        // Dynamic PhISEM shuffle riffle particle cascade
        struct RiffleSnap {
            float timeSec{0.0f};
            float amplitude{0.0f};
            float pitchMod{1.0f};
        };
        static constexpr size_t kMaxRiffleSnaps = 24;
        std::array<RiffleSnap, kMaxRiffleSnaps> riffleSnaps{};
        uint8_t numRiffleSnaps{0};
        float snapEnv{0.0f};
        float prevLfoPhase{0.0f};
        uint8_t snapIdx{0};
        uint8_t shuffleMode{0}; // 0 = soft, 1 = loud

        // Slide envelope state (true = accelerating deal swipe swell, false = regular ease slide)
        bool isDealSwell{false};

        // Drop physical touchdown contact parameters
        float dropSplitSec{0.0095f};
        float dropEdgeGain{0.95f};
        float dropSlapGain{1.10f};
        float dropKnockGain{0.45f};
        float dropThudGain{0.16f};

        // Card Tap physical parameters (modeled from cardsounds/card-tap.wav)
        float tapLengthScale{1.0f};
        float tapBounceDelaySec{0.0023f};
        float tapBounceGain{0.22f};
        float tapBodyGain{0.24f};
        float tapThumpGain{0.14f};

        void reset() noexcept {
            active = false;
            type = VoiceType::Snap;
            soundId = 0;
            isCustomDSP = false;
            isDealSwell = false;
            snapEnv = 0.0f;
            prevLfoPhase = 0.0f;
            snapIdx = 0;
            shuffleMode = 0;
            numRiffleSnaps = 0;
            dropSplitSec = 0.0095f;
            dropEdgeGain = 0.95f;
            dropSlapGain = 1.10f;
            dropKnockGain = 0.45f;
            dropThudGain = 0.16f;
            tapLengthScale = 1.0f;
            tapBounceDelaySec = 0.0023f;
            tapBounceGain = 0.22f;
            tapBodyGain = 0.24f;
            tapThumpGain = 0.14f;
            lpcHistory.fill(0.0f);
            lpcIdx = 0;
            delaySec = 0.0f;
            ageSec = 0.0f;
            durationSec = 0.045f;
            intensity = 1.0f;
            pitchMod = 1.0f;
            pan = 0.0f;
            posY = 0.55f;
            posZ = 0.0f;
            gainL = 0.5f;
            gainR = 0.5f;
            itdBuf.fill(0.0f);
            itdWriteIdx = 0;
            itdDelaySamples = 0;
            itdDelayRight = false;
            headShadowAlpha = 1.0f;
            headShadowLp = 0.0f;
            distAirAlpha = 1.0f;
            distAirLp = 0.0f;
            subCounter = 0;
            triFreq = 1760.0f;
            triFreqStep = 1.0f;
            diracFreq = 9400.0f;
            diracFreqStep = 1.0f;
            dropFreq = 220.0f;
            dropFreqStep = 1.0f;
            slideFreq = 3400.0f;
            slideFreqStep = 1.0f;
            phaseTri = phaseDirac = phaseSine = phaseBody = phaseThud = 0.0f;
            velvetIdx = grainIdx = continuousIdx = 0.0f;
            velvetPlaybackRate = 1.0f;
            grainPlaybackRate = 1.35f;
            combBuffer.fill(0.0f);
            combWriteIdx = 0;
            combDelaySamples = 8.64f;
            lfoPhase = 0.0f;
            numLayers = 0;
            modeGains.fill(1.0f);
            impulseInjected = false;
            biquad1.reset();
            biquad2.reset();
            biquad3.reset();
            biquad4.reset();
            biquad5.reset();
            for (auto& l : layers) {
                l.active = false;
                l.phase = 0.0f;
                l.filter.reset();
            }
        }
    };

    struct TriggerCmd {
        uint16_t soundId{0};
        float intensity{1.0f};
        float pan{0.0f};
        float pitchScale{1.0f};
        float posY{0.55f};
        float posZ{0.0f};
    };

    void allocateVoice(const Voice& v) noexcept;
    void handleTrigger(uint16_t soundId, float intensity, float pan, float sampleRate,
                       float pitchScale = 1.0f, float posY = 0.55f, float posZ = 0.0f) noexcept;
    uint32_t nextRng() noexcept {
        rngState_ ^= rngState_ << 13;
        rngState_ ^= rngState_ >> 17;
        rngState_ ^= rngState_ << 5;
        return rngState_;
    }
    float nextNoise() noexcept {
        return static_cast<float>(static_cast<int32_t>(nextRng())) * (1.0f / 2147483648.0f);
    }

    void regenerateVelvetBuffer(float density, float sampleRate = 48000.0f);
    void generateContinuousNoise(float sampleRate = 48000.0f);

    void populateDefaultBank(FoleySoundBank& bank);

    static constexpr int kMaxVoices = 64;
    std::array<Voice, kMaxVoices> voices_{};

    // Lock-free single-producer single-consumer ring buffer for triggers
    static constexpr size_t kQueueCapacity = 64;
    std::array<TriggerCmd, kQueueCapacity> cmdQueue_{};
    std::atomic<uint32_t> writeIdx_{0};
    std::atomic<uint32_t> readIdx_{0};
    std::mutex cmdWriteMutex_;

    // Wait-free RT audio epoch (odd while mixSamples() is executing, even otherwise)
    // paired with writer-side recursive mutex to prevent double-buffer ABA / UAF.
    std::atomic<uint32_t> audioCallbackEpoch_{0};
    std::recursive_mutex bankWriteMutex_;
    uint32_t lastBankSwapEpoch_{0};
    uint32_t lastVelvetSwapEpoch_{0};
    uint32_t lastAmbienceSwapEpoch_{0};
    void waitForAudioEpochSafe(uint32_t lastSwapEpoch) const noexcept {
        if ((lastSwapEpoch & 1u) == 0u) return;
        while (audioCallbackEpoch_.load(std::memory_order_acquire) == lastSwapEpoch) {
            std::this_thread::yield();
        }
    }

    // Double-buffered SoundBank for wait-free hot reloading
    std::array<FoleySoundBank, 2> soundBanks_{};
    std::atomic<uint32_t> activeBankIndex_{0};

    // Unified Sound Registry + wait-free double-buffered ResolvedSoundTable
    mutable std::recursive_mutex soundRegistryMutex_;
    std::vector<SoundDescriptor> soundDescriptors_;
    std::unordered_map<std::string, SoundHandle> soundIdToHandle_;
    std::unordered_map<std::string, std::string> soundAliases_;
    std::unordered_map<std::string, SoundOverride> userSoundOverrides_;
    std::array<ResolvedSoundTable, 2> resolvedSoundTables_{};
    std::atomic<uint32_t> activeSoundTableIdx_{0};
    uint32_t lastSoundTableSwapEpoch_{0};
    void initBuiltinSoundRegistry();
    void rebuildResolvedSoundTable();

    static constexpr size_t kNoiseBufferSize = 96000; // 2.0s at 48kHz
    std::array<std::vector<float>, 2> velvetNoiseBuffers_;
    std::atomic<uint32_t> activeVelvetIdx_{0};
    std::vector<float> continuousNoiseBuffer_;
    size_t continuousNoiseReadIdx_{0};

    std::atomic<ShuffleStyle> shuffleStyle_{ShuffleStyle::Soft};
    std::atomic<float> foleyVolume_{0.85f};
    std::atomic<float> masterVariance_{1.0f};
    std::atomic<bool> muted_{false};
    std::atomic<float> transitionFadeTarget_{1.0f};
    std::atomic<float> transitionFadeDuration_{0.12f};
    std::atomic<float> transitionFadeGainObserved_{1.0f};
    std::atomic<uint32_t> transitionSilenceCallbacks_{0};
    float transitionFadeGain_{1.0f};
    std::atomic<float> ambienceVolume_{0.55f};
    std::atomic<SurfaceAcousticMaterial> surfaceMaterial_{SurfaceAcousticMaterial::Felt};
    std::string activeSoundPackId_{"default"};
    std::string activeAmbienceId_{"off"};

    // Unified Shared Scene Space Bus: Early-Reflection Velvet-Noise FIR + 4-Line Hadamard FDN Late Reverb
    // (audio-thread only, zero heap allocations; Foley, Ambience, and Music all send into one shared space)
    static constexpr size_t kSpaceChunkFrames = 512;
    static constexpr size_t kEarlyReflBufferSize = 4096; // ~85ms at 48kHz, fits in L1 cache
    static constexpr size_t kMaxEarlyReflTaps = 20;
    static constexpr size_t kFdnBufferSize = 4096;       // 4 lines x 4096 floats = 64 KB (L2-resident)
    struct EarlyReflTap {
        uint16_t delaySamples{1};
        float gainL{0.0f};
        float gainR{0.0f};
    };
    std::array<float, kSpaceChunkFrames> spaceEarlySendL_{};
    std::array<float, kSpaceChunkFrames> spaceEarlySendR_{};
    std::array<float, kSpaceChunkFrames> spaceLateSendL_{};
    std::array<float, kSpaceChunkFrames> spaceLateSendR_{};
    std::array<float, kEarlyReflBufferSize> earlyReflBufL_{};
    std::array<float, kEarlyReflBufferSize> earlyReflBufR_{};
    size_t earlyReflWriteIdx_{0};
    std::array<EarlyReflTap, kMaxEarlyReflTaps> earlyReflTaps_{};
    uint8_t numEarlyReflTaps_{0};
    float earlyReflWetGain_{0.0f};
    float earlyReflDampAlpha_{0.35f};
    float earlyReflLpL_{0.0f};
    float earlyReflLpR_{0.0f};
    struct SharedFdnState {
        std::array<std::array<float, kFdnBufferSize>, 4> lines{};
        std::array<uint16_t, 4> delays{1129, 1511, 2027, 2713};
        std::array<float, 4> fbGains{0.0f, 0.0f, 0.0f, 0.0f};
        std::array<float, 4> dampLp{0.0f, 0.0f, 0.0f, 0.0f};
        std::array<float, 4> dcHpX{0.0f, 0.0f, 0.0f, 0.0f};
        std::array<float, 4> dcHpY{0.0f, 0.0f, 0.0f, 0.0f};
        size_t writeIdx{0};
        float dampAlpha{0.30f};
        float wetGain{0.0f};
        float foleyLateSend{0.22f};
        bool active{false};
        void reset() noexcept {
            for (auto& l : lines) l.fill(0.0f);
            dampLp.fill(0.0f);
            dcHpX.fill(0.0f);
            dcHpY.fill(0.0f);
            writeIdx = 0;
        }
    } sharedFdn_{};
    float directAirAlpha_{1.0f};
    float directAirLpL_{0.0f};
    float directAirLpR_{0.0f};
    bool directLowShelfActive_{false};
    BiquadFilter directLowShelfL_{};
    BiquadFilter directLowShelfR_{};
    uint32_t lastAcousticGen_{0xFFFFFFFFu};
    bool lastAcousticEnabled_{false};
    float lastAcousticSampleRate_{0.0f};
    float currentOpenAirAmount_{0.0f};
    float currentTriggerPosY_{0.55f};
    float currentTriggerPosZ_{0.0f};
    void rebuildSpaceAcoustics(const SpaceAcousticProfile& prof, float sampleRate) noexcept;

    // Double-buffered Procedural Ambience state (single miniaudio thread, zero-lock swap)
    static constexpr size_t kMaxAmbienceGrains = 36;
    static constexpr size_t kAmbItdBufferSize = 64; // Up to ~1.33ms at 48kHz / ~0.66ms at 96kHz

    struct AmbienceSpatialState {
        std::array<float, kAmbItdBufferSize> itdBuf{};
        uint8_t itdWriteIdx{0};
        float itdDelaySamples{0.0f};
        bool itdDelayRight{false};
        float gainL{0.707f};
        float gainR{0.707f};
        float distAtten{1.0f};
        float headShadowAlpha{1.0f};
        float headShadowLp{0.0f};
        float airAlpha{1.0f};
        float airLp{0.0f};
        float elevTilt{0.0f};
        float prevSample{0.0f};
        float reverbSend{0.0f};

        void reset() noexcept {
            itdBuf.fill(0.0f);
            itdWriteIdx = 0;
            itdDelaySamples = 0.0f;
            itdDelayRight = false;
            gainL = 0.707f;
            gainR = 0.707f;
            distAtten = 1.0f;
            headShadowAlpha = 1.0f;
            headShadowLp = 0.0f;
            airAlpha = 1.0f;
            airLp = 0.0f;
            elevTilt = 0.0f;
            prevSample = 0.0f;
            reverbSend = 0.0f;
        }
    };

    struct AmbienceBedState {
        float pinkL0{0.0f}, pinkL1{0.0f}, pinkL2{0.0f};
        float pinkR0{0.0f}, pinkR1{0.0f}, pinkR2{0.0f};
        float brownL{0.0f}, brownR{0.0f};
        float lfoPhase1{0.0f};
        float lfoPhase2{0.0f};
        float lfoVal{0.0f};
        float lfoStep{0.0f};
        float driftPhase1{0.0f};
        float driftPhase2{0.0f};
        uint8_t subCounter{0};
        bool spatialInitialized{false};
        int64_t lastClockBeat{0};
        float stepTimerSec{0.0f};
        uint32_t musicBoxStep{0};
        uint8_t chimePendingCount{0};
        uint8_t chimePlayedCount{0};
        uint8_t chimeHourStrikes{0};
        float chimeTimerSec{0.0f};
        float gearChugEnv{0.0f};
        float gearClackEnv{0.0f};
        float gearThumpEnv{0.0f};
        float gearThumpPhase{0.0f};
        float gearThumpFreq{155.0f};
        float gearStepAccent{1.0f};
        float gearStepPitch{1.0f};
        float gearOutLp1{0.0f};
        BiquadFilter filterL;
        BiquadFilter filterR;
        BiquadFilter gearOutLp;
        AmbienceSpatialState spatial;
        void reset() noexcept {
            pinkL0 = pinkL1 = pinkL2 = 0.0f;
            pinkR0 = pinkR1 = pinkR2 = 0.0f;
            brownL = brownR = 0.0f;
            lfoPhase1 = lfoPhase2 = 0.0f;
            lfoVal = lfoStep = 0.0f;
            driftPhase1 = driftPhase2 = 0.0f;
            subCounter = 0;
            spatialInitialized = false;
            lastClockBeat = 0;
            stepTimerSec = 0.0f;
            musicBoxStep = 0;
            chimePendingCount = 0;
            chimePlayedCount = 0;
            chimeHourStrikes = 0;
            chimeTimerSec = 0.0f;
            gearChugEnv = 0.0f;
            gearClackEnv = 0.0f;
            gearThumpEnv = 0.0f;
            gearThumpPhase = 0.0f;
            gearThumpFreq = 155.0f;
            gearStepAccent = 1.0f;
            gearStepPitch = 1.0f;
            gearOutLp1 = 0.0f;
            filterL.reset();
            filterR.reset();
            gearOutLp.reset();
            spatial.reset();
        }
    };

    struct AmbienceWaveSlot {
        bool active{false};
        float ageSec{0.0f};
        float attackSec{2.8f};
        float crestSec{0.65f};
        float decaySec{5.5f};
        float peakAmp{0.8f};
        float stereoOffsetSec{0.25f}; // >0: L leads R; <0: R leads L
    };

    struct AmbienceWaveState {
        static constexpr size_t kNumSlots = 2;
        std::array<AmbienceWaveSlot, kNumSlots> slots{};
        float nextWaveTimerSec{0.0f};
        bool initialized{false};
        uint8_t subCounter{0};

        // Stereo-decorrelated noise & granular impulse states
        float pinkL0{0.0f}, pinkL1{0.0f}, pinkL2{0.0f};
        float pinkR0{0.0f}, pinkR1{0.0f}, pinkR2{0.0f};
        float brownL{0.0f}, brownR{0.0f};
        float churnL{0.0f}, churnR{0.0f};
        float rumbleDcL{0.0f}, rumbleDcR{0.0f};
        float surfHpL{0.0f}, surfHpR{0.0f};
        float fizzImpL{0.0f}, fizzImpR{0.0f};
        float fizzAirL{0.0f}, fizzAirR{0.0f};
        BiquadFilter fizzShimmL, fizzShimmR;

        // Control-rate interpolated sub-envelopes (L & R)
        float envRumbleL{0.0f}, envRumbleStepL{0.0f};
        float envRumbleR{0.0f}, envRumbleStepR{0.0f};
        float envSurfL{0.0f},   envSurfStepL{0.0f};
        float envSurfR{0.0f},   envSurfStepR{0.0f};
        float envFizzL{0.0f},   envFizzStepL{0.0f};
        float envFizzR{0.0f},   envFizzStepR{0.0f};

        // 3 parallel stereo filter banks (updated at 32-sample control rate)
        BiquadFilter rumbleLpL, rumbleLpR;
        BiquadFilter surfLpL, surfLpR;
        BiquadFilter fizzHpL, fizzHpR;

        void reset() noexcept {
            for (auto& s : slots) {
                s = AmbienceWaveSlot{};
            }
            nextWaveTimerSec = 0.0f;
            initialized = false;
            subCounter = 0;
            pinkL0 = pinkL1 = pinkL2 = 0.0f;
            pinkR0 = pinkR1 = pinkR2 = 0.0f;
            brownL = brownR = 0.0f;
            churnL = churnR = 0.0f;
            rumbleDcL = rumbleDcR = 0.0f;
            surfHpL = surfHpR = 0.0f;
            fizzImpL = fizzImpR = 0.0f;
            fizzAirL = fizzAirR = 0.0f;
            envRumbleL = envRumbleStepL = 0.0f;
            envRumbleR = envRumbleStepR = 0.0f;
            envSurfL = envSurfStepL = 0.0f;
            envSurfR = envSurfStepR = 0.0f;
            envFizzL = envFizzStepL = 0.0f;
            envFizzR = envFizzStepR = 0.0f;
            rumbleLpL.reset();
            rumbleLpR.reset();
            surfLpL.reset();
            surfLpR.reset();
            fizzHpL.reset();
            fizzHpR.reset();
            fizzShimmL.reset();
            fizzShimmR.reset();
        }
    };

    struct AmbienceGrain {
        bool active{false};
        bool tonal{false};
        bool isChirp{false};
        bool isTine{false};
        bool isMetalClick{false};
        bool isClockworkBird{false};
        bool useTineFilter{false};
        float tinePhase2{0.0f};
        float tinePhase3{0.0f};
        float tinePhase4{0.0f};
        float tineDetunePhase{0.0f};
        float delaySec{0.0f};
        float ageSec{0.0f};
        float attackSec{0.0f};
        float durationSec{0.02f};
        float decayRate{1.0f};
        float env{1.0f};
        float envDecayMult{1.0f};
        float phase{0.0f};
        float freq{1000.0f};
        float freqMult{1.0f};
        float filterQ{1.0f};
        uint8_t subCounter{0};
        float chirpModPhase{0.0f};
        float chirpModRate{18.0f};
        float chirpModDepth{0.15f};
        float amp{0.5f};
        BiquadFilter filter;
        AmbienceSpatialState spatial;
    };

    std::array<AmbienceEnvDef, 2> ambienceBanks_{};
    std::atomic<uint32_t> activeAmbienceBankIdx_{0};
    std::atomic<uint32_t> ambienceGeneration_{0};
    std::atomic<bool> ambienceEnabled_{false};
    uint32_t lastObservedAmbienceGen_{0};
    float ambienceFadeGain_{0.0f};
    std::array<AmbienceBedState, kMaxAmbienceLayers> ambienceBedStates_{};
    std::array<AmbienceWaveState, kMaxAmbienceLayers> ambienceWaveStates_{};
    std::array<AmbienceGrain, kMaxAmbienceGrains> ambienceGrains_{};
    std::array<std::atomic<float>, kMaxAmbienceLayers> ambienceLayerGains_{};
    std::array<float, kMaxAmbienceLayers> ambienceLayerSmoothedGains_{};
    std::atomic<float> ambienceRateScale_{1.0f};
    float ambienceSmoothedRateScale_{1.0f};
    std::atomic<bool> transitGoboActive_{false};
    std::atomic<float> transitCyclePhase_{0.0f};
    std::atomic<float> transitPassWindow_{0.08f};

    // Composable Diegetic Music Source DSP state (source character, dual-path occlusion, swells, 3D placement)
    // Reverb/reflections are sent directly into the unified Shared Scene Space Bus.
    struct MusicSceneDspState {
        float wetMix{0.0f};
        float lastLowpassHz{20000.0f};
        float lastEffLowpassHz{20000.0f};
        float lastHighpassHz{20.0f};
        float lastFilterQ{0.707f};
        float lastBassBoostDb{0.0f};
        float lastWallBassHz{0.0f};
        float lastAzimuthDeg{0.0f};
        float lastElevationDeg{0.0f};
        float lastDistanceM{2.5f};
        float lastSampleRate{48000.0f};
        bool spatialReady{false};
        float compEnv{0.0f};
        float wallGainL{0.5f};
        float wallGainR{0.5f};
        float swellEnv{0.0f};
        float swellTimerSec{8.0f};
        float swellHoldRemSec{0.0f};
        uint8_t swellPhase{0}; // 0=idle, 1=opening, 2=holding, 3=closing
        float transitDuckEnv{0.0f};
        uint8_t ctrlCounter{0};
        BiquadFilter bassShelfL;
        BiquadFilter bassShelfR;
        BiquadFilter wallLp1;
        BiquadFilter wallLp2;
        BiquadFilter lpL;
        BiquadFilter lpR;
        BiquadFilter lp2L;
        BiquadFilter lp2R;
        BiquadFilter hpL;
        BiquadFilter hpR;
        AmbienceSpatialState spatial;
        void reset() noexcept {
            wetMix = 0.0f;
            spatialReady = false;
            compEnv = 0.0f;
            swellEnv = 0.0f;
            swellTimerSec = 8.0f;
            swellHoldRemSec = 0.0f;
            swellPhase = 0;
            transitDuckEnv = 0.0f;
            ctrlCounter = 0;
            lastEffLowpassHz = 20000.0f;
            bassShelfL.reset();
            bassShelfR.reset();
            wallLp1.reset();
            wallLp2.reset();
            lpL.reset();
            lpR.reset();
            lp2L.reset();
            lp2R.reset();
            hpL.reset();
            hpR.reset();
            spatial.reset();
        }
    } musicSceneDsp_{};

    void mixChunk(float* outInterleavedStereo, uint32_t frameCount, float sampleRate,
                  float foleyVol, float ambVol, float musicVol) noexcept;
    void mixSharedSpace(float* outInterleavedStereo, uint32_t frameCount) noexcept;
    void mixAmbience(float* outInterleavedStereo, uint32_t frameCount, float sampleRate, float ambVol) noexcept;
    void mixMusic(float* outInterleavedStereo, uint32_t frameCount, float sampleRate, float musicVol) noexcept;
    void mixVoiceWav(float* outInterleavedStereo, uint32_t frameCount) noexcept;
    bool populateBuiltinAmbience(const std::string& envId, AmbienceEnvDef& outDef);

    std::mutex musicMutex_;
    void* xmpCtx_{nullptr};
    std::atomic<bool> musicPlaying_{false};
    std::atomic<float> musicVolume_{0.45f};
    std::atomic<bool> musicSingleTrackLoop_{true};
    std::atomic<bool> musicTrackEnded_{false};
    std::atomic<bool> musicResetFade_{false};
    float musicSmoothedGain_{0.0f};
    std::atomic<uint32_t> musicSampleRate_{48000};
    std::string activeMusicId_{"off"};
    std::string activeMusicTitle_;
    std::vector<std::string> musicPlaylist_;
    std::vector<std::string> musicShuffleBag_;
    MusicPlayMode musicPlayMode_{MusicPlayMode::LoopPlaylist};
    uint32_t musicShuffleRng_{0x51A7F00Du};
    void refreshMusicLoopPolicy() noexcept;
    void refillMusicShuffleBag();

    std::mutex voiceWavMutex_;
    std::vector<float> voiceWavStereo_;
    size_t voiceWavCursor_{0};
    float voiceWavGain_{1.0f};
    float voiceDuckEnv_{0.0f};
    bool voiceWavPlaying_{false};
    std::atomic<bool> voiceWavActive_{false};

    // EatSfxr synth voice pool + lock-free command queue + named game preset bank (shares Foley pan/reverb/ambience bus)
    static constexpr size_t kMaxSfxrVoices = 12;
    static constexpr size_t kSfxrQueueCap = 16;
    struct SfxrCmd {
        eatsfxr::Params params{};
        float intensity{1.0f};
        float pan{0.0f};
        float pitchScale{1.0f};
    };
    std::array<SfxrCmd, kSfxrQueueCap> sfxrCmdQueue_{};
    std::atomic<uint32_t> sfxrReadIdx_{0};
    std::atomic<uint32_t> sfxrWriteIdx_{0};
    std::array<eatsfxr::Voice, kMaxSfxrVoices> sfxrVoices_{};
    uint8_t nextSfxrSlot_{0};
    std::mutex sfxrPresetMutex_;
    std::unordered_map<std::string, eatsfxr::Params> sfxrPresets_;

    uint32_t rngState_{0x9E3779B9u};
    uint32_t dealAlternator_{0};
    uint32_t tapAlternator_{0};
    uint32_t placeAlternator_{0};
    bool initialized_{false};
    void* maDevicePtr_{nullptr};
};

} // namespace solengine

#endif // SOLENGINE_AUDIO_FOLEY_HPP

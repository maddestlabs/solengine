#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#include "solengine/audio_foley.hpp"
#include "solengine/auto_play_controller.hpp"
#include "solengine/eats_package_loader.hpp"
#include "eatsbits/eatscript/evaluator.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <ctime>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string_view>
#include <xmp.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace solengine {

namespace {
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kPi = 3.14159265358979323846f;
constexpr float kHalfPi = 1.5707963267948966f;

inline AudioFoleyEngine::BiquadCoeffs makeBandpass(float f0, float Q, float sr) noexcept {
    float w0 = kTwoPi * std::clamp(f0, 20.0f, sr * 0.45f) / sr;
    float alpha = std::sin(w0) / (2.0f * std::max(0.1f, Q));
    float a0 = 1.0f + alpha;
    return {
        alpha / a0,
        0.0f,
        -alpha / a0,
        (-2.0f * std::cos(w0)) / a0,
        (1.0f - alpha) / a0
    };
}

inline AudioFoleyEngine::BiquadCoeffs makeHighpass(float f0, float Q, float sr) noexcept {
    float w0 = kTwoPi * std::clamp(f0, 20.0f, sr * 0.45f) / sr;
    float alpha = std::sin(w0) / (2.0f * std::max(0.1f, Q));
    float cosw = std::cos(w0);
    float a0 = 1.0f + alpha;
    float b0 = (1.0f + cosw) * 0.5f;
    return {
        b0 / a0,
        -(1.0f + cosw) / a0,
        b0 / a0,
        (-2.0f * cosw) / a0,
        (1.0f - alpha) / a0
    };
}

inline AudioFoleyEngine::BiquadCoeffs makeLowpass(float f0, float Q, float sr) noexcept {
    float w0 = kTwoPi * std::clamp(f0, 20.0f, sr * 0.45f) / sr;
    float alpha = std::sin(w0) / (2.0f * std::max(0.1f, Q));
    float cosw = std::cos(w0);
    float a0 = 1.0f + alpha;
    float b1 = 1.0f - cosw;
    float b0 = b1 * 0.5f;
    return {
        b0 / a0,
        b1 / a0,
        b0 / a0,
        (-2.0f * cosw) / a0,
        (1.0f - alpha) / a0
    };
}

inline AudioFoleyEngine::BiquadCoeffs makeHighshelf(float f0, float gainDb, float sr) noexcept {
    float A = std::pow(10.0f, gainDb / 40.0f);
    float w0 = kTwoPi * std::clamp(f0, 20.0f, sr * 0.45f) / sr;
    float cosw = std::cos(w0);
    float sinw = std::sin(w0);
    float alpha = sinw * 0.70710678f; // S = 1
    float sqrtA2Alpha = 2.0f * std::sqrt(A) * alpha;

    float a0 = (A + 1.0f) - (A - 1.0f) * cosw + sqrtA2Alpha;
    float b0 = A * ((A + 1.0f) + (A - 1.0f) * cosw + sqrtA2Alpha);
    float b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosw);
    float b2 = A * ((A + 1.0f) + (A - 1.0f) * cosw - sqrtA2Alpha);
    float a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cosw);
    float a2 = (A + 1.0f) - (A - 1.0f) * cosw - sqrtA2Alpha;

    return {
        b0 / a0,
        b1 / a0,
        b2 / a0,
        a1 / a0,
        a2 / a0
    };
}

inline AudioFoleyEngine::BiquadCoeffs makeLowshelf(float f0, float gainDb, float sr) noexcept {
    float A = std::pow(10.0f, gainDb / 40.0f);
    float w0 = kTwoPi * std::clamp(f0, 20.0f, sr * 0.45f) / sr;
    float cosw = std::cos(w0);
    float sinw = std::sin(w0);
    float alpha = sinw * 0.70710678f; // S = 1
    float sqrtA2Alpha = 2.0f * std::sqrt(A) * alpha;

    float a0 = (A + 1.0f) + (A - 1.0f) * cosw + sqrtA2Alpha;
    float b0 = A * ((A + 1.0f) - (A - 1.0f) * cosw + sqrtA2Alpha);
    float b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cosw);
    float b2 = A * ((A + 1.0f) - (A - 1.0f) * cosw - sqrtA2Alpha);
    float a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cosw);
    float a2 = (A + 1.0f) + (A - 1.0f) * cosw - sqrtA2Alpha;

    return {
        b0 / a0,
        b1 / a0,
        b2 / a0,
        a1 / a0,
        a2 / a0
    };
}

inline AudioFoleyEngine::BiquadCoeffs makeNotch(float f0, float Q, float sr) noexcept {
    float w0 = kTwoPi * std::clamp(f0, 20.0f, sr * 0.45f) / sr;
    float alpha = std::sin(w0) / (2.0f * std::max(0.1f, Q));
    float cosw = std::cos(w0);
    float a0 = 1.0f + alpha;
    return {
        1.0f / a0,
        (-2.0f * cosw) / a0,
        1.0f / a0,
        (-2.0f * cosw) / a0,
        (1.0f - alpha) / a0
    };
}

    // 16th-order Linear Predictive Coding coefficients trained on high-passed (>800Hz) cardsounds/deal-series.wav
    // Captures crisp cellulose friction formants (3.2kHz - 11.6kHz) without sub-bass room rumble
    static constexpr std::array<float, 16> kLpcDeal = {
        -1.168223f, +1.387953f, -1.097906f, +1.122381f, -0.722576f, +0.756491f, -0.510131f, +0.565147f,
        -0.340207f, +0.447785f, -0.235281f, +0.312767f, -0.165578f, +0.212225f, -0.070013f, +0.085553f
    };
    static constexpr float kLpcDealGain = 0.0811f;

void miniaudioCallback(ma_device* pDevice, void* pOutput, const void* /*pInput*/, ma_uint32 frameCount) {
    auto* engine = static_cast<AudioFoleyEngine*>(pDevice->pUserData);
    if (engine && pOutput) {
        engine->mixSamples(static_cast<float*>(pOutput), frameCount, pDevice->sampleRate);
    }
}
} // namespace

AudioFoleyEngine::AudioFoleyEngine() {
    AutoPlayController::setFoleyTrigger([](AudioFoleyEngine* engine, AutoPlaySound sound, float volume, float pan) {
        if (!engine) return;
        uint16_t foleySound = FoleySound::Deal;
        switch (sound) {
            case AutoPlaySound::Deal:            foleySound = FoleySound::Deal; break;
            case AutoPlaySound::Flip:            foleySound = FoleySound::Flip; break;
            case AutoPlaySound::Shuffle:         foleySound = FoleySound::Shuffle; break;
            case AutoPlaySound::WoodClick:       foleySound = FoleySound::WoodClick; break;
            case AutoPlaySound::FoundationChime: foleySound = FoleySound::FoundationChime; break;
        }
        engine->triggerSound(foleySound, volume, pan);
    });
    velvetNoiseBuffers_[0].resize(kNoiseBufferSize, 0.0f);
    velvetNoiseBuffers_[1].resize(kNoiseBufferSize, 0.0f);
    activeVelvetIdx_.store(0, std::memory_order_relaxed);
    continuousNoiseBuffer_.resize(kNoiseBufferSize, 0.0f);
    regenerateVelvetBuffer(4200.0f, 48000.0f);
    // Keep both velvet slots initialized so an immediate second swap never sees zeros
    velvetNoiseBuffers_[1 - activeVelvetIdx_.load(std::memory_order_relaxed)] =
        velvetNoiseBuffers_[activeVelvetIdx_.load(std::memory_order_relaxed)];
    generateContinuousNoise(48000.0f);

    populateDefaultBank(soundBanks_[0]);
    soundBanks_[1] = soundBanks_[0];
    activeBankIndex_.store(0, std::memory_order_relaxed);
    initBuiltinSoundRegistry();
    for (size_t i = 0; i < kMaxAmbienceLayers; ++i) {
        ambienceLayerGains_[i].store(1.0f, std::memory_order_relaxed);
        ambienceLayerSmoothedGains_[i] = 1.0f;
    }
}

AudioFoleyEngine::~AudioFoleyEngine() {
    shutdown();
}

void AudioFoleyEngine::regenerateVelvetBuffer(float density, float sampleRate) {
    std::lock_guard<std::recursive_mutex> lk(bankWriteMutex_);
    waitForAudioEpochSafe(lastVelvetSwapEpoch_);
    const uint32_t inactiveIdx = 1u - activeVelvetIdx_.load(std::memory_order_relaxed);
    auto& buf = velvetNoiseBuffers_[inactiveIdx];
    if (buf.size() < kNoiseBufferSize) {
        buf.resize(kNoiseBufferSize, 0.0f);
    }
    std::fill(buf.begin(), buf.end(), 0.0f);
    const float avgInterval = sampleRate / std::clamp(density, 500.0f, 20000.0f);
    // Local RNG avoids racing on rngState_ with the real-time audio thread
    uint32_t localRng = 0x9E3779B9u ^ static_cast<uint32_t>(density * 100.0f);
    auto localNoise = [&localRng]() noexcept -> float {
        localRng ^= localRng << 13;
        localRng ^= localRng >> 17;
        localRng ^= localRng << 5;
        return static_cast<float>(static_cast<int32_t>(localRng)) * (1.0f / 2147483648.0f);
    };
    size_t cursor = 0;
    while (cursor < buf.size()) {
        float randVal = localNoise() * 0.5f + 0.5f;
        size_t step = static_cast<size_t>(avgInterval * (0.55f + randVal * 0.90f));
        cursor += std::max<size_t>(1, step);
        if (cursor < buf.size()) {
            float sign = (localNoise() > 0.0f) ? 1.0f : -1.0f;
            float amp = 0.5f + std::abs(localNoise()) * 0.5f;
            buf[cursor] = sign * amp;
        }
    }
    activeVelvetIdx_.store(inactiveIdx, std::memory_order_release);
    lastVelvetSwapEpoch_ = audioCallbackEpoch_.load(std::memory_order_acquire);
}

void AudioFoleyEngine::generateContinuousNoise(float /*sampleRate*/) {
    if (continuousNoiseBuffer_.size() < kNoiseBufferSize) {
        continuousNoiseBuffer_.resize(kNoiseBufferSize, 0.0f);
    }
    float b0 = 0.0f, b1 = 0.0f, b2 = 0.0f;
    for (size_t i = 0; i < continuousNoiseBuffer_.size(); ++i) {
        float white = nextNoise();
        b0 = 0.99765f * b0 + white * 0.0990460f;
        b1 = 0.96300f * b1 + white * 0.1600000f;
        b2 = 0.57000f * b2 + white * 0.5692600f;
        continuousNoiseBuffer_[i] = (b0 + b1 + b2 + white * 0.5362f) * 0.15f;
    }
}

void AudioFoleyEngine::populateDefaultBank(FoleySoundBank& bank) {
    bank.masterVariance = 1.0f;
    bank.physicalParams = {4200.0f, 0.85f, 5.0f, 0.00018f, 7500.0f, 3200.0f, 0.0f, 1.5f, 0.30f};
    bank.customSounds.clear();
    bank.customSequences.clear();

    // Tap/Snap baseline (Physical Card Tap modeled from cardsounds/card-tap.wav)
    {
        auto& sn = bank.coreSounds[FoleySound::Snap];
        sn.name = "snap";
        sn.soundId = FoleySound::Snap;
        sn.isCustom = false;
        sn.hasModalResonators = false;
        sn.durationBase = 0.042f;
        sn.durationDev = 0.16f;
        sn.gainBase = 1.0f;
        sn.gainDev = 0.07f;
        sn.panBase = 0.0f;
        sn.panDev = 0.04f;
    }

    // Deal baseline (Quick deal: Snap + trailing slide)
    {
        auto& d = bank.coreSounds[FoleySound::Deal];
        d.name = "deal";
        d.soundId = FoleySound::Deal;
        d.isCustom = false;
        d.hasModalResonators = false;
        d.durationBase = 0.22f;
        d.durationDev = 0.12f;
        d.gainBase = 1.0f;
        d.gainDev = 0.05f;
        d.panBase = 0.0f;
        d.panDev = 0.05f;
    }

    // Place baseline (Table Drop / Thud, modeled from cardsounds/place.wav)
    {
        auto& p = bank.coreSounds[FoleySound::Place];
        p.name = "place";
        p.soundId = FoleySound::Place;
        p.isCustom = false;
        p.hasModalResonators = false;
        p.durationBase = 0.055f;
        p.durationDev = 0.08f;
        p.gainBase = 1.0f;
        p.gainDev = 0.05f;
        p.panBase = 0.0f;
        p.panDev = 0.04f;
    }

    // Shuffle baseline (Riffle cascade)
    {
        auto& sh = bank.coreSounds[FoleySound::Shuffle];
        sh.name = "shuffle";
        sh.soundId = FoleySound::Shuffle;
        sh.isCustom = false;
        sh.durationBase = 0.52f;
        sh.durationDev = 0.08f;
        sh.gainBase = 1.0f;
        sh.gainDev = 0.05f;
        sh.panBase = 0.0f;
        sh.panDev = 0.10f;
    }

    // Texas Pitch baseline (Dealing flurry)
    {
        auto& tp = bank.coreSounds[FoleySound::TexasPitch];
        tp.name = "texas_pitch";
        tp.soundId = FoleySound::TexasPitch;
        tp.isCustom = false;
        tp.durationBase = 0.70f;
        tp.durationDev = 0.06f;
        tp.gainBase = 1.0f;
        tp.gainDev = 0.05f;
        tp.panBase = 0.0f;
        tp.panDev = 0.08f;
    }

    // Flip baseline (Turnover flip)
    {
        auto& fl = bank.coreSounds[FoleySound::Flip];
        fl.name = "flip";
        fl.soundId = FoleySound::Flip;
        fl.isCustom = false;
        fl.durationBase = 0.18f;
        fl.durationDev = 0.08f;
        fl.gainBase = 1.0f;
        fl.gainDev = 0.05f;
        fl.panBase = 0.0f;
        fl.panDev = 0.05f;
    }

    // Slide baseline (Velvet baize slide)
    {
        auto& sl = bank.coreSounds[FoleySound::Slide];
        sl.name = "slide";
        sl.soundId = FoleySound::Slide;
        sl.isCustom = false;
        sl.durationBase = 0.22f;
        sl.durationDev = 0.12f;
        sl.gainBase = 1.0f;
        sl.gainDev = 0.05f;
        sl.panBase = 0.0f;
        sl.panDev = 0.05f;
    }

    // Spectre Whisper baseline
    {
        auto& sp = bank.coreSounds[FoleySound::SpectreWhisper];
        sp.name = "spectre";
        sp.soundId = FoleySound::SpectreWhisper;
        sp.isCustom = false;
        sp.durationBase = 0.350f;
        sp.durationDev = 0.05f;
        sp.gainBase = 1.0f;
        sp.gainDev = 0.05f;
        sp.panBase = 0.0f;
        sp.panDev = 0.08f;

        auto& mt = bank.coreSounds[FoleySound::MagicTine];
        mt.name = "magictine";
        mt.soundId = FoleySound::MagicTine;
        mt.isCustom = false;
        mt.durationBase = 0.14f;
        mt.durationDev = 0.03f;
        mt.gainBase = 0.75f;
        mt.gainDev = 0.10f;
        mt.panBase = 0.0f;
        mt.panDev = 0.20f;
    }

    // Drag baseline (Low-pass filtered wind-like card drag)
    {
        auto& dr = bank.coreSounds[FoleySound::Drag];
        dr.name = "drag";
        dr.soundId = FoleySound::Drag;
        dr.isCustom = false;
        dr.durationBase = 0.14f;
        dr.durationDev = 0.12f;
        dr.gainBase = 1.0f;
        dr.gainDev = 0.06f;
        dr.panBase = 0.0f;
        dr.panDev = 0.04f;
    }

    // Streak baseline (SNES-like rising powerup arpeggio chime)
    {
        auto& st = bank.coreSounds[FoleySound::Streak];
        st.name = "streak";
        st.soundId = FoleySound::Streak;
        st.isCustom = false;
        st.durationBase = 0.22f;
        st.durationDev = 0.02f;
        st.gainBase = 0.85f;
        st.gainDev = 0.02f;
        st.panBase = 0.0f;
        st.panDev = 0.04f;
    }

    // Classic sequence structures preserved for custom script backward compatibility
    {
        auto& shSeq = bank.coreSequences[FoleySound::Shuffle];
        shSeq.name = "shuffle";
        shSeq.sequenceId = FoleySound::Shuffle;
        shSeq.isCustom = false;
        shSeq.minFlips = 6;
        shSeq.maxFlips = 8;
        shSeq.baseGapSec = 0.056f;
        shSeq.gapDev = 0.15f;
        shSeq.dealToPlaceDelaySec = 0.036f;
        shSeq.dealToPlaceDelayDev = 0.10f;
        shSeq.doubleDropChance = 0.25f;
        shSeq.doubleDropMinSec = 0.008f;
        shSeq.doubleDropMaxSec = 0.014f;
        shSeq.stereoAlternation = 0.12f;
        shSeq.introSoundId = FoleySound::Slide;
        shSeq.introGain = 0.90f;
        shSeq.interspersedSoundId = FoleySound::Slide;
        shSeq.interspersedChance = 0.40f;
        shSeq.interspersedMaxCount = 3;
    }

    {
        auto& flSeq = bank.coreSequences[FoleySound::Flip];
        flSeq.name = "flip";
        flSeq.sequenceId = FoleySound::Flip;
        flSeq.isCustom = false;
        flSeq.dealToPlaceDelaySec = 0.048f;
        flSeq.dealToPlaceDelayDev = 0.12f;
    }
}

void AudioFoleyEngine::resetToDefaults() {
    std::lock_guard<std::recursive_mutex> lk(bankWriteMutex_);
    waitForAudioEpochSafe(lastBankSwapEpoch_);
    uint32_t inactiveIdx = 1 - activeBankIndex_.load(std::memory_order_relaxed);
    populateDefaultBank(soundBanks_[inactiveIdx]);
    regenerateVelvetBuffer(soundBanks_[inactiveIdx].physicalParams.velvetDensity);
    masterVariance_.store(1.0f, std::memory_order_relaxed);
    activeBankIndex_.store(inactiveIdx, std::memory_order_release);
    lastBankSwapEpoch_ = audioCallbackEpoch_.load(std::memory_order_acquire);
    clearPackSoundSpecs();
}

void AudioFoleyEngine::setPhysicalParams(const PhysicalAcousticParams& params) {
    std::lock_guard<std::recursive_mutex> lk(bankWriteMutex_);
    waitForAudioEpochSafe(lastBankSwapEpoch_);
    uint32_t inactiveIdx = 1 - activeBankIndex_.load(std::memory_order_relaxed);
    FoleySoundBank& targetBank = soundBanks_[inactiveIdx];
    targetBank = soundBanks_[activeBankIndex_.load(std::memory_order_relaxed)];
    targetBank.physicalParams = params;
    regenerateVelvetBuffer(params.velvetDensity);
    activeBankIndex_.store(inactiveIdx, std::memory_order_release);
    lastBankSwapEpoch_ = audioCallbackEpoch_.load(std::memory_order_acquire);
    clearPackSoundSpecs();
}

PhysicalAcousticParams AudioFoleyEngine::getPhysicalParams() const noexcept {
    const auto& bank = soundBanks_[activeBankIndex_.load(std::memory_order_relaxed)];
    return bank.physicalParams;
}

void AudioFoleyEngine::applyPreset(const std::string& presetName) {
    std::string lower;
    for (char c : presetName) lower += static_cast<char>(std::tolower(c));
    PhysicalAcousticParams p = getPhysicalParams();

    if (lower == "casino" || lower == "casino_baize" || lower == "default") {
        p = {4200.0f, 0.85f, 5.0f, 0.00018f, 7500.0f, 3200.0f};
    } else if (lower == "glass" || lower == "crystal") {
        loadFromEatsFile("sounds/glass_crystal.eats");
        return;
    } else if (lower == "plastic" || lower == "copag" || lower == "copag_plastic") {
        p = {6000.0f, 1.40f, 9.0f, 0.00009f, 13500.0f, 4800.0f};
    } else if (lower == "bicycle" || lower == "vintage_bicycle" || lower == "paper") {
        p = {2200.0f, 0.70f, -1.5f, 0.00026f, 4800.0f, 2350.0f};
    } else if (lower == "futuristic" || lower == "cyberdeck" || lower == "scifi") {
        p = {4800.0f, 1.15f, 8.5f, 0.00035f, 12500.0f, 4200.0f, 0.00055f, 1.8f, 0.38f};
    }
    setPhysicalParams(p);
}

bool AudioFoleyEngine::init(bool enableHardwareDevice) {
    if (initialized_) return true;

    // Check for optional default soundpack script on disk & discover local / PySolFC tracker music
    loadFromEatsFile("sounds/default.eats");
    scanMusicTracks("music");

    if (!enableHardwareDevice) {
        initialized_ = true;
        return true;
    }

    auto* device = new ma_device{};
    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    config.playback.format   = ma_format_f32;
    config.playback.channels = 2;
    config.sampleRate        = 48000;
    config.dataCallback      = miniaudioCallback;
    config.pUserData         = this;

    if (ma_device_init(nullptr, &config, device) != MA_SUCCESS) {
        delete device;
        return false;
    }

    if (ma_device_start(device) != MA_SUCCESS) {
        ma_device_uninit(device);
        delete device;
        return false;
    }
    maDevicePtr_ = device;
    initialized_ = true;
    return true;
}

void AudioFoleyEngine::shutdown() {
    if (maDevicePtr_) {
        auto* device = static_cast<ma_device*>(maDevicePtr_);
        ma_device_uninit(device);
        delete device;
        maDevicePtr_ = nullptr;
    }
    stopMusic();
    initialized_ = false;
}

void AudioFoleyEngine::triggerSound(uint16_t soundId, float intensity, float pan, float pitchScale, float posY, float posZ) {
    std::lock_guard<std::mutex> lk(cmdWriteMutex_);
    uint32_t w = writeIdx_.load(std::memory_order_relaxed);
    uint32_t r = readIdx_.load(std::memory_order_acquire);
    if (w - r < kQueueCapacity) {
        cmdQueue_[w % kQueueCapacity] = {soundId, intensity, pan, pitchScale, std::clamp(posY, 0.0f, 1.0f), std::clamp(posZ, 0.0f, 1.0f)};
        writeIdx_.store(w + 1, std::memory_order_release);
    }
}

void AudioFoleyEngine::allocateVoice(const Voice& v) noexcept {
    Voice assigned = v;
    assigned.posY = currentTriggerPosY_;
    assigned.posZ = currentTriggerPosZ_;

    // 3D Top-Down Card Table Spatializer (listener head at bottom-center above the felt)
    const float sr = (lastAcousticSampleRate_ > 8000.0f) ? lastAcousticSampleRate_ : 48000.0f;
    const float openAir = currentOpenAirAmount_;
    const float px = std::clamp(assigned.pan, -1.0f, 1.0f) * 0.56f;
    const float dy = 0.34f + (1.0f - std::clamp(assigned.posY, 0.0f, 1.0f)) * 0.72f; // 0.34m near bottom .. 1.06m far top
    const float dz = std::max(0.18f, 0.68f - std::clamp(assigned.posZ, 0.0f, 1.0f) * 0.28f);
    const float dist = std::sqrt(px * px + dy * dy + dz * dz);
    constexpr float kRefDist = 0.88f;

    // 1. Environment-aware 3D distance attenuation (steeper free-field drop-off in open air)
    const float rolloffExp = 0.28f + openAir * 0.46f;
    const float distAtten = std::clamp(std::pow(kRefDist / std::max(0.42f, dist), rolloffExp), 0.56f, 1.16f);

    // 2. True horizontal azimuth from listener -> constant-power ILD panning
    const float azimuth = std::atan2(px, dy);
    const float sinAz = std::clamp(std::sin(azimuth) * 1.18f, -0.92f, 0.92f);
    const float panAngle = (sinAz + 1.0f) * 0.25f * kPi;
    assigned.gainL = std::cos(panAngle) * distAtten * 0.72f;
    assigned.gainR = std::sin(panAngle) * distAtten * 0.72f;

    // 3. Micro-ITD (Interaural Time Difference: 0..0.32ms -> 0..15 samples at 48kHz)
    const float absSinAz = std::abs(sinAz);
    const float itdSec = absSinAz * 0.00032f;
    assigned.itdDelaySamples = static_cast<uint8_t>(std::clamp(std::round(itdSec * sr), 0.0f, static_cast<float>(Voice::kItdBufferSize - 2)));
    assigned.itdDelayRight = (sinAz < 0.0f); // Sound on left arrives slightly later at right ear

    // 4. Far-ear head-shadow lowpass (gentle 9-16kHz roll-off on the shadowed ear)
    if (absSinAz > 0.12f) {
        const float shadowCut = 16500.0f - absSinAz * 7800.0f;
        const float rc = 1.0f / (kTwoPi * std::max(4500.0f, shadowCut));
        const float dt = 1.0f / sr;
        assigned.headShadowAlpha = std::clamp(dt / (rc + dt), 0.22f, 1.0f);
    } else {
        assigned.headShadowAlpha = 1.0f;
    }

    // 5. Distance-dependent air absorption (stronger in OpenAir so far deals/places feel authentically open-air)
    const float farFactor = std::clamp((dist - 0.75f) / 0.65f, 0.0f, 1.0f);
    if (farFactor > 0.05f && (openAir > 0.1f || farFactor > 0.35f)) {
        const float airCut = 16500.0f - farFactor * (2200.0f + openAir * 5200.0f);
        const float rc = 1.0f / (kTwoPi * std::max(6000.0f, airCut));
        const float dt = 1.0f / sr;
        assigned.distAirAlpha = std::clamp(dt / (rc + dt), 0.28f, 1.0f);
    } else {
        assigned.distAirAlpha = 1.0f;
    }

    for (auto& slot : voices_) {
        if (!slot.active) {
            slot = assigned;
            return;
        }
    }
    // All voices busy: steal the voice closest to finishing its duration
    size_t oldestIdx = 0;
    float maxNormAge = -1.0f;
    for (size_t i = 0; i < voices_.size(); ++i) {
        float normAge = voices_[i].ageSec / std::max(0.001f, voices_[i].durationSec);
        if (normAge > maxNormAge) {
            maxNormAge = normAge;
            oldestIdx = i;
        }
    }
    voices_[oldestIdx] = assigned;
}

void AudioFoleyEngine::handleTrigger(uint16_t soundId, float intensity, float pan, float sampleRate,
                                     float pitchScale, float posY, float posZ) noexcept {
    currentTriggerPosY_ = std::clamp(posY, 0.0f, 1.0f);
    currentTriggerPosZ_ = std::clamp(posZ, 0.0f, 1.0f);
    const float sr = (sampleRate > 8000.0f) ? sampleRate : 48000.0f;
    const auto& bank = soundBanks_[activeBankIndex_.load(std::memory_order_acquire)];
    const float varScale = masterVariance_.load(std::memory_order_relaxed);
    const auto& pp = bank.physicalParams;
    float trigPitch = std::clamp(pitchScale, 0.55f, 1.85f);

    // Helper to spawn a procedural Snap voice
    auto makeSnapVoice = [&](float delay, float amp, float pitchMod = 1.0f, float voicePan = 0.0f) noexcept -> Voice {
        Voice v{};
        v.reset();
        v.active = true;
        v.type = VoiceType::Snap;
        v.soundId = FoleySound::Snap;
        v.delaySec = std::max(0.0f, delay);
        v.durationSec = std::clamp(0.042f + std::abs(nextNoise()) * 0.008f * varScale, 0.035f, 0.060f);
        v.intensity = amp;
        v.pitchMod = pitchMod;
        v.pan = std::clamp(voicePan + nextNoise() * 0.035f * varScale, -1.0f, 1.0f);
        v.velvetIdx = static_cast<float>(nextRng() % kNoiseBufferSize);
        v.velvetPlaybackRate = 1.0f + (nextNoise() * 0.12f * varScale);

        float finalFreq = pp.cardRigidityFreq * v.pitchMod;
        float feltCutoff = pp.feltDampingCutoff * (1.0f + nextNoise() * 0.08f * varScale);
        float airBoost = pp.airBoostDb + nextNoise() * 0.8f * varScale;
        float combDelay = pp.combDelayTime * (1.0f + nextNoise() * 0.06f * varScale);

        v.biquad1.c = makeLowpass(feltCutoff, 0.707f, sr); // Felt cutoff
        v.biquad2.c = makeBandpass(finalFreq, 4.2f, sr);   // Snap bandpass
        v.biquad3.c = makeHighshelf(8000.0f, airBoost, sr); // Air presence shelf
        v.biquad4.c = makeHighpass(6500.0f, 0.707f, sr);   // Dirac HP
        v.biquad5.c = makeLowpass(feltCutoff, 0.707f, sr);
        v.combDelaySamples = std::clamp(combDelay * sr, 1.0f, static_cast<float>(Voice::kCombBufferSize - 4));
        v.lfoPhase = static_cast<float>(nextRng() % 1000) * 0.006283f;

        v.triFreq = finalFreq * 0.55f;
        float triSamples = std::max(1.0f, 0.022f * sr);
        v.triFreqStep = std::pow(130.0f / std::max(1.0f, v.triFreq), 1.0f / triSamples);

        v.diracFreq = 9400.0f * v.pitchMod;
        float diracSamples = std::max(1.0f, 0.0025f * sr);
        v.diracFreqStep = std::pow(1800.0f / std::max(1.0f, v.diracFreq), 1.0f / diracSamples);
        return v;
    };

    // Helper to spawn a procedural Card Tap voice modeled from cardsounds/card-tap.wav
    // Physical phenomenon: Crisp 5.05kHz/6.65kHz/3.45kHz cardstock tap transient with subtle micro-bounce,
    // 950Hz card body knock, and warm 74Hz->54Hz finger/table coupling thump.
    auto makeTapVoice = [&](float delay, float amp, float pitchMod = 1.0f, float lengthScale = 1.0f, float voicePan = 0.0f) noexcept -> Voice {
        Voice v{};
        v.reset();
        v.active = true;
        v.type = VoiceType::Tap;
        v.soundId = FoleySound::Snap;
        v.delaySec = std::max(0.0f, delay);
        v.tapLengthScale = std::clamp(lengthScale, 0.70f, 1.38f);
        v.durationSec = std::clamp(0.042f * v.tapLengthScale, 0.028f, 0.060f);
        v.intensity = amp;
        v.pitchMod = std::clamp(pitchMod, 0.60f, 1.65f);
        v.pan = std::clamp(voicePan + nextNoise() * 0.030f * varScale, -1.0f, 1.0f);

        v.velvetIdx = static_cast<float>(nextRng() % kNoiseBufferSize);
        v.velvetPlaybackRate = std::clamp(v.pitchMod * (1.0f + nextNoise() * 0.06f * varScale), 0.80f, 1.25f);
        v.continuousIdx = static_cast<float>(nextRng() % kNoiseBufferSize);

        const float rigidityRatio = std::clamp(pp.cardRigidityFreq / 3200.0f, 0.55f, 1.85f);
        const float dampingRatio  = std::clamp(pp.feltDampingCutoff / 7500.0f, 0.45f, 1.85f);
        const float edgeRatio     = std::clamp(pp.edgeSnapCrispness / 0.90f, 0.40f, 1.85f);

        // Surface & open-air damping for Tap (avoids hard indoor tabletop resonance on sand/moss/beach)
        const SurfaceAcousticMaterial tapSurf = surfaceMaterial_.load(std::memory_order_relaxed);
        float tapSurfFreq = 1.0f;
        float tapSurfQ = 1.0f;
        float tapSurfBounce = 1.0f;
        float tapSurfThump = 1.0f;
        float tapSurfLen = 1.0f - currentOpenAirAmount_ * 0.16f;
        switch (tapSurf) {
            case SurfaceAcousticMaterial::Sand:
                tapSurfFreq = 0.85f;
                tapSurfQ = 0.62f;      // Broaden Q so sand tap never rings like a resonant filter
                tapSurfBounce = 0.20f; // No hard-table micro-bounce on sand
                tapSurfThump = 0.14f;
                tapSurfLen *= 0.84f;
                break;
            case SurfaceAcousticMaterial::Moss:
                tapSurfFreq = 0.80f;
                tapSurfQ = 0.68f;
                tapSurfBounce = 0.30f;
                tapSurfThump = 0.35f;
                tapSurfLen *= 0.88f;
                break;
            case SurfaceAcousticMaterial::Stone:
            case SurfaceAcousticMaterial::Metal:
                tapSurfFreq = 1.14f;
                tapSurfBounce = 1.18f;
                tapSurfThump = 0.25f;
                break;
            default: break;
        }
        v.tapLengthScale = std::clamp(v.tapLengthScale * tapSurfLen, 0.58f, 1.38f);
        v.durationSec = std::clamp(0.042f * v.tapLengthScale, 0.022f, 0.060f);

        const float tapFreqScale  = v.pitchMod * tapSurfFreq * (0.35f + 0.65f * rigidityRatio);

        float mainFreq = std::clamp(5050.0f * tapFreqScale * (1.0f + nextNoise() * 0.03f * varScale), 2200.0f, 9200.0f);
        float airFreq  = std::clamp(6650.0f * tapFreqScale * (0.60f + 0.40f * dampingRatio) * (1.0f + nextNoise() * 0.04f * varScale), 3000.0f, 12500.0f);
        float snapFreq = std::clamp(3450.0f * tapFreqScale * (1.0f + nextNoise() * 0.04f * varScale), 1500.0f, 6400.0f);
        float bodyFreq = std::clamp(950.0f  * tapFreqScale * (1.0f + nextNoise() * 0.06f * varScale), 460.0f, 1750.0f);
        float feltCutoff = pp.feltDampingCutoff * (1.0f + nextNoise() * 0.06f * varScale);

        v.biquad1.c = makeBandpass(mainFreq, std::max(0.70f, 2.2f * tapSurfQ), sr);
        v.biquad2.c = makeBandpass(airFreq,  std::max(0.70f, 2.1f * tapSurfQ), sr);
        v.biquad3.c = makeBandpass(snapFreq, std::max(0.65f, 1.8f * tapSurfQ), sr);
        v.biquad4.c = makeBandpass(bodyFreq, std::max(0.60f, 1.2f * tapSurfQ), sr);
        v.biquad5.c = makeLowpass(feltCutoff, 0.707f, sr);

        v.tapBounceDelaySec = std::clamp((0.0023f + nextNoise() * 0.0005f * varScale) * v.tapLengthScale, 0.0014f, 0.0040f);
        v.tapBounceGain = std::clamp((0.22f + nextNoise() * 0.06f * varScale) * (0.55f + 0.45f * edgeRatio) * tapSurfBounce, 0.02f, 0.44f);
        v.tapThumpGain *= tapSurfThump;
        v.tapBodyGain = std::clamp((0.24f + nextNoise() * 0.05f * varScale) * std::clamp(1.22f - 0.22f * rigidityRatio, 0.65f, 1.40f), 0.10f, 0.42f);
        v.tapThumpGain = std::clamp((0.14f + nextNoise() * 0.03f * varScale) * std::clamp(1.25f - 0.25f * rigidityRatio, 0.55f, 1.45f), 0.05f, 0.24f);

        v.dropFreq = (74.0f + nextNoise() * 5.0f * varScale) * v.pitchMod;
        float targetThumpFreq = (54.0f + nextNoise() * 3.0f * varScale) * v.pitchMod;
        float thumpSweepSamples = std::max(1.0f, 0.015f * v.tapLengthScale * sr);
        v.dropFreqStep = std::pow(std::max(25.0f, targetThumpFreq) / std::max(25.0f, v.dropFreq), 1.0f / thumpSweepSamples);
        return v;
    };

    // Helper to spawn a procedural Slide voice modeled on authentic paper baize friction via LPC-16 formants
    auto makeSlideVoice = [&](float delay, float amp, float duration = 0.11f, float voicePan = 0.0f, bool isDealSwell = false, float freqScale = 1.0f) noexcept -> Voice {
        Voice v{};
        v.reset();
        v.active = true;
        v.type = VoiceType::Slide;
        v.soundId = FoleySound::Slide;
        v.delaySec = std::max(0.0f, delay);
        v.durationSec = std::clamp(duration * (1.0f + nextNoise() * 0.08f * varScale), 0.045f, 0.35f);
        v.intensity = amp;
        v.pan = std::clamp(voicePan + nextNoise() * 0.035f * varScale, -1.0f, 1.0f);
        v.velvetIdx = static_cast<float>(nextRng() % kNoiseBufferSize);
        v.velvetPlaybackRate = isDealSwell
            ? std::clamp((1.05f + nextNoise() * 0.25f * varScale) * freqScale, 0.65f, 1.85f)
            : std::clamp((0.94f + std::abs(nextNoise()) * 0.14f * varScale) * freqScale, 0.65f, 1.85f);
        v.continuousIdx = static_cast<float>(nextRng() % kNoiseBufferSize);
        v.isDealSwell = isDealSwell;

        const SurfaceAcousticMaterial surf = surfaceMaterial_.load(std::memory_order_relaxed);
        float surfCutoffMult = 1.0f;
        float surfAirOffsetDb = 0.0f;
        float surfVelvetRateMult = 1.0f;
        switch (surf) {
            case SurfaceAcousticMaterial::Sand:
                surfCutoffMult = 0.88f;
                surfAirOffsetDb = 1.8f;   // Dry micro-grain grit
                surfVelvetRateMult = 1.24f;
                break;
            case SurfaceAcousticMaterial::Stone:
                surfCutoffMult = 1.28f;
                surfAirOffsetDb = 1.5f;   // Crisp glassy glide
                surfVelvetRateMult = 0.86f;
                break;
            case SurfaceAcousticMaterial::Metal:
                surfCutoffMult = 1.38f;
                surfAirOffsetDb = 2.2f;
                surfVelvetRateMult = 0.82f;
                break;
            case SurfaceAcousticMaterial::Wood:
                surfCutoffMult = 1.12f;
                surfAirOffsetDb = 0.6f;
                break;
            case SurfaceAcousticMaterial::Moss:
                surfCutoffMult = 0.68f;
                surfAirOffsetDb = -2.2f;  // Soft muted organic rustle
                surfVelvetRateMult = 0.78f;
                break;
            case SurfaceAcousticMaterial::Leather:
                surfCutoffMult = 0.84f;
                surfAirOffsetDb = -1.0f;
                surfVelvetRateMult = 0.90f;
                break;
            default: break;
        }
        v.velvetPlaybackRate = std::clamp(v.velvetPlaybackRate * surfVelvetRateMult, 0.55f, 2.15f);

        float feltCutoff = pp.feltDampingCutoff * surfCutoffMult * (1.0f + nextNoise() * 0.06f * varScale);
        float airBoost = (pp.airBoostDb * 0.45f) + surfAirOffsetDb + nextNoise() * 0.4f * varScale;

        if (isDealSwell) {
            const float rigidityRatio = std::clamp(pp.cardRigidityFreq / 3200.0f, 0.55f, 1.85f);
            const float dampingRatio  = std::clamp(pp.feltDampingCutoff / 7500.0f, 0.45f, 1.85f);

            // High-pass out low-end/boxy mud scaled by card rigidity, and shape cellulose shimmer by felt damping
            float dealHpFreq = std::clamp((1550.0f + nextNoise() * 380.0f * varScale) * freqScale * (0.45f + 0.55f * rigidityRatio), 850.0f, 3400.0f);
            float shelfFreq = std::clamp(6800.0f * freqScale * (0.65f + 0.35f * dampingRatio), 4200.0f, 11500.0f);
            float flexFreq = std::clamp((pp.cardRigidityFreq * 1.35f) * freqScale * (1.0f + nextNoise() * 0.14f * varScale), 2400.0f, 8400.0f);
            float flexQ = 1.8f + std::abs(nextNoise()) * 0.9f * varScale;

            // Subtle randomized low-pass sweep across the upper cellulose shimmer (up or down) for human nuance
            float dealLpStart = std::clamp((10200.0f + nextNoise() * 1400.0f * varScale) * freqScale * dampingRatio, 4600.0f, 17500.0f);
            float sweepRand = (nextNoise() + nextNoise()) * 0.5f; // Triangular distribution peaked around 0
            float sweepRatio = std::clamp(1.0f + sweepRand * 0.48f * varScale, 0.55f, 1.65f);
            float dealLpEnd = std::clamp(dealLpStart * sweepRatio, 4800.0f, 18000.0f);
            v.slideFreq = dealLpStart;
            float sweepTicks = std::max(1.0f, (v.durationSec * sr) / 16.0f);
            v.slideFreqStep = std::pow(dealLpEnd / std::max(100.0f, dealLpStart), 1.0f / sweepTicks);

            v.biquad1.c = makeHighpass(dealHpFreq, 0.707f, sr);
            v.biquad2.c = makeHighshelf(shelfFreq, airBoost + 2.5f, sr);
            v.biquad3.c = makeBandpass(flexFreq, flexQ, sr);
            v.biquad4.c = makeLowpass(dealLpStart, 0.707f, sr);
        } else {
            // Biquad 1: Felt acoustic damping lowpass
            v.biquad1.c = makeLowpass(std::clamp(feltCutoff * (0.75f + 0.25f * freqScale), 2400.0f, 18000.0f), 0.707f, sr);
            // Biquad 2: High-frequency air presence shelf
            v.biquad2.c = makeHighshelf(std::clamp(8500.0f * freqScale, 4200.0f, 15000.0f), airBoost, sr);
            // Biquad 3: Cardboard flexion resonance
            v.biquad3.c = makeBandpass(std::clamp(pp.cardRigidityFreq * freqScale * (1.0f + nextNoise() * 0.06f * varScale), 1200.0f, 9500.0f), 2.2f, sr);
        }

        v.combDelaySamples = 0.0f;
        v.lfoPhase = 0.0f;
        return v;
    };

    // Helper to spawn an authentic single-voice Procedural Shuffle Riffle
    // Physical phenomenon: Interleaving card flutter friction with dynamic PhISEM micro-snap releases & Baize gather
    auto makeShuffleRiffleVoice = [&](ShuffleStyle style, float delay, float amp, float voicePan = 0.0f) noexcept -> Voice {
        Voice v{};
        v.reset();
        v.active = true;
        v.type = VoiceType::ShuffleRiffle;
        v.soundId = FoleySound::Shuffle;
        v.delaySec = std::max(0.0f, delay);
        v.shuffleMode = (style == ShuffleStyle::Loud) ? 1 : 0;
        v.intensity = amp;
        v.pan = std::clamp(voicePan + nextNoise() * 0.035f * varScale, -1.0f, 1.0f);
        v.velvetIdx = static_cast<float>(nextRng() % kNoiseBufferSize);
        v.velvetPlaybackRate = 1.0f + nextNoise() * 0.08f * varScale;
        v.continuousIdx = static_cast<float>(nextRng() % kNoiseBufferSize);
        v.snapEnv = 0.0f;
        v.snapIdx = 0;

        // Dynamic PhISEM stochastic particle cascade generation:
        const float edgeRatio = std::clamp(pp.edgeSnapCrispness / 0.85f, 0.25f, 2.0f);
        const float rigidityRatio = std::clamp(pp.cardRigidityFreq / 3200.0f, 0.55f, 1.85f);
        const float dampingRatio = std::clamp(pp.feltDampingCutoff / 7500.0f, 0.45f, 1.85f);

        int nSnaps = (style == ShuffleStyle::Loud) ? (13 + static_cast<int>(nextRng() % 5))
                                                   : (8 + static_cast<int>(nextRng() % 5));
        nSnaps = std::min<int>(nSnaps, static_cast<int>(Voice::kMaxRiffleSnaps));
        v.numRiffleSnaps = static_cast<uint8_t>(nSnaps);

        float curTime = (style == ShuffleStyle::Loud) ? 0.045f : 0.040f;
        curTime += std::abs(nextNoise()) * 0.010f * varScale;
        float baseGap = (style == ShuffleStyle::Loud) ? 0.024f : 0.032f;
        for (int i = 0; i < nSnaps; ++i) {
            float progress = (nSnaps > 1) ? (static_cast<float>(i) / static_cast<float>(nSnaps - 1)) : 0.5f;
            // Physical U-gap interleave curve: slower thumb peel at start and end, rapid flurry zipper in middle
            float gapMult = 1.35f - 0.70f * std::sin(progress * kPi);
            float step = baseGap * gapMult + (nextNoise() * 0.0035f * varScale);
            curTime += std::max(0.010f, step);
            v.riffleSnaps[i].timeSec = curTime;

            float ampBase = (style == ShuffleStyle::Loud) ? 0.45f : 0.28f;
            float ampPeak = (style == ShuffleStyle::Loud) ? 0.55f : 0.42f;
            float snapAmp = (ampBase + ampPeak * std::sin(progress * kPi)) * (1.0f + nextNoise() * 0.15f * varScale) * (0.40f + 0.60f * edgeRatio);
            v.riffleSnaps[i].amplitude = std::clamp(snapAmp, 0.10f, 1.35f);
            v.riffleSnaps[i].pitchMod = 1.0f + (nextNoise() * 0.07f * varScale);
        }
        v.durationSec = curTime + 0.12f;

        // Filter 1: Discrete card snap edge release bandpass
        // Soft shuffle has primary resonance around 2800 Hz; Loud has crisp resonance around 4170 Hz
        float fSnap = ((style == ShuffleStyle::Loud) ? 4170.0f : 2800.0f) * rigidityRatio;
        fSnap = std::clamp(fSnap * (1.0f + nextNoise() * 0.04f * varScale), 1400.0f, 8200.0f);
        v.biquad1.c = makeBandpass(fSnap, (style == ShuffleStyle::Loud) ? 2.4f : 2.0f, sr);

        // Filter 2: High frequency air / paper edge presence
        float fAirHp = std::clamp(((style == ShuffleStyle::Loud) ? 6500.0f : 5500.0f) * (0.60f + 0.40f * dampingRatio), 2800.0f, 11000.0f);
        v.biquad2.c = makeHighpass(fAirHp, 0.707f, sr);

        // Filter 3: Background card-on-card friction flutter bandpass
        float fFlutter = std::clamp(((style == ShuffleStyle::Loud) ? 2400.0f : 1800.0f) * rigidityRatio, 900.0f, 4800.0f);
        v.biquad3.c = makeBandpass(fFlutter, 1.4f, sr);

        // Filter 4: Final Baize gather slide
        float fGather = std::clamp(2200.0f * (0.55f + 0.45f * dampingRatio), 1000.0f, 4200.0f);
        v.biquad4.c = makeBandpass(fGather, 1.2f, sr);

        return v;
    };

    // Helper to spawn a procedural Drop / Thud voice modeled from cardsounds/place.wav
    // Physical phenomenon: Two-stage contact (leading corner edge touch at t=0, card face air slap & table thump at t=~9.5ms)
    auto makeDropVoice = [&](float delay, float amp, float voicePan = 0.0f, bool lightDealTouch = false, float freqScale = 1.0f, float lengthScale = 1.0f) noexcept -> Voice {
        Voice v{};
        v.reset();
        v.active = true;
        v.type = VoiceType::Drop;
        v.soundId = FoleySound::Place;
        v.delaySec = std::max(0.0f, delay);
        v.durationSec = lightDealTouch
            ? std::clamp(0.038f * (1.0f + nextNoise() * 0.12f * varScale), 0.026f, 0.055f)
            : std::clamp(0.055f * lengthScale * (1.0f + nextNoise() * 0.10f * varScale), 0.036f, 0.082f);
        v.intensity = amp;
        v.pan = std::clamp(voicePan + nextNoise() * 0.035f * varScale, -1.0f, 1.0f);
        v.continuousIdx = static_cast<float>(nextRng() % kNoiseBufferSize);
        v.velvetIdx = static_cast<float>(nextRng() % kNoiseBufferSize);
        v.velvetPlaybackRate = 1.0f + (nextNoise() * 0.10f * varScale);

        // Randomize contact tilt angle: flat landing ~4.5ms split, tilted landing ~16ms split
        float split = 0.0050f + (0.5f + 0.5f * nextNoise()) * 0.0105f * varScale;
        v.dropSplitSec = std::clamp(split, 0.0045f, 0.0165f);

        // Tilt-dependent balance between leading corner impact and air squeeze slap
        const float edgeRatio = std::clamp(pp.edgeSnapCrispness / 0.85f, 0.25f, 2.0f);
        const float rigidityRatio = std::clamp(pp.cardRigidityFreq / 3200.0f, 0.55f, 1.85f);
        const float dampingRatio = std::clamp(pp.feltDampingCutoff / 7500.0f, 0.45f, 1.85f);

        const SurfaceAcousticMaterial surf = surfaceMaterial_.load(std::memory_order_relaxed);
        float surfEdgeGain = 1.0f;
        float surfSlapGain = 1.0f;
        float surfKnockGain = 1.0f;
        float surfThudGain = 1.0f;
        float surfFreqMult = 1.0f;
        float surfQMult = 1.0f;
        float surfSplitMult = 1.0f - currentOpenAirAmount_ * 0.14f;
        float surfThudFreqMult = 1.0f;
        switch (surf) {
            case SurfaceAcousticMaterial::Sand:
                // Beach sand absorbs resonance: lower Q (broadband un-resonant soft pat), softer frequencies, tight split
                surfEdgeGain = 0.58f;
                surfSlapGain = 0.78f;
                surfKnockGain = 0.28f;
                surfThudGain = 0.08f;
                surfFreqMult = 0.84f;
                surfQMult = 0.60f;
                surfSplitMult *= 0.65f;
                surfThudFreqMult = 0.76f;
                break;
            case SurfaceAcousticMaterial::Stone:
                // Marble/stone: sharp crisp edge click & slap, almost no wooden cabinet thump
                surfEdgeGain = 1.32f;
                surfSlapGain = 1.12f;
                surfKnockGain = 0.88f;
                surfThudGain = 0.20f;
                surfFreqMult = 1.22f;
                surfQMult = 1.05f;
                surfThudFreqMult = 1.40f;
                break;
            case SurfaceAcousticMaterial::Metal:
                surfEdgeGain = 1.38f;
                surfSlapGain = 1.10f;
                surfKnockGain = 0.98f;
                surfThudGain = 0.16f;
                surfFreqMult = 1.28f;
                surfQMult = 1.08f;
                surfThudFreqMult = 1.55f;
                break;
            case SurfaceAcousticMaterial::Wood:
                // Hollow wood cabinet resonance + slightly firmer knock
                surfEdgeGain = 1.10f;
                surfSlapGain = 1.04f;
                surfKnockGain = 1.24f;
                surfThudGain = 1.26f;
                surfFreqMult = 1.06f;
                surfThudFreqMult = 1.24f;
                break;
            case SurfaceAcousticMaterial::Moss:
                // Soft earthy forest floor: muted, un-resonant cushioned touchdown
                surfEdgeGain = 0.52f;
                surfSlapGain = 0.66f;
                surfKnockGain = 0.42f;
                surfThudGain = 0.36f;
                surfFreqMult = 0.78f;
                surfQMult = 0.66f;
                surfSplitMult *= 0.72f;
                surfThudFreqMult = 0.80f;
                break;
            case SurfaceAcousticMaterial::Leather:
                surfEdgeGain = 0.82f;
                surfSlapGain = 0.94f;
                surfKnockGain = 1.08f;
                surfThudGain = 1.12f;
                surfFreqMult = 0.92f;
                surfQMult = 0.88f;
                surfThudFreqMult = 0.96f;
                break;
            default: break;
        }
        v.dropSplitSec = std::clamp(v.dropSplitSec * surfSplitMult, 0.0028f, 0.0165f);
        if (currentOpenAirAmount_ > 0.1f) {
            v.durationSec = std::max(0.024f, v.durationSec * (1.0f - currentOpenAirAmount_ * 0.18f));
        }

        float tilt = nextNoise() * 0.5f + 0.5f;
        v.dropEdgeGain = (0.60f + 0.65f * tilt) * (0.35f + 0.65f * edgeRatio) * surfEdgeGain;
        v.dropSlapGain = (1.32f - 0.42f * tilt) * surfSlapGain;
        v.dropKnockGain = (lightDealTouch
            ? (0.14f * (1.0f + nextNoise() * 0.12f * varScale))
            : std::clamp(0.45f * (1.0f + nextNoise() * 0.22f * varScale) * std::clamp(1.18f - 0.18f * rigidityRatio, 0.70f, 1.35f), 0.24f, 0.72f)) * surfKnockGain;
        v.dropThudGain = (lightDealTouch
            ? 0.0f
            : std::clamp(0.16f * (1.0f + nextNoise() * 0.25f * varScale) * std::clamp(1.25f - 0.25f * rigidityRatio, 0.55f, 1.45f), 0.06f, 0.28f)) * surfThudGain;

        // Filter 1: Main card face air slap bandpass
        float slapFreq = lightDealTouch
            ? std::clamp(5200.0f * freqScale * surfFreqMult * (0.45f + 0.55f * rigidityRatio) * (1.0f + nextNoise() * 0.12f * varScale), 2000.0f, 10500.0f)
            : std::clamp(4150.0f * freqScale * surfFreqMult * rigidityRatio * (0.60f + 0.40f * dampingRatio) * (1.0f + nextNoise() * 0.10f * varScale), 1600.0f, 9600.0f);
        float slapQ = lightDealTouch
            ? std::max(0.60f, 1.45f * surfQMult * (1.0f + nextNoise() * 0.08f * varScale))
            : std::clamp(1.45f * surfQMult * (1.0f + nextNoise() * 0.18f * varScale), 0.60f, 2.2f);
        v.biquad1.c = makeBandpass(slapFreq, slapQ, sr);

        // Filter 2: Leading edge touch tick bandpass
        float edgeFreq = lightDealTouch
            ? std::clamp(7400.0f * freqScale * surfFreqMult * (0.45f + 0.55f * rigidityRatio) * (1.0f + nextNoise() * 0.12f * varScale), 2800.0f, 13800.0f)
            : std::clamp(6100.0f * freqScale * surfFreqMult * rigidityRatio * (0.55f + 0.45f * dampingRatio) * (1.0f + nextNoise() * 0.10f * varScale), 2200.0f, 12800.0f);
        float edgeQ = lightDealTouch
            ? std::max(0.65f, 1.9f * surfQMult * (1.0f + nextNoise() * 0.08f * varScale))
            : std::clamp(1.9f * surfQMult * (1.0f + nextNoise() * 0.15f * varScale), 0.65f, 2.6f);
        v.biquad2.c = makeBandpass(edgeFreq, edgeQ, sr);

        // Filter 3: Card body acoustic knock bandpass
        float knockFreq = lightDealTouch
            ? std::clamp(3300.0f * freqScale * surfFreqMult * (0.45f + 0.55f * rigidityRatio) * (1.0f + nextNoise() * 0.10f * varScale), 1200.0f, 6500.0f)
            : std::clamp(2450.0f * freqScale * surfFreqMult * rigidityRatio * (1.0f + nextNoise() * 0.12f * varScale), 950.0f, 5800.0f);
        float knockQ = lightDealTouch
            ? std::max(0.65f, 1.8f * surfQMult * (1.0f + nextNoise() * 0.08f * varScale))
            : std::clamp(1.8f * surfQMult * (1.0f + nextNoise() * 0.15f * varScale), 0.65f, 2.5f);
        v.biquad3.c = makeBandpass(knockFreq, knockQ, sr);

        // Low table coupling thump: starts around 88Hz and rapidly settles to 46Hz
        float fStart = std::clamp((88.0f + nextNoise() * 14.0f * varScale) * surfThudFreqMult * (0.90f + 0.10f * freqScale), 55.0f, 165.0f);
        float fEnd = std::clamp((46.0f + nextNoise() * 7.0f * varScale) * surfThudFreqMult * (0.92f + 0.08f * freqScale), 30.0f, 92.0f);
        v.dropFreq = fStart;
        float dropSamples = std::max(1.0f, 0.020f * sr);
        v.dropFreqStep = std::pow(fEnd / fStart, 1.0f / dropSamples);
        return v;
    };

    // Custom DSP voice builder for .eats defined sounds
    auto makeCustomVoice = [&](const FoleySoundDef& def, float delay, float amp, float voicePan) noexcept -> Voice {
        Voice v{};
        v.reset();
        v.active = true;
        v.soundId = def.soundId;
        v.type = VoiceType::CustomDSP;
        v.isCustomDSP = true;
        v.delaySec = std::max(0.0f, delay);
        v.pan = std::clamp(voicePan + def.panBase + nextNoise() * def.panDev * varScale, -1.0f, 1.0f);
        v.intensity = amp * def.gainBase * (1.0f + nextNoise() * def.gainDev * varScale);

        float durJitter = 1.0f + (nextNoise() * def.durationDev * varScale);
        v.durationSec = std::max(0.010f, def.durationBase * durJitter);
        v.numLayers = static_cast<uint8_t>(def.numLayers);

        for (size_t i = 0; i < def.numLayers; ++i) {
            const auto& lDef = def.layers[i];
            auto& l = v.layers[i];
            l.active = true;
            l.generator = lDef.generator;
            l.filterType = lDef.filter;
            l.envelope = lDef.envelope;
            l.phase = 0.0f;
            l.dutyCycle = lDef.dutyCycle;
            l.attackSec = lDef.attackSec;
            l.decayRate = lDef.decayRate;

            float jFreq = (1.0f + (nextNoise() * lDef.freqStartDev * varScale)) * trigPitch;
            l.fStart = std::clamp(lDef.freqStartBase * jFreq, 20.0f, 20000.0f);
            l.fEnd   = std::clamp(lDef.freqEndBase * (1.0f + nextNoise() * lDef.freqEndDev * varScale) * trigPitch, 20.0f, 20000.0f);

            float jWeight = 1.0f + (nextNoise() * lDef.weightDev * varScale);
            l.weight = std::max(0.0f, lDef.weightBase * jWeight);

            if (l.filterType != FoleyFilter::None) {
                float jCutoff = (1.0f + (nextNoise() * lDef.filterCutoffDev * varScale)) * trigPitch;
                float fCut = std::clamp(lDef.filterCutoffBase * jCutoff, 20.0f, sr * 0.45f);
                float jQ = 1.0f + (nextNoise() * lDef.filterQDev * varScale);
                float qVal = std::clamp(lDef.filterQBase * jQ, 0.1f, 30.0f);

                switch (l.filterType) {
                    case FoleyFilter::Lowpass:
                        l.filter.c = makeLowpass(fCut, qVal, sr);
                        break;
                    case FoleyFilter::Highpass:
                        l.filter.c = makeHighpass(fCut, qVal, sr);
                        break;
                    case FoleyFilter::Bandpass:
                        l.filter.c = makeBandpass(fCut, qVal, sr);
                        break;
                    default:
                        break;
                }
            }
        }
        return v;
    };

    // Helper to spawn a physics-based 4-pole Modal Resonator Card Voice
    auto makeModalSnapVoice = [&](float delay, float amp, const std::array<FoleyModalModeDef, 4>& modes, size_t numModes, float pitchMod = 1.0f, float voicePan = 0.0f) noexcept -> Voice {
        Voice v{};
        v.reset();
        v.active = true;
        v.type = VoiceType::ModalCard;
        v.soundId = FoleySound::Snap;
        v.delaySec = std::max(0.0f, delay);
        v.intensity = amp;
        v.pitchMod = pitchMod;
        v.pan = std::clamp(voicePan + nextNoise() * 0.035f * varScale, -1.0f, 1.0f);

        float maxDecay = 0.035f;
        for (size_t i = 0; i < std::min<size_t>(numModes, 4); ++i) {
            float f = modes[i].freqBase * (1.0f + nextNoise() * modes[i].freqDev * varScale) * pitchMod;
            float d = modes[i].decayBase * (1.0f + nextNoise() * modes[i].decayDev * varScale);
            float q = (modes[i].q > 0.5f) ? modes[i].q : (kPi * f * d);
            maxDecay = std::max(maxDecay, d * 2.5f);
            v.modeGains[i] = modes[i].gain;

            if (i == 0) v.biquad1.c = makeBandpass(f, q, sr);
            else if (i == 1) v.biquad2.c = makeBandpass(f, q, sr);
            else if (i == 2) v.biquad3.c = makeBandpass(f, q, sr);
            else if (i == 3) v.biquad4.c = makeBandpass(f, q, sr);
        }
        float feltCutoff = pp.feltDampingCutoff * (1.0f + nextNoise() * 0.08f * varScale);
        v.biquad5.c = makeLowpass(feltCutoff, 0.707f, sr);
        v.durationSec = std::clamp(maxDecay, 0.025f, 0.080f);
        return v;
    };

    // Helper to spawn a pre-snap thumb peel friction voice
    auto makePeelVoice = [&](float delay, float amp, float duration = 0.018f, float cutoff = 6800.0f, float voicePan = 0.0f) noexcept -> Voice {
        Voice v{};
        v.reset();
        v.active = true;
        v.type = VoiceType::PeelFriction;
        v.soundId = FoleySound::Slide;
        v.delaySec = std::max(0.0f, delay);
        v.durationSec = std::clamp(duration * (1.0f + nextNoise() * 0.15f * varScale), 0.006f, 0.045f);
        v.intensity = amp;
        v.pan = std::clamp(voicePan + nextNoise() * 0.035f * varScale, -1.0f, 1.0f);
        v.velvetIdx = static_cast<float>(nextRng() % kNoiseBufferSize);
        v.velvetPlaybackRate = 1.0f + (nextNoise() * 0.15f * varScale);

        float fCenter = cutoff * (1.0f + nextNoise() * 0.08f * varScale);
        v.biquad1.c = makeBandpass(fCenter, 1.4f, sr);
        return v;
    };

    auto dispatchModalSound = [&](const FoleySoundDef& def, float trigAmp, float trigPan) noexcept {
        float pitchJitter = (1.0f + (nextNoise() * 0.045f * varScale)) * trigPitch;
        float peelDur = def.peelFriction.durationBase * (1.0f + nextNoise() * def.peelFriction.durationDev * varScale);
        float snapDelay = (def.peelFriction.gainBase > 0.01f) ? peelDur : 0.0f;
        float landingDelay = snapDelay + def.landing.delayBase * (1.0f + nextNoise() * def.landing.delayDev * varScale);

        // 1. Peel friction
        if (def.peelFriction.gainBase > 0.01f) {
            allocateVoice(makePeelVoice(0.0f, trigAmp * def.peelFriction.gainBase, peelDur, def.peelFriction.filterCutoff, trigPan));
        }

        // 2. Modal card snap
        allocateVoice(makeModalSnapVoice(snapDelay, trigAmp * def.gainBase, def.modes, def.numModes, pitchJitter, trigPan));

        // 3. Landing thud
        if (def.landing.gainBase > 0.01f) {
            allocateVoice(makeDropVoice(landingDelay, trigAmp * def.landing.gainBase, trigPan));
            // Optional double tap
            if (def.landing.doubleTapChance > 0.01f && (static_cast<float>(nextRng() % 1000) / 1000.0f) < def.landing.doubleTapChance * varScale) {
                float split = def.landing.doubleTapSplit * (1.0f + nextNoise() * 0.15f * varScale);
                allocateVoice(makeDropVoice(landingDelay + split, trigAmp * def.landing.gainBase * 0.55f, trigPan));
            }
        }
    };

    // 0. Unified SoundRegistry wait-free dispatch (ResolvedSoundTable):
    // Applies user mute/gain/remap, active game specs, and active sound pack specs in O(1).
    const auto& soundTable = resolvedSoundTables_[activeSoundTableIdx_.load(std::memory_order_acquire)];
    if (soundId < kMaxRegisteredSounds && soundTable.slots[soundId].valid) {
        const auto& slot = soundTable.slots[soundId];
        if (slot.muted || slot.gainScale <= 0.0001f) {
            return;
        }
        intensity *= slot.gainScale;
        pitchScale = std::clamp(pitchScale * slot.pitchScale, 0.25f, 4.0f);
        trigPitch = std::clamp(pitchScale, 0.55f, 1.85f);

        switch (slot.spec.backend) {
            case SoundBackendType::EatSfxr: {
                const uint8_t sfxSlot = static_cast<uint8_t>(nextSfxrSlot_ % kMaxSfxrVoices);
                nextSfxrSlot_ = static_cast<uint8_t>((sfxSlot + 1) % kMaxSfxrVoices);
                sfxrVoices_[sfxSlot].start(slot.spec.sfxrParams, sr, pitchScale, intensity, nextRng());

                Voice v{};
                v.reset();
                v.active = true;
                v.type = VoiceType::EatSfxr;
                v.soundId = soundId;
                v.sfxrSlot = sfxSlot;
                v.durationSec = 2.0f;
                v.intensity = intensity;
                v.pitchMod = pitchScale;
                v.pan = std::clamp(pan, -1.0f, 1.0f);
                allocateVoice(v);
                return;
            }
            case SoundBackendType::Modal: {
                dispatchModalSound(slot.spec.foleyDef, intensity, pan + slot.spec.foleyDef.panBase);
                return;
            }
            case SoundBackendType::CustomDSP: {
                allocateVoice(makeCustomVoice(slot.spec.foleyDef, 0.0f, intensity, pan + slot.spec.foleyDef.panBase));
                return;
            }
            case SoundBackendType::BuiltinPhysical:
            case SoundBackendType::Sequence:
            case SoundBackendType::Alias: {
                intensity *= slot.spec.foleyDef.gainBase;
                pan = std::clamp(pan + slot.spec.foleyDef.panBase, -1.0f, 1.0f);
                soundId = slot.spec.builtinRoutineId;
                break;
            }
        }
    } else {
        // Legacy fallback for any unregistered IDs outside SoundRegistry
        if (soundId < FoleySound::MaxCoreSounds && bank.coreSounds[soundId].hasModalResonators) {
            dispatchModalSound(bank.coreSounds[soundId], intensity, pan + bank.coreSounds[soundId].panBase);
            return;
        }
        for (const auto& cDef : bank.customSounds) {
            if (cDef.soundId == soundId) {
                if (cDef.hasModalResonators) {
                    dispatchModalSound(cDef, intensity, pan + cDef.panBase);
                    return;
                }
                allocateVoice(makeCustomVoice(cDef, 0.0f, intensity, pan + cDef.panBase));
                return;
            }
        }
        if (soundId < FoleySound::MaxCoreSounds && bank.coreSounds[soundId].isCustom) {
            allocateVoice(makeCustomVoice(bank.coreSounds[soundId], 0.0f, intensity, pan + bank.coreSounds[soundId].panBase));
            return;
        }
        if (soundId < FoleySound::MaxCoreSounds) {
            intensity *= bank.coreSounds[soundId].gainBase;
            pan = std::clamp(pan + bank.coreSounds[soundId].panBase, -1.0f, 1.0f);
        }
    }

    // 2. HD Physical Procedural Synthesis Routines (Built-in LPC-16, Dirac snaps, 2-stage touchdown, discrete riffle):
    switch (soundId) {
        case FoleySound::Snap: {
            // Physical Card Tap modeled from cardsounds/card-tap.wav with organic pitch & length variation
            tapAlternator_++;
            float pitchCycle = (static_cast<float>((tapAlternator_ * 3) % 7) - 3.0f) * 0.022f;
            float pitchJitter = std::clamp((1.0f + (pitchCycle + nextNoise() * 0.055f) * varScale) * trigPitch, 0.60f, 1.65f);

            float lenCycle = (static_cast<float>((tapAlternator_ * 5) % 9) - 4.0f) * 0.038f;
            float lengthScale = std::clamp(1.0f + (lenCycle + nextNoise() * 0.12f) * varScale, 0.74f, 1.32f);

            float tapAmp = intensity * (1.0f + nextNoise() * 0.07f * varScale);
            float tapPan = std::clamp(pan + ((static_cast<float>(tapAlternator_ % 5) - 2.0f) * 0.015f * varScale), -1.0f, 1.0f);
            allocateVoice(makeTapVoice(0.0f, tapAmp, pitchJitter, lengthScale, tapPan));
            break;
        }

        case FoleySound::Deal: {
            // Authentic Deal swipe modeled directly from cardsounds/deal-series.wav
            // Structure: Crisp high-freq deck-lift flick (t=0) + accelerating high-freq baize swell (t=2ms) + light touchdown tap (t=slideDur)
            dealAlternator_++;
            float dealPan = std::clamp(pan + ((static_cast<float>(dealAlternator_ % 5) - 2.0f) * 0.035f * varScale), -1.0f, 1.0f);
            float pitchOffset = std::clamp((1.0f + ((static_cast<float>(dealAlternator_ % 9) - 4.0f) * 0.042f * varScale) + (nextNoise() * 0.075f * varScale)) * trigPitch, 0.65f, 1.70f);

            // Variable swipe duration matching empirical deals in deal-series.wav (~52ms to ~122ms)
            static constexpr std::array<float, 7> kDealDurations = { 0.056f, 0.074f, 0.092f, 0.064f, 0.108f, 0.082f, 0.118f };
            float baseDur = kDealDurations[dealAlternator_ % kDealDurations.size()];
            float slideDur = std::clamp(baseDur * (1.0f + nextNoise() * 0.14f * varScale), 0.048f, 0.132f);
            float slideAmp = 1.12f * intensity * (1.0f + nextNoise() * 0.08f * varScale);

            // 1. Crisp deck-lift flick (high-frequency edge snap, ~3.4-4.5kHz)
            float liftAmp = 0.22f * intensity * (1.0f + nextNoise() * 0.10f * varScale);
            allocateVoice(makeSnapVoice(0.0f, liftAmp, std::clamp(pitchOffset * 1.15f, 0.70f, 1.75f), dealPan));

            // 2. High-frequency swell card glide across baize (accelerates from t=0 up to slideDur)
            allocateVoice(makeSlideVoice(0.002f, slideAmp, slideDur, dealPan, true, pitchOffset));

            // 3. Light high-frequency arrival touchdown tap right at the end of the slide (no sub-bass thump)
            float hitDelay = std::max(0.020f, slideDur - (0.005f + std::abs(nextNoise()) * 0.004f * varScale));
            float hitAmp = 0.52f * intensity * (1.0f + nextNoise() * 0.10f * varScale);
            allocateVoice(makeDropVoice(hitDelay, hitAmp, dealPan, true, pitchOffset));
            break;
        }

        case FoleySound::Place: {
            // Table Drop / Thud (card landing on surface with 3-stage physical contact)
            placeAlternator_++;
            float pitchCycle = (static_cast<float>((placeAlternator_ * 5) % 9) - 4.0f) * 0.045f;
            float dropPitch = std::clamp((1.0f + (pitchCycle + nextNoise() * 0.07f) * varScale) * trigPitch, 0.62f, 1.70f);

            float lenCycle = (static_cast<float>((placeAlternator_ * 3) % 7) - 3.0f) * 0.06f;
            float lengthScale = std::clamp(1.0f + (lenCycle + nextNoise() * 0.10f) * varScale, 0.76f, 1.30f);

            float dropPan = std::clamp(pan + ((static_cast<float>(placeAlternator_ % 5) - 2.0f) * 0.03f * varScale), -1.0f, 1.0f);
            float dropAmp = intensity * (1.0f + nextNoise() * 0.09f * varScale);
            allocateVoice(makeDropVoice(0.0f, dropAmp, dropPan, false, dropPitch, lengthScale));
            break;
        }

        case FoleySound::Shuffle: {
            // Authentic Single-Voice Procedural Riffle Cascade
            // Physical model: Interleaving card flutter friction with dynamic PhISEM micro-snap releases & Baize gather
            const auto style = shuffleStyle_.load(std::memory_order_relaxed);
            allocateVoice(makeShuffleRiffleVoice(style, 0.0f, intensity, pan));
            break;
        }

        case FoleySound::TexasPitch: {
            // Texas Pitch (4 crisp dealer tosses with trailing friction)
            static constexpr std::array<float, 4> kTossDurs = { 0.078f, 0.064f, 0.092f, 0.070f };
            for (int i = 0; i < 4; ++i) {
                float tossDelay = static_cast<float>(i) * 0.138f + (nextNoise() * 0.008f * varScale);
                float slideDur = kTossDurs[i % 4] * (1.0f + nextNoise() * 0.12f * varScale);
                float pitch = std::clamp((0.96f + static_cast<float>(i) * 0.045f + nextNoise() * 0.05f * varScale) * trigPitch, 0.65f, 1.70f);
                float tossPan = std::clamp(pan + (static_cast<float>(i) - 1.5f) * 0.09f * varScale, -1.0f, 1.0f);
                float tossAmp = intensity * 0.92f * (1.0f + nextNoise() * 0.06f * varScale);

                // Lift
                allocateVoice(makeSnapVoice(tossDelay, tossAmp * 0.20f, std::clamp(pitch * 1.12f, 0.70f, 1.75f), tossPan));
                // Swell slide
                allocateVoice(makeSlideVoice(tossDelay + 0.002f, tossAmp * 1.08f, slideDur, tossPan, true, pitch));
                // Light arrival tap
                float hitDelay = tossDelay + slideDur - 0.006f;
                allocateVoice(makeDropVoice(hitDelay, tossAmp * 0.50f, tossPan, true, pitch));
            }
            break;
        }

        case FoleySound::Flip: {
            // Turnover Flip (Edge peel friction into crisp snap & drop)
            dealAlternator_++;
            float flipPan = std::clamp(pan + nextNoise() * 0.035f * varScale, -1.0f, 1.0f);
            float slideDur = 0.085f * (1.0f + nextNoise() * 0.08f * varScale);
            float contactDelay = slideDur + 0.015f + std::abs(nextNoise()) * 0.010f * varScale;
            float snapPitch = std::clamp(1.10f * (1.0f + nextNoise() * 0.04f * varScale) * trigPitch, 0.65f, 1.75f);

            allocateVoice(makeSlideVoice(0.0f, intensity * 1.15f, slideDur, flipPan, false, trigPitch));
            allocateVoice(makeSnapVoice(contactDelay, intensity * 0.50f, snapPitch, flipPan));
            allocateVoice(makeDropVoice(contactDelay, intensity * 0.85f, flipPan, false, trigPitch));
            break;
        }

        case FoleySound::Slide: {
            // Standalone card drag / glide sweep across felt
            float slideDur = std::clamp(0.12f * (1.0f + nextNoise() * 0.12f * varScale), 0.07f, 0.25f);
            float slideAmp = intensity * 0.90f * (1.0f + nextNoise() * 0.08f * varScale);
            float slidePan = std::clamp(pan + nextNoise() * 0.04f * varScale, -1.0f, 1.0f);
            allocateVoice(makeSlideVoice(0.0f, slideAmp, slideDur, slidePan, false, trigPitch));
            break;
        }

        case FoleySound::Drag: {
            // Dual-band airborne card-drag: soft lower air-displacement whoosh + delicate high paper-edge air whisper
            // (scoops out boxy 1-3 kHz mud while staying half as loud and seamlessly Hann-windowed)
            Voice v{};
            v.reset();
            v.active = true;
            v.type = VoiceType::Drag;
            v.soundId = FoleySound::Drag;
            v.durationSec = std::clamp(0.15f * (1.0f + nextNoise() * 0.14f * varScale), 0.11f, 0.22f);
            v.intensity = intensity * (1.0f + nextNoise() * 0.06f * varScale);
            v.pan = std::clamp(pan + nextNoise() * 0.04f * varScale, -1.0f, 1.0f);
            v.continuousIdx = static_cast<float>(nextRng() % kNoiseBufferSize);
            v.velvetIdx = static_cast<float>(nextRng() % kNoiseBufferSize);
            v.velvetPlaybackRate = std::clamp(0.90f + nextNoise() * 0.18f * varScale, 0.65f, 1.35f);

            // Cutoff gently scales with drag speed (intensity ~0.19..0.45), pitchScale, physical params, and surface material
            const float dampingRatio = std::clamp(pp.feltDampingCutoff / 7500.0f, 0.45f, 1.85f);
            const float rigidityRatio = std::clamp(pp.cardRigidityFreq / 3200.0f, 0.55f, 1.85f);
            const SurfaceAcousticMaterial surf = surfaceMaterial_.load(std::memory_order_relaxed);
            float dragHp = 110.0f;
            float dragLpMult = 1.0f;
            float airBpFreq = 4600.0f;
            switch (surf) {
                case SurfaceAcousticMaterial::Sand:    dragHp = 180.0f; dragLpMult = 1.12f; airBpFreq = 5200.0f; break;
                case SurfaceAcousticMaterial::Stone:   dragHp = 150.0f; dragLpMult = 1.15f; airBpFreq = 5400.0f; break;
                case SurfaceAcousticMaterial::Metal:   dragHp = 160.0f; dragLpMult = 1.18f; airBpFreq = 5800.0f; break;
                case SurfaceAcousticMaterial::Wood:    dragHp = 130.0f; dragLpMult = 1.05f; airBpFreq = 4700.0f; break;
                case SurfaceAcousticMaterial::Moss:    dragHp = 110.0f; dragLpMult = 0.82f; airBpFreq = 3600.0f; break;
                case SurfaceAcousticMaterial::Leather: dragHp = 100.0f; dragLpMult = 0.90f; airBpFreq = 4100.0f; break;
                default: break;
            }
            float speedNorm = std::clamp((intensity - 0.18f) / 0.28f, 0.0f, 1.0f);
            // Lower, warmer air-whoosh cutoff (~440..780 Hz) instead of boxy 800..1360 Hz
            float baseLp = 440.0f + speedNorm * 340.0f;
            float lpFreq = std::clamp(baseLp * dragLpMult * trigPitch * (0.55f + 0.45f * dampingRatio) * (1.0f + nextNoise() * 0.10f * varScale), 260.0f, 1650.0f);
            // Parallel high air-whisper bandpass (~3.6..6.8 kHz, gentle broad Q)
            float hiFreq = std::clamp((airBpFreq + speedNorm * 1400.0f) * trigPitch * (0.65f + 0.35f * rigidityRatio) * (1.0f + nextNoise() * 0.08f * varScale), 2600.0f, 8800.0f);

            v.biquad1.c = makeHighpass(dragHp, 0.707f, sr);
            v.biquad2.c = makeLowpass(lpFreq, 0.80f, sr);
            v.biquad3.c = makeLowpass(lpFreq * 1.40f, 0.707f, sr);
            v.biquad4.c = makeBandpass(hiFreq, 0.95f, sr); // Delicate airy paper-edge whisper
            v.combDelaySamples = 0.0f;
            v.lfoPhase = 0.0f;
            allocateVoice(v);
            break;
        }

        case FoleySound::SpectreWhisper:
        default: {
            // Ethereal ZAngband Nether-Sight shimmer
            float jitter = (1.0f + (nextNoise() * 0.035f * varScale)) * trigPitch;
            Voice v{};
            v.reset();
            v.active = true;
            v.type = VoiceType::SpectreWhisper;
            v.soundId = FoleySound::SpectreWhisper;
            v.intensity = intensity;
            v.pitchMod = jitter;
            v.pan = std::clamp(pan + nextNoise() * 0.06f * varScale, -1.0f, 1.0f);
            v.durationSec = 0.350f;
            v.phaseBody = 396.0f * jitter;
            v.biquad1.c = makeBandpass(880.0f * jitter, 2.5f, sr);
            allocateVoice(v);
            break;
        }
        case FoleySound::MagicTine: {
            float jitter = (1.0f + (nextNoise() * 0.08f * varScale)) * trigPitch;
            Voice v{};
            v.reset();
            v.active = true;
            v.type = VoiceType::MagicTine;
            v.soundId = FoleySound::MagicTine;
            v.intensity = intensity;
            v.pitchMod = jitter;
            v.pan = std::clamp(pan + nextNoise() * 0.14f * varScale, -1.0f, 1.0f);
            v.durationSec = 0.10f;
            v.biquad1.c = makeBandpass(2800.0f * jitter, 1.4f, sr);
            v.biquad2.c = makeHighpass(4800.0f * jitter, 0.707f, sr);
            allocateVoice(v);
            break;
        }
        case FoleySound::Streak: {
            // Powered by EatSfxr engine (routed through the same Foley stereo pan + room acoustics bus)
            const float streakPitch = std::clamp(pitchScale, 0.50f, 4.00f);
            eatsfxr::Params sp = eatsfxr::presetStreak();
            const uint8_t slot = static_cast<uint8_t>(nextSfxrSlot_ % kMaxSfxrVoices);
            nextSfxrSlot_ = static_cast<uint8_t>((slot + 1) % kMaxSfxrVoices);
            sfxrVoices_[slot].start(sp, sr, streakPitch, intensity, nextRng());

            Voice v{};
            v.reset();
            v.active = true;
            v.type = VoiceType::EatSfxr;
            v.soundId = FoleySound::Streak;
            v.sfxrSlot = slot;
            v.durationSec = 2.0f;
            v.intensity = intensity;
            v.pitchMod = streakPitch;
            v.pan = std::clamp(pan, -1.0f, 1.0f);
            allocateVoice(v);
            break;
        }
    }
}

void AudioFoleyEngine::registerSfxrPreset(const std::string& name, const eatsfxr::Params& params) {
    if (name.empty()) return;
    std::string key = name;
    for (char& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    {
        std::lock_guard<std::mutex> lock(sfxrPresetMutex_);
        sfxrPresets_[key] = params;
    }
    SoundSpec spec{};
    spec.backend = SoundBackendType::EatSfxr;
    spec.sfxrParams = params;
    setGameSoundSpec(key, spec);
}

void AudioFoleyEngine::clearSfxrPresets() {
    {
        std::lock_guard<std::mutex> lock(sfxrPresetMutex_);
        sfxrPresets_.clear();
    }
    clearGameScopedSounds();
}

void AudioFoleyEngine::triggerSfxrParams(const eatsfxr::Params& params, float intensity, float pan, float pitchScale) {
    if (!initialized_) return;
    const uint32_t w = sfxrWriteIdx_.load(std::memory_order_relaxed);
    const uint32_t r = sfxrReadIdx_.load(std::memory_order_acquire);
    if (w - r >= kSfxrQueueCap) return;
    sfxrCmdQueue_[w % kSfxrQueueCap] = SfxrCmd{
        params,
        std::clamp(intensity, 0.0f, 2.0f),
        std::clamp(pan, -1.0f, 1.0f),
        std::clamp(pitchScale, 0.25f, 4.0f)
    };
    sfxrWriteIdx_.store(w + 1u, std::memory_order_release);
}

bool AudioFoleyEngine::triggerSfxr(const std::string& name, float intensity, float pan, float pitchScale) {
    if (name.empty()) return false;
    // Prefer unified SoundRegistry so sound packs & user overrides (volume/mute/remap) apply seamlessly
    SoundHandle h = resolveSoundHandle(name);
    if (h != kInvalidSoundHandle) {
        triggerSound(h, intensity, pan, pitchScale);
        return true;
    }
    std::string key = name;
    for (char& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    {
        std::lock_guard<std::mutex> lock(sfxrPresetMutex_);
        auto it = sfxrPresets_.find(key);
        if (it != sfxrPresets_.end()) {
            triggerSfxrParams(it->second, intensity, pan, pitchScale);
            return true;
        }
    }
    return false;
}

void AudioFoleyEngine::mixSamples(float* outInterleavedStereo, uint32_t frameCount, uint32_t sampleRate) noexcept {
    struct AudioEpochGuard {
        std::atomic<uint32_t>& epoch;
        explicit AudioEpochGuard(std::atomic<uint32_t>& e) noexcept : epoch(e) {
            epoch.fetch_add(1u, std::memory_order_acq_rel);
        }
        ~AudioEpochGuard() noexcept {
            epoch.fetch_add(1u, std::memory_order_release);
        }
    } epochGuard{audioCallbackEpoch_};

    const float sr = (sampleRate > 8000.0f) ? static_cast<float>(sampleRate) : 48000.0f;

    // Process queued triggers from the main thread
    uint32_t r = readIdx_.load(std::memory_order_relaxed);
    uint32_t w = writeIdx_.load(std::memory_order_acquire);
    while (r != w) {
        const auto& cmd = cmdQueue_[r % kQueueCapacity];
        handleTrigger(cmd.soundId, cmd.intensity, cmd.pan, sr, cmd.pitchScale, cmd.posY, cmd.posZ);
        ++r;
    }
    readIdx_.store(r, std::memory_order_release);

    // Drain lock-free EatSfxr trigger queue onto the shared Foley spatial/reverb bus
    uint32_t srR = sfxrReadIdx_.load(std::memory_order_relaxed);
    const uint32_t srW = sfxrWriteIdx_.load(std::memory_order_acquire);
    while (srR != srW) {
        const auto& scmd = sfxrCmdQueue_[srR % kSfxrQueueCap];
        const uint8_t slot = static_cast<uint8_t>(nextSfxrSlot_ % kMaxSfxrVoices);
        nextSfxrSlot_ = static_cast<uint8_t>((slot + 1) % kMaxSfxrVoices);
        sfxrVoices_[slot].start(scmd.params, sr, scmd.pitchScale, scmd.intensity, nextRng());

        Voice v{};
        v.reset();
        v.active = true;
        v.type = VoiceType::EatSfxr;
        v.soundId = FoleySound::Streak;
        v.sfxrSlot = slot;
        v.durationSec = 2.5f;
        v.intensity = scmd.intensity;
        v.pitchMod = scmd.pitchScale;
        v.pan = scmd.pan;
        allocateVoice(v);
        ++srR;
    }
    sfxrReadIdx_.store(srR, std::memory_order_release);

    const float fadeTarget = transitionFadeTarget_.load(std::memory_order_acquire);
    const float fadeDur = std::max(0.005f, transitionFadeDuration_.load(std::memory_order_relaxed));

    if (muted_.load(std::memory_order_relaxed)) {
        transitionFadeGain_ = fadeTarget;
        transitionFadeGainObserved_.store(transitionFadeGain_, std::memory_order_release);
        if (fadeTarget <= 0.0005f) {
            transitionSilenceCallbacks_.fetch_add(1u, std::memory_order_release);
        }
        std::fill(outInterleavedStereo, outInterleavedStereo + frameCount * 2, 0.0f);
        return;
    }

    if (fadeTarget <= 0.0005f && transitionFadeGain_ <= 0.0005f) {
        transitionFadeGain_ = 0.0f;
        transitionFadeGainObserved_.store(0.0f, std::memory_order_release);
        transitionSilenceCallbacks_.fetch_add(1u, std::memory_order_release);
        std::fill(outInterleavedStereo, outInterleavedStereo + frameCount * 2, 0.0f);
        return;
    }
    const float foleyVol = foleyVolume_.load(std::memory_order_relaxed);
    const float ambVol = ambienceVolume_.load(std::memory_order_relaxed);
    const float musicVol = musicVolume_.load(std::memory_order_relaxed);

    // Sync space acoustics (open-air EQ + shared early-reflection FIR + 4-line Hadamard FDN)
    // only when ambience or sample rate changes.
    const uint32_t curAmbGen = ambienceGeneration_.load(std::memory_order_acquire);
    const bool curAmbEnabled = ambienceEnabled_.load(std::memory_order_acquire);
    if (curAmbGen != lastAcousticGen_ || curAmbEnabled != lastAcousticEnabled_ || std::abs(sr - lastAcousticSampleRate_) > 1.0f) {
        if (curAmbEnabled) {
            const auto& env = ambienceBanks_[activeAmbienceBankIdx_.load(std::memory_order_acquire)];
            SpaceAcousticProfile prof = env.acoustics.hasExplicitOverride ? env.acoustics : inferSpaceAcoustics(env.id);
            rebuildSpaceAcoustics(prof, sr);
        } else {
            SpaceAcousticProfile neutral{};
            rebuildSpaceAcoustics(neutral, sr);
        }
        lastAcousticGen_ = curAmbGen;
        lastAcousticEnabled_ = curAmbEnabled;
        lastAcousticSampleRate_ = sr;
    }

    // Process in fixed-size chunks so shared space send buffers stay L1-resident with zero heap allocations
    uint32_t frameOffset = 0;
    while (frameOffset < frameCount) {
        const uint32_t chunk = std::min<uint32_t>(static_cast<uint32_t>(kSpaceChunkFrames), frameCount - frameOffset);
        mixChunk(outInterleavedStereo + frameOffset * 2, chunk, sr, foleyVol, ambVol, musicVol);
        frameOffset += chunk;
    }

    // Apply click-free master transition fade envelope (e.g. around preset switches)
    if (transitionFadeGain_ < 0.9999f || fadeTarget < 0.9999f) {
        const float step = 1.0f / std::max(1.0f, sr * fadeDur);
        for (uint32_t f = 0; f < frameCount; ++f) {
            if (transitionFadeGain_ < fadeTarget) {
                transitionFadeGain_ = std::min(fadeTarget, transitionFadeGain_ + step);
            } else if (transitionFadeGain_ > fadeTarget) {
                transitionFadeGain_ = std::max(fadeTarget, transitionFadeGain_ - step);
            }
            const float g = transitionFadeGain_;
            const float shaped = g * g * (3.0f - 2.0f * g);
            outInterleavedStereo[f * 2 + 0] *= shaped;
            outInterleavedStereo[f * 2 + 1] *= shaped;
        }
    }
    transitionFadeGainObserved_.store(transitionFadeGain_, std::memory_order_release);
}

void AudioFoleyEngine::mixChunk(float* outInterleavedStereo, uint32_t frameCount, float sr,
                                float foleyVol, float ambVol, float musicVol) noexcept {
    const float dt = 1.0f / sr;
    const auto& bank = soundBanks_[activeBankIndex_.load(std::memory_order_acquire)];
    const auto& pp = bank.physicalParams;
    const auto& velvetBuf = velvetNoiseBuffers_[activeVelvetIdx_.load(std::memory_order_acquire)];
    const bool hasVelvet = !velvetBuf.empty();
    const bool hasContinuous = !continuousNoiseBuffer_.empty();

    const bool hasSpaceBus = (numEarlyReflTaps_ > 0 && earlyReflWetGain_ > 0.001f) || sharedFdn_.active;
    if (hasSpaceBus) {
        std::fill_n(spaceEarlySendL_.data(), frameCount, 0.0f);
        std::fill_n(spaceEarlySendR_.data(), frameCount, 0.0f);
        std::fill_n(spaceLateSendL_.data(), frameCount, 0.0f);
        std::fill_n(spaceLateSendR_.data(), frameCount, 0.0f);
    }

    // Fast-path: detect active voices once per chunk to eliminate idle overhead
    uint8_t activeVoiceIndices[kMaxVoices];
    uint8_t activeCount = 0;
    for (uint8_t vi = 0; vi < static_cast<uint8_t>(voices_.size()); ++vi) {
        if (voices_[vi].active) {
            activeVoiceIndices[activeCount++] = vi;
        }
    }
    if (activeCount == 0) {
        std::fill_n(outInterleavedStereo, frameCount * 2, 0.0f);
        mixAmbience(outInterleavedStereo, frameCount, sr, ambVol);
        mixMusic(outInterleavedStereo, frameCount, sr, musicVol);
        if (hasSpaceBus) {
            mixSharedSpace(outInterleavedStereo, frameCount);
        }
        mixVoiceWav(outInterleavedStereo, frameCount);
        return;
    }

    for (uint32_t f = 0; f < frameCount; ++f) {
        float mixL = 0.0f;
        float mixR = 0.0f;

        for (uint8_t vi = 0; vi < activeCount; ++vi) {
            auto& v = voices_[activeVoiceIndices[vi]];
            if (!v.active) continue;

            if (v.delaySec > 0.0f) {
                v.delaySec -= dt;
                continue;
            }

            v.ageSec += dt;
            if (v.ageSec >= v.durationSec) {
                v.active = false;
                continue;
            }

            v.subCounter++;
            const float normAge = v.ageSec / std::max(0.0001f, v.durationSec);
            float sample = 0.0f;

            if (v.isCustomDSP) {
                const float noise = nextNoise();
                for (size_t li = 0; li < v.numLayers; ++li) {
                    auto& l = v.layers[li];
                    if (!l.active) continue;

                    float raw = 0.0f;
                    float curFreq = l.fStart + (l.fEnd - l.fStart) * normAge;
                    l.phase += curFreq * dt;
                    if (l.phase >= 1.0f) l.phase -= std::floor(l.phase);

                    switch (l.generator) {
                        case FoleyGenerator::Sine:
                            raw = std::sin(l.phase * kTwoPi);
                            break;
                        case FoleyGenerator::Triangle:
                            raw = std::abs(l.phase * 4.0f - 2.0f) - 1.0f;
                            break;
                        case FoleyGenerator::Square:
                            raw = (l.phase < l.dutyCycle) ? 0.85f : -0.85f;
                            break;
                        case FoleyGenerator::Saw:
                            raw = l.phase * 2.0f - 1.0f;
                            break;
                        case FoleyGenerator::Noise:
                        default:
                            raw = noise;
                            break;
                    }

                    float filtered = (l.filterType != FoleyFilter::None) ? l.filter.process(raw) : raw;

                    float env = 0.0f;
                    switch (l.envelope) {
                        case FoleyEnvelope::Exponential:
                            env = std::exp(-l.decayRate * normAge);
                            break;
                        case FoleyEnvelope::HalfSine:
                            env = std::sin(normAge * kPi);
                            break;
                        case FoleyEnvelope::AttackRelease: {
                            float att = (l.attackSec > 0.0001f) ? std::clamp(v.ageSec / l.attackSec, 0.0f, 1.0f) : 1.0f;
                            float dec = std::exp(-l.decayRate * normAge);
                            env = att * dec;
                            break;
                        }
                        case FoleyEnvelope::PunchSub:
                            env = (normAge * 12.0f) * std::exp(-l.decayRate * normAge);
                            break;
                        case FoleyEnvelope::LinearDecay:
                            env = std::max(0.0f, 1.0f - normAge);
                            break;
                        default:
                            env = std::exp(-l.decayRate * normAge);
                            break;
                    }

                    sample += filtered * env * l.weight;
                }
                sample *= v.intensity;
            } else {
                switch (v.type) {
                    case VoiceType::ModalCard: {
                        float impulse = 0.0f;
                        if (!v.impulseInjected) {
                            impulse = 1.0f;
                            v.impulseInjected = true;
                        }
                        float m1 = v.biquad1.process(impulse) * v.modeGains[0];
                        float m2 = v.biquad2.process(impulse) * v.modeGains[1];
                        float m3 = v.biquad3.process(impulse) * v.modeGains[2];
                        float m4 = v.biquad4.process(impulse) * v.modeGains[3];
                        float modalSum = m1 + m2 + m3 + m4;
                        float feltSig = v.biquad5.process(modalSum);
                        float env = std::exp(-v.ageSec * 45.0f);
                        sample = feltSig * env * v.intensity * 95.0f;
                        break;
                    }

                    case VoiceType::PeelFriction: {
                        if (hasVelvet) {
                            size_t vIdx = static_cast<size_t>(v.velvetIdx) % kNoiseBufferSize;
                            float velvet = velvetBuf[vIdx];
                            v.velvetIdx += v.velvetPlaybackRate;
                            if (v.velvetIdx >= static_cast<float>(kNoiseBufferSize)) v.velvetIdx -= static_cast<float>(kNoiseBufferSize);

                            float filtered = v.biquad1.process(velvet);
                            float att = std::min(1.0f, v.ageSec / std::max(0.002f, v.durationSec * 0.35f));
                            float dec = std::max(0.0f, 1.0f - (v.ageSec / v.durationSec));
                            float env = std::sin(att * kHalfPi) * dec;
                            sample = filtered * env * v.intensity * 1.5f;
                        }
                        break;
                    }

                    case VoiceType::Snap: {
                        const float finalFreq = pp.cardRigidityFreq * v.pitchMod;

                        // 1. Triangle Card Deflection Transient (sweeping down to 130Hz in 22ms)
                        float triOut = 0.0f;
                        if (v.ageSec < 0.022f) {
                            float norm22 = v.ageSec / 0.022f;
                            v.triFreq = std::max(130.0f, v.triFreq * v.triFreqStep);
                            v.phaseTri += v.triFreq * dt;
                            if (v.phaseTri >= 1.0f) v.phaseTri -= 1.0f;
                            float rawTri = std::abs(v.phaseTri * 4.0f - 2.0f) - 1.0f;
                            float triGain = 0.42f * v.intensity * std::exp(-8.34f * norm22);
                            triOut = v.biquad1.process(rawTri * triGain);
                        }

                        // 2. Core Velvet Noise Burst (sweeping down in 28ms, through snap BP -> air shelf -> felt cutoff)
                        float noiseOut = 0.0f;
                        if (v.ageSec < 0.038f && hasVelvet) {
                            size_t vIdx = static_cast<size_t>(v.velvetIdx) % kNoiseBufferSize;
                            float velvet = velvetBuf[vIdx];
                            v.velvetIdx += v.velvetPlaybackRate;
                            if (v.velvetIdx >= static_cast<float>(kNoiseBufferSize)) v.velvetIdx -= static_cast<float>(kNoiseBufferSize);

                            // Control-rate filter update every 16 samples for performance
                            if ((v.subCounter & 15) == 0) {
                                float norm28 = std::min(1.0f, v.ageSec / 0.028f);
                                float fSnap = finalFreq * std::pow(0.65f, norm28);
                                v.biquad2.c = makeBandpass(fSnap, 4.2f, sr);
                            }

                            float bp = v.biquad2.process(velvet);
                            float air = v.biquad3.process(bp);
                            float felt = v.biquad5.process(air);

                            float noiseGain = 0.0f;
                            if (v.ageSec < 0.0008f) {
                                noiseGain = 0.0001f + (0.85f * v.intensity - 0.0001f) * (v.ageSec / 0.0008f);
                            } else {
                                noiseGain = 0.85f * v.intensity * std::exp(-8.9f * ((v.ageSec - 0.0008f) / 0.0372f));
                            }
                            noiseOut = felt * noiseGain;
                        }

                        // 3. Dirac Edge-Snap Needle Pulse (9.4kHz square down to 1.8kHz in 2.5ms + Comb Dispersion)
                        float diracOut = 0.0f;
                        if (v.ageSec < 0.0025f && pp.edgeSnapCrispness > 0.05f) {
                            v.diracFreq = std::max(1800.0f, v.diracFreq * v.diracFreqStep);
                            v.phaseDirac += v.diracFreq * dt;
                            if (v.phaseDirac >= 1.0f) v.phaseDirac -= 1.0f;
                            float rawSquare = (v.phaseDirac < 0.5f) ? 0.90f : -0.90f;
                            float hp = v.biquad4.process(rawSquare);

                            float diracGain = 0.90f * pp.edgeSnapCrispness * v.intensity * std::exp(-8.9f * (v.ageSec / 0.0022f));
                            float sig = hp * diracGain;

                            // Comb dispersion / sweeping flanger delay
                            float curDelay = v.combDelaySamples;
                            if (pp.flangerDepth > 0.00001f) {
                                v.lfoPhase += pp.flangerRate * kTwoPi * dt;
                                if (v.lfoPhase >= kTwoPi) v.lfoPhase -= kTwoPi;
                                curDelay += (pp.flangerDepth * sr) * (0.5f + 0.5f * std::sin(v.lfoPhase));
                            }
                            curDelay = std::clamp(curDelay, 1.0f, static_cast<float>(Voice::kCombBufferSize - 2));

                            float readPos = static_cast<float>(v.combWriteIdx) - curDelay;
                            while (readPos < 0.0f) readPos += static_cast<float>(Voice::kCombBufferSize);
                            size_t i0 = static_cast<size_t>(readPos) % Voice::kCombBufferSize;
                            size_t i1 = (i0 + 1) % Voice::kCombBufferSize;
                            float frac = readPos - std::floor(readPos);
                            float delayed = v.combBuffer[i0] * (1.0f - frac) + v.combBuffer[i1] * frac;

                            float feedback = (pp.flangerDepth > 0.00001f) ? pp.flangerFeedback : 0.0f;
                            v.combBuffer[v.combWriteIdx] = sig + feedback * delayed;
                            diracOut = sig + 0.55f * delayed;
                            v.combWriteIdx = (v.combWriteIdx + 1) % Voice::kCombBufferSize;
                        }

                        sample = (triOut + noiseOut + diracOut) * 0.95f;
                        break;
                    }

                    case VoiceType::Tap: {
                        // Procedural Physical Card Tap modeled from cardsounds/card-tap.wav
                        float velvet = 0.0f;
                        if (hasVelvet) {
                            size_t vIdx = static_cast<size_t>(v.velvetIdx) % kNoiseBufferSize;
                            velvet = velvetBuf[vIdx];
                            v.velvetIdx += v.velvetPlaybackRate;
                            if (v.velvetIdx >= static_cast<float>(kNoiseBufferSize)) v.velvetIdx -= static_cast<float>(kNoiseBufferSize);
                        } else {
                            velvet = nextNoise();
                        }

                        float cont = nextNoise();
                        if (hasContinuous) {
                            size_t cIdx = static_cast<size_t>(v.continuousIdx) % kNoiseBufferSize;
                            cont = continuousNoiseBuffer_[cIdx] * 3.5f;
                            v.continuousIdx += 1.0f;
                            if (v.continuousIdx >= static_cast<float>(kNoiseBufferSize)) v.continuousIdx -= static_cast<float>(kNoiseBufferSize);
                        }

                        const float exc = cont * 0.55f + velvet * 0.45f;
                        const float bpMain = v.biquad1.process(exc);
                        const float bpAir  = v.biquad2.process(exc);
                        const float bpSnap = v.biquad3.process(exc);
                        const float bpBody = v.biquad4.process(cont);

                        const float lenScale = v.tapLengthScale;
                        const float attTap = std::min(1.0f, v.ageSec / 0.0004f);
                        const float tauTap = 0.0018f * lenScale;
                        float tapEnv = std::exp(-v.ageSec / tauTap);
                        if (v.ageSec >= v.tapBounceDelaySec) {
                            const float bounceAge = v.ageSec - v.tapBounceDelaySec;
                            tapEnv += v.tapBounceGain * std::exp(-bounceAge / (0.0009f * lenScale));
                        }
                        tapEnv *= attTap;

                        const float tauBody = 0.0024f * lenScale;
                        const float bodyEnv = attTap * std::exp(-v.ageSec / tauBody);

                        const float crispOut = (bpMain * 1.25f + bpAir * 0.65f + bpSnap * 0.32f) * tapEnv
                                             + (bpBody * v.tapBodyGain) * bodyEnv;
                        const float feltCrisp = v.biquad5.process(crispOut);

                        // Warm finger/table coupling thump (74Hz -> 54Hz)
                        v.dropFreq = std::max(30.0f, v.dropFreq * v.dropFreqStep);
                        v.phaseSine += v.dropFreq * dt;
                        if (v.phaseSine >= 1.0f) v.phaseSine -= 1.0f;
                        const float thumpAtt = std::min(1.0f, v.ageSec / 0.0012f);
                        const float thumpEnv = thumpAtt * std::exp(-v.ageSec / (0.010f * lenScale));
                        const float thumpOut = std::sin(v.phaseSine * kTwoPi) * v.tapThumpGain * thumpEnv;

                        sample = (feltCrisp + thumpOut) * v.intensity * 1.15f;
                        break;
                    }

                    case VoiceType::Slide: {
                        // 100% Procedural LPC-16 Cellulose Multi-Formant Synthesis
                        // Derived from cardsounds/deal-series.wav (LSD = 1.08 dB)
                        // Captures authentic paper cellulose resonance (3.5kHz, 6.3kHz, 11.0kHz, 13.7kHz)
                        float inNoise = 0.0f;
                        if (hasVelvet) {
                            size_t vIdx = static_cast<size_t>(v.velvetIdx) % kNoiseBufferSize;
                            inNoise = velvetBuf[vIdx] * 0.70f;
                            v.velvetIdx += v.velvetPlaybackRate;
                            if (v.velvetIdx >= static_cast<float>(kNoiseBufferSize)) v.velvetIdx -= static_cast<float>(kNoiseBufferSize);
                        }
                        if (hasContinuous) {
                            size_t cIdx = static_cast<size_t>(v.continuousIdx) % kNoiseBufferSize;
                            inNoise += continuousNoiseBuffer_[cIdx] * 0.30f;
                            v.continuousIdx += 1.0f;
                        }
                        if (!hasVelvet && !hasContinuous) {
                            inNoise = nextNoise();
                        }

                        // All-Pole LPC-16 Multi-Formant Recursion:
                        float lpcOut = kLpcDealGain * inNoise;
                        size_t curIdx = v.lpcIdx;
                        for (size_t k = 0; k < 16; ++k) {
                            size_t prevPos = (curIdx - 1 - k) & 15;
                            lpcOut -= kLpcDeal[k] * v.lpcHistory[prevPos];
                        }
                        v.lpcHistory[curIdx] = lpcOut;
                        v.lpcIdx = static_cast<uint8_t>((curIdx + 1) & 15);

                        // Felt acoustic damping lowpass (or deal HPF) + Air presence shelf
                        float feltFiltered = v.biquad1.process(lpcOut);
                        float airFiltered = v.biquad2.process(feltFiltered);
                        float flexFiltered = v.biquad3.process(inNoise) * 0.25f;

                        // Envelope selection: accelerating swell for deal swipes vs smooth ease for drags
                        float fricGain = 0.0f;
                        if (v.isDealSwell) {
                            // Authentic accelerating deal swipe modeled from cardsounds/deal-series.wav
                            // Friction swells as card is flicked across baize, peaking at arrival (t ~ durationSec - 10ms)
                            const float swellPeak = std::max(0.020f, v.durationSec - 0.010f);
                            if (v.ageSec < swellPeak) {
                                float progress = v.ageSec / swellPeak;
                                fricGain = 0.16f + 0.84f * std::pow(progress, 1.35f);
                            } else {
                                float decayFraction = (v.ageSec - swellPeak) / 0.010f;
                                fricGain = 1.0f * std::exp(-6.5f * decayFraction);
                            }
                        } else {
                            // Standard ease-in card drag across baize
                            const float attT = 0.014f;
                            if (v.ageSec < attT) {
                                fricGain = 0.95f * (v.ageSec / attT);
                            } else {
                                float decayFraction = (v.ageSec - attT) / std::max(0.010f, v.durationSec - attT);
                                fricGain = 0.95f * std::exp(-5.2f * decayFraction);
                            }
                        }

                        float slideOut = airFiltered + flexFiltered;
                        if (v.isDealSwell) {
                            // Control-rate low-pass filter sweep for subtle high-frequency air variation (every 16 samples)
                            if ((v.subCounter & 15) == 0) {
                                v.slideFreq = std::clamp(v.slideFreq * v.slideFreqStep, 4800.0f, 18000.0f);
                                v.biquad4.c = makeLowpass(v.slideFreq, 0.707f, sr);
                            }
                            slideOut = v.biquad4.process(slideOut);
                        }

                        sample = slideOut * fricGain * v.intensity * 2.2f;

                        // Sweeping flanger comb modulation for futuristic flare on card slides & deals
                        if (pp.flangerDepth > 0.00001f) {
                            v.lfoPhase += pp.flangerRate * kTwoPi * dt;
                            if (v.lfoPhase >= kTwoPi) v.lfoPhase -= kTwoPi;
                            float curDelay = v.combDelaySamples + (pp.flangerDepth * sr) * (0.5f + 0.5f * std::sin(v.lfoPhase));
                            curDelay = std::clamp(curDelay, 1.0f, static_cast<float>(Voice::kCombBufferSize - 2));

                            float readPos = static_cast<float>(v.combWriteIdx) - curDelay;
                            while (readPos < 0.0f) readPos += static_cast<float>(Voice::kCombBufferSize);
                            size_t i0 = static_cast<size_t>(readPos) % Voice::kCombBufferSize;
                            size_t i1 = (i0 + 1) % Voice::kCombBufferSize;
                            float frac = readPos - std::floor(readPos);
                            float delayed = v.combBuffer[i0] * (1.0f - frac) + v.combBuffer[i1] * frac;

                            v.combBuffer[v.combWriteIdx] = sample + pp.flangerFeedback * delayed;
                            sample = sample * 0.65f + delayed * 0.55f;
                            v.combWriteIdx = (v.combWriteIdx + 1) % Voice::kCombBufferSize;
                        }
                        break;
                    }

                    case VoiceType::Drag: {
                        // Dual-band airborne card drag: soft lower air whoosh + delicate high paper-edge whisper
                        float inNoise = nextNoise();
                        if (hasContinuous) {
                            size_t cIdx = static_cast<size_t>(v.continuousIdx) % kNoiseBufferSize;
                            inNoise = continuousNoiseBuffer_[cIdx] * 3.2f;
                            v.continuousIdx += 1.0f;
                        }
                        float hpOut = v.biquad1.process(inNoise);
                        float lp1Out = v.biquad2.process(hpOut);
                        float lowWhoosh = v.biquad3.process(lp1Out);
                        // Parallel airy high-frequency whisper (natural mid-scoop between ~600Hz and ~4.5kHz)
                        float airWhisper = v.biquad4.process(inNoise) * 0.38f;

                        float progress = std::clamp(v.ageSec / std::max(0.001f, v.durationSec), 0.0f, 1.0f);
                        float s = std::sin(kPi * progress);
                        float env = s * s; // Smooth Hann bell for seamless overlap during drag
                        sample = (lowWhoosh + airWhisper) * env * v.intensity * 0.052f;

                        if (pp.flangerDepth > 0.00001f) {
                            v.lfoPhase += pp.flangerRate * kTwoPi * dt;
                            if (v.lfoPhase >= kTwoPi) v.lfoPhase -= kTwoPi;
                            float curDelay = v.combDelaySamples + (pp.flangerDepth * sr) * (0.5f + 0.5f * std::sin(v.lfoPhase));
                            curDelay = std::clamp(curDelay, 1.0f, static_cast<float>(Voice::kCombBufferSize - 2));

                            float readPos = static_cast<float>(v.combWriteIdx) - curDelay;
                            while (readPos < 0.0f) readPos += static_cast<float>(Voice::kCombBufferSize);
                            size_t i0 = static_cast<size_t>(readPos) % Voice::kCombBufferSize;
                            size_t i1 = (i0 + 1) % Voice::kCombBufferSize;
                            float frac = readPos - std::floor(readPos);
                            float delayed = v.combBuffer[i0] * (1.0f - frac) + v.combBuffer[i1] * frac;

                            v.combBuffer[v.combWriteIdx] = sample + pp.flangerFeedback * delayed;
                            sample = sample * 0.65f + delayed * 0.55f;
                            v.combWriteIdx = (v.combWriteIdx + 1) % Voice::kCombBufferSize;
                        }
                        break;
                    }

                    case VoiceType::Drop: {
                        // Two-stage physical touchdown modeled from cardsounds/place.wav:
                        // Stage 1 (t=0 to split): Leading corner/edge touch (crisp 5.8kHz micro-tick)
                        // Stage 2 (t >= split): Card face air slap (3.8kHz) + body knock (920Hz) + table thump (95->48Hz)
                        float edgeOut = 0.0f;
                        float slapOut = 0.0f;
                        float knockOut = 0.0f;
                        float thudOut = 0.0f;

                        float noiseSample = nextNoise();
                        if (hasContinuous) {
                            size_t cIdx = static_cast<size_t>(v.continuousIdx) % kNoiseBufferSize;
                            noiseSample = continuousNoiseBuffer_[cIdx] * 3.5f;
                            v.continuousIdx += 1.0f;
                        }

                        // Stage 1: Leading edge touch tick
                        if (v.ageSec < v.dropSplitSec) {
                            float edgeFilt = v.biquad2.process(noiseSample);
                            float edgeGain = 0.0f;
                            if (v.ageSec < 0.0008f) {
                                edgeGain = v.dropEdgeGain * (v.ageSec / 0.0008f);
                            } else {
                                edgeGain = v.dropEdgeGain * std::exp(-(v.ageSec - 0.0008f) / 0.0022f);
                            }
                            edgeOut = edgeFilt * edgeGain;
                        }

                        // Stage 2: Main touchdown
                        if (v.ageSec >= v.dropSplitSec) {
                            const float bodyAge = v.ageSec - v.dropSplitSec;

                            // 1. Air Slap (3.8kHz)
                            float slapFilt = v.biquad1.process(noiseSample);
                            float slapGain = 0.0f;
                            if (bodyAge < 0.0010f) {
                                slapGain = v.dropSlapGain * (bodyAge / 0.0010f);
                            } else {
                                slapGain = v.dropSlapGain * std::exp(-(bodyAge - 0.0010f) / 0.0050f);
                            }
                            slapOut = slapFilt * slapGain;

                            // 2. Card Body Knock (920Hz)
                            float knockFilt = v.biquad3.process(noiseSample);
                            float knockGain = 0.0f;
                            if (bodyAge < 0.0012f) {
                                knockGain = v.dropKnockGain * (bodyAge / 0.0012f);
                            } else {
                                knockGain = v.dropKnockGain * std::exp(-(bodyAge - 0.0012f) / 0.0065f);
                            }
                            knockOut = knockFilt * knockGain;

                            // 3. Deep Table Thump (95Hz -> 48Hz in 20ms)
                            v.dropFreq = std::max(48.0f, v.dropFreq * v.dropFreqStep);
                            v.phaseSine += v.dropFreq * dt;
                            if (v.phaseSine >= 1.0f) v.phaseSine -= 1.0f;
                            float rawSine = std::sin(v.phaseSine * kTwoPi);
                            float thudGain = v.dropThudGain * std::exp(-bodyAge / 0.014f);
                            thudOut = rawSine * thudGain;
                        }

                        sample = (edgeOut + slapOut + knockOut + thudOut) * v.intensity * 0.95f;
                        break;
                    }

                    case VoiceType::ShuffleRiffle: {
                        // 100% Procedural Single-Voice Discrete Transient Riffle Cascade
                        // Models dynamic PhISEM card corner releases with non-repeating stochastic intervals
                        float inNoise = 0.0f;
                        if (hasVelvet) {
                            size_t vIdx = static_cast<size_t>(v.velvetIdx) % kNoiseBufferSize;
                            inNoise = velvetBuf[vIdx];
                            v.velvetIdx += v.velvetPlaybackRate;
                            if (v.velvetIdx >= static_cast<float>(kNoiseBufferSize)) v.velvetIdx -= static_cast<float>(kNoiseBufferSize);
                        } else {
                            inNoise = nextNoise();
                        }

                        const bool isLoud = (v.shuffleMode == 1);

                        // Check dynamic PhISEM card snap schedule:
                        if (v.snapIdx < v.numRiffleSnaps) {
                            if (v.ageSec >= v.riffleSnaps[v.snapIdx].timeSec) {
                                v.snapEnv = v.riffleSnaps[v.snapIdx].amplitude;
                                v.snapIdx++;
                            }
                        }

                        // Exponential decay of discrete card corner snap (~2.6 ms)
                        v.snapEnv *= 0.9926f;

                        // 1. Discrete card corner snap impulse (formant bandpass + crisp air presence)
                        float snapSignal = inNoise * v.snapEnv;
                        float snapBp = v.biquad1.process(snapSignal);
                        float snapAir = v.biquad2.process(snapSignal) * 0.35f;
                        float snapOut = (snapBp + snapAir) * (isLoud ? 1.45f : 1.10f);

                        // 2. Continuous background card-on-card friction flutter
                        float flutterFilt = v.biquad3.process(inNoise);
                        // Riffle bow envelope: rises smoothly, peaks during main interleave, settles before gather
                        float flutterEnv = std::sin(std::clamp(normAge / 0.85f, 0.0f, 1.0f) * kPi);
                        float flutterOut = flutterFilt * flutterEnv * (isLoud ? 0.32f : 0.25f);

                        // 3. Trailing Baize gather slide as packets square up (after final card drop)
                        float gatherOut = 0.0f;
                        if (normAge > 0.72f) {
                            float normTail = (normAge - 0.72f) / 0.28f;
                            float gatherFilt = v.biquad4.process(inNoise);
                            gatherOut = gatherFilt * std::sin(normTail * kPi) * 0.50f;
                        }

                        sample = (snapOut + flutterOut + gatherOut) * v.intensity * 1.15f;
                        break;
                    }

                    case VoiceType::SpectreWhisper:
                    default: {
                        v.phaseBody += 396.0f * v.pitchMod * dt;
                        if (v.phaseBody >= 1.0f) v.phaseBody -= 1.0f;

                        v.phaseThud += (396.0f * v.pitchMod * 1.503f) * dt;
                        if (v.phaseThud >= 1.0f) v.phaseThud -= 1.0f;

                        float whisper = v.biquad1.process(nextNoise()) * 0.25f;
                        float env = std::sin(normAge * kPi) * std::exp(-2.2f * normAge);
                        float tone = 0.55f * std::sin(v.phaseBody * kTwoPi) + 0.45f * std::sin(v.phaseThud * kTwoPi);
                        sample = (tone * 0.75f + whisper * 0.25f) * env * v.intensity * 0.35f;
                        break;
                    }
                    case VoiceType::MagicTine: {
                        float raw = nextNoise();
                        float body = v.biquad1.process(raw);
                        float edge = v.biquad2.process(raw);
                        float puff1 = std::exp(-((normAge - 0.08f) * (normAge - 0.08f)) / 0.0045f);
                        float puff2 = std::exp(-((normAge - 0.56f) * (normAge - 0.56f)) / 0.0035f);
                        float env = 0.65f * puff1 + 0.90f * puff2;
                        sample = (body * 0.65f + edge * 0.35f) * env * 0.24f * v.intensity;
                        break;
                    }
                    case VoiceType::Streak: {
                        const float freq = v.triFreq;
                        // Subtle upward pitch scoop on the first 8ms for authentic retro powerup snap
                        const float scoop = 1.0f - 0.025f * std::exp(-v.ageSec / 0.006f);
                        const float fEff = freq * scoop;

                        v.phaseBody += fEff * dt;
                        if (v.phaseBody >= 1.0f) v.phaseBody -= 1.0f;

                        // Slight stereo chorus detune oscillator for lush 16-bit SNES warmth
                        v.phaseTri += (fEff * 1.0035f) * dt;
                        if (v.phaseTri >= 1.0f) v.phaseTri -= 1.0f;

                        // Octave bell shimmer
                        v.phaseSine += (fEff * 2.0f) * dt;
                        if (v.phaseSine >= 1.0f) v.phaseSine -= 1.0f;

                        const float sineFund = std::sin(v.phaseBody * kTwoPi);
                        const float triChor = 4.0f * std::abs(v.phaseTri - 0.5f) - 1.0f;
                        const float pulse25 = (v.phaseBody < 0.25f) ? 1.0f : -1.0f;
                        const float octBell = std::sin(v.phaseSine * kTwoPi) * std::exp(-5.5f * normAge);

                        const float rawTone = 0.48f * sineFund + 0.24f * triChor + 0.22f * pulse25 + 0.18f * octBell;
                        const float filtered = v.biquad1.process(rawTone);

                        const float attack = std::min(1.0f, v.ageSec / 0.0035f);
                        const float decay = std::exp(-3.8f * normAge);
                        const float tailFade = (normAge > 0.88f) ? std::max(0.0f, (1.0f - normAge) / 0.12f) : 1.0f;
                        sample = filtered * attack * decay * tailFade * v.intensity * 0.30f;
                        break;
                    }
                    case VoiceType::EatSfxr: {
                        if (v.sfxrSlot < kMaxSfxrVoices && sfxrVoices_[v.sfxrSlot].isActive()) {
                            sample = sfxrVoices_[v.sfxrSlot].nextSample() * 0.65f;
                        } else {
                            v.active = false;
                            sample = 0.0f;
                        }
                        break;
                    }
                }
            }

            // Per-voice 3D distance air absorption + micro-ITD & far-ear head shadow
            if (v.distAirAlpha < 0.995f) {
                v.distAirLp += v.distAirAlpha * (sample - v.distAirLp);
                sample = v.distAirLp;
            }
            if (v.itdDelaySamples > 0) {
                v.itdBuf[v.itdWriteIdx] = sample;
                const uint8_t rIdx = static_cast<uint8_t>((v.itdWriteIdx + Voice::kItdBufferSize - v.itdDelaySamples) & (Voice::kItdBufferSize - 1));
                float farSample = v.itdBuf[rIdx];
                v.itdWriteIdx = static_cast<uint8_t>((v.itdWriteIdx + 1) & (Voice::kItdBufferSize - 1));
                if (v.headShadowAlpha < 0.995f) {
                    v.headShadowLp += v.headShadowAlpha * (farSample - v.headShadowLp);
                    farSample = v.headShadowLp;
                }
                if (v.itdDelayRight) {
                    mixL += sample * v.gainL;
                    mixR += farSample * v.gainR;
                } else {
                    mixL += farSample * v.gainL;
                    mixR += sample * v.gainR;
                }
            } else {
                mixL += sample * v.gainL;
                mixR += sample * v.gainR;
            }
        }

        // Direct-path Space Acoustics EQ for tabletop foley (open-air low-mid cut + air roll-off)
        if (directLowShelfActive_) {
            mixL = directLowShelfL_.process(mixL);
            mixR = directLowShelfR_.process(mixR);
        }
        if (directAirAlpha_ < 0.995f) {
            directAirLpL_ += directAirAlpha_ * (mixL - directAirLpL_);
            directAirLpR_ += directAirAlpha_ * (mixR - directAirLpR_);
            mixL = directAirLpL_;
            mixR = directAirLpR_;
        }

        const float dryL = std::clamp(mixL * foleyVol, -0.92f, 0.92f);
        const float dryR = std::clamp(mixR * foleyVol, -0.92f, 0.92f);
        if (hasSpaceBus) {
            spaceEarlySendL_[f] += dryL;
            spaceEarlySendR_[f] += dryR;
            spaceLateSendL_[f]  += dryL * sharedFdn_.foleyLateSend;
            spaceLateSendR_[f]  += dryR * sharedFdn_.foleyLateSend;
        }
        outInterleavedStereo[f * 2 + 0] = dryL;
        outInterleavedStereo[f * 2 + 1] = dryR;
    }

    mixAmbience(outInterleavedStereo, frameCount, sr, ambVol);
    mixMusic(outInterleavedStereo, frameCount, sr, musicVol);
    if (hasSpaceBus) {
        mixSharedSpace(outInterleavedStereo, frameCount);
    }
    mixVoiceWav(outInterleavedStereo, frameCount);
}

void AudioFoleyEngine::mixSharedSpace(float* outInterleavedStereo, uint32_t frameCount) noexcept {
    const bool hasER = (numEarlyReflTaps_ > 0 && earlyReflWetGain_ > 0.001f);
    const bool hasFdn = sharedFdn_.active;
    if (!hasER && !hasFdn) return;

    auto& fdn = sharedFdn_;
    for (uint32_t f = 0; f < frameCount; ++f) {
        float wetOutL = 0.0f;
        float wetOutR = 0.0f;
        float erToFdnL = 0.0f;
        float erToFdnR = 0.0f;

        // 1. Shared Sparse Velvet-Noise Early-Reflection FIR (0..82ms)
        if (hasER) {
            const size_t wIdx = earlyReflWriteIdx_;
            earlyReflBufL_[wIdx] = spaceEarlySendL_[f];
            earlyReflBufR_[wIdx] = spaceEarlySendR_[f];
            float erL = 0.0f;
            float erR = 0.0f;
            for (uint8_t t = 0; t < numEarlyReflTaps_; ++t) {
                const auto& tap = earlyReflTaps_[t];
                const size_t rIdx = (wIdx + kEarlyReflBufferSize - tap.delaySamples) & (kEarlyReflBufferSize - 1);
                erL += earlyReflBufL_[rIdx] * tap.gainL;
                erR += earlyReflBufR_[rIdx] * tap.gainR;
            }
            earlyReflLpL_ += earlyReflDampAlpha_ * (erL - earlyReflLpL_);
            earlyReflLpR_ += earlyReflDampAlpha_ * (erR - earlyReflLpR_);
            earlyReflWriteIdx_ = (wIdx + 1) & (kEarlyReflBufferSize - 1);

            wetOutL += earlyReflLpL_ * earlyReflWetGain_;
            wetOutR += earlyReflLpR_ * earlyReflWetGain_;
            erToFdnL = earlyReflLpL_ * 0.30f;
            erToFdnR = earlyReflLpR_ * 0.30f;
        }

        // 2. Shared 4-Line Hadamard FDN Late Reverb Tail
        if (hasFdn) {
            const size_t wIdx = fdn.writeIdx;
            float d[4];
            for (int k = 0; k < 4; ++k) {
                const size_t rIdx = (wIdx + kFdnBufferSize - fdn.delays[k]) & (kFdnBufferSize - 1);
                float x = fdn.lines[k][rIdx];
                // 1-pole lowpass damping (air/wall absorption per reflection cycle)
                fdn.dampLp[k] += fdn.dampAlpha * (x - fdn.dampLp[k]);
                // Subtle DC/sub-50Hz highpass in feedback loop prevents low-end mud buildup
                const float lpOut = fdn.dampLp[k];
                const float hpOut = lpOut - fdn.dcHpX[k] + 0.992f * fdn.dcHpY[k];
                fdn.dcHpX[k] = lpOut;
                fdn.dcHpY[k] = hpOut;
                d[k] = hpOut * fdn.fbGains[k];
            }

            // Orthogonal 4x4 Hadamard mixing matrix (lossless, multiplication-free)
            const float a = d[0] + d[1];
            const float b = d[0] - d[1];
            const float c = d[2] + d[3];
            const float e = d[2] - d[3];
            const float m0 = 0.5f * (a + c);
            const float m1 = 0.5f * (b + e);
            const float m2 = 0.5f * (a - c);
            const float m3 = 0.5f * (b - e);

            const float inL = spaceLateSendL_[f] + erToFdnL;
            const float inR = spaceLateSendR_[f] + erToFdnR;
            fdn.lines[0][wIdx] = m0 + inL * 0.55f;
            fdn.lines[1][wIdx] = m1 + inR * 0.55f;
            fdn.lines[2][wIdx] = m2 + inL * 0.45f - inR * 0.18f;
            fdn.lines[3][wIdx] = m3 + inR * 0.45f - inL * 0.18f;
            fdn.writeIdx = (wIdx + 1) & (kFdnBufferSize - 1);

            const float lateL = 0.5f * (d[0] + d[2]);
            const float lateR = 0.5f * (d[1] + d[3]);
            wetOutL += lateL * fdn.wetGain;
            wetOutR += lateR * fdn.wetGain;
        }

        outInterleavedStereo[f * 2 + 0] = std::clamp(outInterleavedStereo[f * 2 + 0] + wetOutL, -0.96f, 0.96f);
        outInterleavedStereo[f * 2 + 1] = std::clamp(outInterleavedStereo[f * 2 + 1] + wetOutR, -0.96f, 0.96f);
    }
}

bool AudioFoleyEngine::playVoiceWav(const std::string& wavPath, float gain) {
    if (wavPath.empty()) return false;
    ma_decoder_config decCfg = ma_decoder_config_init(ma_format_f32, 2, 48000);
    ma_decoder decoder{};
    if (ma_decoder_init_file(wavPath.c_str(), &decCfg, &decoder) != MA_SUCCESS) {
        return false;
    }

    ma_uint64 totalFrames = 0;
    ma_decoder_get_length_in_pcm_frames(&decoder, &totalFrames);
    std::vector<float> decoded;
    if (totalFrames > 0) {
        decoded.resize(static_cast<size_t>(totalFrames) * 2);
        ma_uint64 framesRead = 0;
        ma_decoder_read_pcm_frames(&decoder, decoded.data(), totalFrames, &framesRead);
        decoded.resize(static_cast<size_t>(framesRead) * 2);
    } else {
        std::vector<float> chunk(8192 * 2);
        for (;;) {
            ma_uint64 framesRead = 0;
            ma_result res = ma_decoder_read_pcm_frames(&decoder, chunk.data(), 8192, &framesRead);
            if (framesRead > 0) {
                decoded.insert(decoded.end(), chunk.begin(), chunk.begin() + static_cast<size_t>(framesRead) * 2);
            }
            if (res != MA_SUCCESS || framesRead == 0) break;
        }
    }
    ma_decoder_uninit(&decoder);
    if (decoded.empty()) return false;

    std::lock_guard<std::mutex> lk(voiceWavMutex_);
    voiceWavStereo_ = std::move(decoded);
    voiceWavCursor_ = 0;
    voiceWavGain_ = std::clamp(gain, 0.0f, 2.0f);
    voiceWavPlaying_ = true;
    voiceWavActive_.store(true, std::memory_order_release);
    return true;
}

bool AudioFoleyEngine::playVoicePcm(std::vector<float> stereoInterleaved48k, float gain) {
    if (stereoInterleaved48k.size() < 2) return false;
    if ((stereoInterleaved48k.size() & 1u) != 0u) {
        stereoInterleaved48k.pop_back();
    }
    std::lock_guard<std::mutex> lk(voiceWavMutex_);
    voiceWavStereo_ = std::move(stereoInterleaved48k);
    voiceWavCursor_ = 0;
    voiceWavGain_ = std::clamp(gain, 0.0f, 2.0f);
    voiceWavPlaying_ = true;
    voiceWavActive_.store(true, std::memory_order_release);
    return true;
}

void AudioFoleyEngine::stopVoiceWav() {
    std::lock_guard<std::mutex> lk(voiceWavMutex_);
    voiceWavPlaying_ = false;
    voiceWavActive_.store(false, std::memory_order_release);
    voiceWavCursor_ = 0;
}

void AudioFoleyEngine::mixVoiceWav(float* outInterleavedStereo, uint32_t frameCount) noexcept {
    std::unique_lock<std::mutex> lk(voiceWavMutex_, std::try_to_lock);
    const bool hasVoice = lk.owns_lock() && voiceWavPlaying_ && !voiceWavStereo_.empty();
    if (!hasVoice && voiceDuckEnv_ <= 0.0005f) return;

    const size_t totalFrames = hasVoice ? (voiceWavStereo_.size() / 2) : 0;
    for (uint32_t f = 0; f < frameCount; ++f) {
        float l = 0.0f;
        float r = 0.0f;
        bool activeNow = false;
        if (hasVoice && voiceWavPlaying_) {
            if (voiceWavCursor_ >= totalFrames) {
                voiceWavPlaying_ = false;
                voiceWavActive_.store(false, std::memory_order_release);
            } else {
                l = voiceWavStereo_[voiceWavCursor_ * 2 + 0] * voiceWavGain_;
                r = voiceWavStereo_[voiceWavCursor_ * 2 + 1] * voiceWavGain_;
                ++voiceWavCursor_;
                activeNow = true;
            }
        }
        // Smooth gentle bed ducking (~-2.8 dB) while narration speaks
        const float targetDuck = activeNow ? 1.0f : 0.0f;
        const float coeff = activeNow ? 0.0025f : 0.0006f;
        voiceDuckEnv_ += (targetDuck - voiceDuckEnv_) * coeff;
        const float bedGain = 1.0f - 0.28f * voiceDuckEnv_;
        outInterleavedStereo[f * 2 + 0] = std::clamp(outInterleavedStereo[f * 2 + 0] * bedGain + l, -0.96f, 0.96f);
        outInterleavedStereo[f * 2 + 1] = std::clamp(outInterleavedStereo[f * 2 + 1] * bedGain + r, -0.96f, 0.96f);
    }
}

bool AudioFoleyEngine::loadFromEatsScript(const std::string& script) {
    if (script.empty()) return false;

    std::lock_guard<std::recursive_mutex> lk(bankWriteMutex_);
    waitForAudioEpochSafe(lastBankSwapEpoch_);
    uint32_t inactiveIdx = 1 - activeBankIndex_.load(std::memory_order_relaxed);
    FoleySoundBank& targetBank = soundBanks_[inactiveIdx];
    // Start from a clean default baseline so custom DSP overrides or embedded samples
    // from a previously loaded pack do not leak into the new soundpack.
    populateDefaultBank(targetBank);

    auto parseDev = [](const eatsbits::eatscript::Value& val, float defBase, float defDev) -> std::pair<float, float> {
        if (val.isNumber()) {
            return { val.asFloat(defBase), defDev };
        }
        if (val.isDict()) {
            float b = val.hasKey("base") ? val.get("base").asFloat(defBase) : defBase;
            float d = val.hasKey("dev") ? val.get("dev").asFloat(defDev) : defDev;
            return { b, d };
        }
        return { defBase, defDev };
    };

    auto mapSoundName = [this](const std::string& name) -> uint16_t {
        SoundHandle h = resolveSoundHandle(name);
        return (h != kInvalidSoundHandle) ? h : 0xFFFFu;
    };

    std::vector<std::pair<std::string, SoundSpec>> pendingPackSpecs;

    eatsbits::eatscript::Evaluator evaluator;

    auto defineSoundFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                             const std::map<std::string, eatsbits::eatscript::Value>&) -> eatsbits::eatscript::Value {
        if (args.empty()) return eatsbits::eatscript::Value(false);
        std::string soundName;
        uint16_t sId = 0xFFFF;
        if (args[0].isString()) {
            soundName = args[0].asString();
            sId = mapSoundName(soundName);
        } else if (args[0].isNumber()) {
            sId = static_cast<uint16_t>(args[0].asInt());
            if (auto desc = getSoundDescriptor(std::to_string(sId)); desc) {
                soundName = desc->id;
            }
        }

        const eatsbits::eatscript::Value* opts = nullptr;
        if (args.size() > 1 && args[1].isDict()) {
            opts = &args[1];
        }
        if (!opts) return eatsbits::eatscript::Value(false);

        FoleySoundDef soundDef{};
        soundDef.name = soundName;
        soundDef.soundId = sId;
        soundDef.isCustom = true;

        if (opts->hasKey("duration")) {
            auto [b, d] = parseDev(opts->get("duration"), 0.060f, 0.10f);
            soundDef.durationBase = b;
            soundDef.durationDev = d;
        }
        if (opts->hasKey("gain") || opts->hasKey("volume")) {
            auto [b, d] = parseDev(opts->hasKey("gain") ? opts->get("gain") : opts->get("volume"), 1.0f, 0.05f);
            soundDef.gainBase = b;
            soundDef.gainDev = d;
        }
        if (opts->hasKey("pan")) {
            auto [b, d] = parseDev(opts->get("pan"), 0.0f, 0.05f);
            soundDef.panBase = b;
            soundDef.panDev = d;
        }

        // Parse modal resonators (modes, peel_friction, landing)
        if (opts->hasKey("modes") && opts->get("modes").isList()) {
            const auto modesVal = opts->get("modes");
            const auto& modeList = modesVal.asList();
            soundDef.hasModalResonators = true;
            soundDef.numModes = std::min<size_t>(modeList.size(), 4);
            for (size_t i = 0; i < soundDef.numModes; ++i) {
                const auto& mVal = modeList[i];
                if (!mVal.isDict()) continue;
                auto& mDef = soundDef.modes[i];

                if (mVal.hasKey("freq") || mVal.hasKey("freq_base")) {
                    const auto& fKey = mVal.hasKey("freq") ? mVal.get("freq") : mVal.get("freq_base");
                    auto [b, d] = parseDev(fKey, 2600.0f, 0.05f);
                    mDef.freqBase = b;
                    mDef.freqDev = d;
                }
                if (mVal.hasKey("freq_dev")) {
                    mDef.freqDev = mVal.get("freq_dev").asFloat(0.05f);
                }

                if (mVal.hasKey("decay") || mVal.hasKey("decay_base")) {
                    const auto& dKey = mVal.hasKey("decay") ? mVal.get("decay") : mVal.get("decay_base");
                    auto [b, d] = parseDev(dKey, 0.015f, 0.08f);
                    mDef.decayBase = b;
                    mDef.decayDev = d;
                }
                if (mVal.hasKey("decay_dev")) {
                    mDef.decayDev = mVal.get("decay_dev").asFloat(0.08f);
                }

                if (mVal.hasKey("gain") || mVal.hasKey("weight")) {
                    mDef.gain = mVal.hasKey("gain") ? mVal.get("gain").asFloat(1.0f) : mVal.get("weight").asFloat(1.0f);
                }
                if (mVal.hasKey("q") || mVal.hasKey("resonance")) {
                    mDef.q = mVal.hasKey("q") ? mVal.get("q").asFloat(10.0f) : mVal.get("resonance").asFloat(10.0f);
                }
            }

            if (opts->hasKey("peel_friction") && opts->get("peel_friction").isDict()) {
                const auto& pDict = opts->get("peel_friction");
                if (pDict.hasKey("duration") || pDict.hasKey("duration_base")) {
                    auto [b, d] = parseDev(pDict.hasKey("duration") ? pDict.get("duration") : pDict.get("duration_base"), 0.016f, 0.20f);
                    soundDef.peelFriction.durationBase = b;
                    soundDef.peelFriction.durationDev = d;
                }
                if (pDict.hasKey("duration_dev")) soundDef.peelFriction.durationDev = pDict.get("duration_dev").asFloat(0.20f);
                if (pDict.hasKey("filter_cutoff") || pDict.hasKey("cutoff")) {
                    soundDef.peelFriction.filterCutoff = pDict.hasKey("filter_cutoff") ? pDict.get("filter_cutoff").asFloat(7200.0f)
                                                                                      : pDict.get("cutoff").asFloat(7200.0f);
                }
                if (pDict.hasKey("gain") || pDict.hasKey("gain_base")) {
                    soundDef.peelFriction.gainBase = pDict.hasKey("gain") ? pDict.get("gain").asFloat(0.35f)
                                                                          : pDict.get("gain_base").asFloat(0.35f);
                }
            }

            if (opts->hasKey("landing") && opts->get("landing").isDict()) {
                const auto& lDict = opts->get("landing");
                if (lDict.hasKey("delay") || lDict.hasKey("delay_base")) {
                    auto [b, d] = parseDev(lDict.hasKey("delay") ? lDict.get("delay") : lDict.get("delay_base"), 0.024f, 0.20f);
                    soundDef.landing.delayBase = b;
                    soundDef.landing.delayDev = d;
                }
                if (lDict.hasKey("delay_dev")) soundDef.landing.delayDev = lDict.get("delay_dev").asFloat(0.20f);
                if (lDict.hasKey("thud_frequency") || lDict.hasKey("freq")) {
                    soundDef.landing.thudFreq = lDict.hasKey("thud_frequency") ? lDict.get("thud_frequency").asFloat(320.0f)
                                                                               : lDict.get("freq").asFloat(320.0f);
                }
                if (lDict.hasKey("gain") || lDict.hasKey("gain_base")) {
                    soundDef.landing.gainBase = lDict.hasKey("gain") ? lDict.get("gain").asFloat(0.50f)
                                                                     : lDict.get("gain_base").asFloat(0.50f);
                }
                if (lDict.hasKey("double_tap_chance")) soundDef.landing.doubleTapChance = lDict.get("double_tap_chance").asFloat(0.45f);
                if (lDict.hasKey("double_tap_split")) soundDef.landing.doubleTapSplit = lDict.get("double_tap_split").asFloat(0.011f);
            }
        }

        if (opts->hasKey("layers") && opts->get("layers").isList()) {
            const auto layersVal = opts->get("layers");
            const auto& layerList = layersVal.asList();
            soundDef.numLayers = std::min(layerList.size(), kMaxLayersPerSound);
            for (size_t i = 0; i < soundDef.numLayers; ++i) {
                const auto& lVal = layerList[i];
                if (!lVal.isDict()) continue;
                auto& layer = soundDef.layers[i];

                // Generator
                std::string genStr = lVal.hasKey("generator") ? lVal.get("generator").asString()
                                                              : (lVal.hasKey("type") ? lVal.get("type").asString() : "noise");
                for (char& c : genStr) c = static_cast<char>(std::tolower(c));
                if (genStr == "sine") layer.generator = FoleyGenerator::Sine;
                else if (genStr == "triangle" || genStr == "tri") layer.generator = FoleyGenerator::Triangle;
                else if (genStr == "square" || genStr == "pulse") layer.generator = FoleyGenerator::Square;
                else if (genStr == "saw" || genStr == "sawtooth") layer.generator = FoleyGenerator::Saw;
                else layer.generator = FoleyGenerator::Noise;

                if (lVal.hasKey("duty")) layer.dutyCycle = std::clamp(lVal.get("duty").asFloat(0.5f), 0.05f, 0.95f);

                // Pitch / Frequency
                if (lVal.hasKey("freq")) {
                    auto [b, d] = parseDev(lVal.get("freq"), 440.0f, 0.05f);
                    layer.freqStartBase = layer.freqEndBase = b;
                    layer.freqStartDev = layer.freqEndDev = d;
                }
                if (lVal.hasKey("freq_start")) {
                    auto [b, d] = parseDev(lVal.get("freq_start"), 440.0f, 0.05f);
                    layer.freqStartBase = b;
                    layer.freqStartDev = d;
                }
                if (lVal.hasKey("freq_end")) {
                    auto [b, d] = parseDev(lVal.get("freq_end"), layer.freqStartBase, 0.05f);
                    layer.freqEndBase = b;
                    layer.freqEndDev = d;
                }

                // Filter
                if (lVal.hasKey("filter") && lVal.get("filter").isDict()) {
                    const auto& fDict = lVal.get("filter");
                    std::string fType = fDict.hasKey("type") ? fDict.get("type").asString() : "lowpass";
                    for (char& c : fType) c = static_cast<char>(std::tolower(c));
                    if (fType == "lowpass" || fType == "lp") layer.filter = FoleyFilter::Lowpass;
                    else if (fType == "highpass" || fType == "hp") layer.filter = FoleyFilter::Highpass;
                    else if (fType == "bandpass" || fType == "bp") layer.filter = FoleyFilter::Bandpass;
                    else layer.filter = FoleyFilter::None;

                    if (fDict.hasKey("cutoff") || fDict.hasKey("freq")) {
                        auto [b, d] = parseDev(fDict.hasKey("cutoff") ? fDict.get("cutoff") : fDict.get("freq"), 1000.0f, 0.06f);
                        layer.filterCutoffBase = b;
                        layer.filterCutoffDev = d;
                    }
                    if (fDict.hasKey("q") || fDict.hasKey("resonance")) {
                        auto [b, d] = parseDev(fDict.hasKey("q") ? fDict.get("q") : fDict.get("resonance"), 1.0f, 0.05f);
                        layer.filterQBase = b;
                        layer.filterQDev = d;
                    }
                }

                // Envelope
                if (lVal.hasKey("env")) {
                    if (lVal.get("env").isString()) {
                        std::string eStr = lVal.get("env").asString();
                        for (char& c : eStr) c = static_cast<char>(std::tolower(c));
                        if (eStr == "sine" || eStr == "halfsine") layer.envelope = FoleyEnvelope::HalfSine;
                        else if (eStr == "punch" || eStr == "sub") layer.envelope = FoleyEnvelope::PunchSub;
                        else if (eStr == "linear") layer.envelope = FoleyEnvelope::LinearDecay;
                        else if (eStr == "attack_release" || eStr == "ar") layer.envelope = FoleyEnvelope::AttackRelease;
                        else layer.envelope = FoleyEnvelope::Exponential;
                    } else if (lVal.get("env").isDict()) {
                        const auto& eDict = lVal.get("env");
                        if (eDict.hasKey("attack")) layer.attackSec = eDict.get("attack").asFloat(0.005f);
                        if (eDict.hasKey("decay")) layer.decayRate = eDict.get("decay").asFloat(2.0f);
                        if (eDict.hasKey("curve")) {
                            std::string cStr = eDict.get("curve").asString();
                            for (char& c : cStr) c = static_cast<char>(std::tolower(c));
                            if (cStr == "sine") layer.envelope = FoleyEnvelope::HalfSine;
                            else if (cStr == "punch") layer.envelope = FoleyEnvelope::PunchSub;
                            else if (cStr == "linear") layer.envelope = FoleyEnvelope::LinearDecay;
                            else layer.envelope = FoleyEnvelope::AttackRelease;
                        }
                    }
                }
                if (lVal.hasKey("decay")) {
                    layer.decayRate = lVal.get("decay").asFloat(2.0f);
                }
                if (lVal.hasKey("attack")) {
                    layer.attackSec = lVal.get("attack").asFloat(0.005f);
                    layer.envelope = FoleyEnvelope::AttackRelease;
                }

                // Weight / Gain
                if (lVal.hasKey("gain") || lVal.hasKey("weight") || lVal.hasKey("layer_weight")) {
                    const auto& wVal = lVal.hasKey("gain") ? lVal.get("gain")
                                                           : (lVal.hasKey("weight") ? lVal.get("weight") : lVal.get("layer_weight"));
                    auto [b, d] = parseDev(wVal, 1.0f, 0.08f);
                    layer.weightBase = b;
                    layer.weightDev = d;
                }
            }
        }

        // Build unified SoundSpec for SoundRegistry
        SoundSpec packSpec{};
        if (opts->hasKey("remap") && opts->get("remap").isString()) {
            packSpec.backend = SoundBackendType::Alias;
            packSpec.aliasTargetId = opts->get("remap").asString();
            packSpec.defaultGain = soundDef.gainBase;
        } else if (opts->hasKey("sfxr")) {
            packSpec.backend = SoundBackendType::EatSfxr;
            if (opts->get("sfxr").isString()) {
                packSpec.sfxrParams = eatsfxr::fromKeyValueString(opts->get("sfxr").asString());
            } else if (opts->get("sfxr").isDict()) {
                std::string kv;
                for (const auto& [k, v] : opts->get("sfxr").asDict()) {
                    if (!kv.empty()) kv.push_back(';');
                    kv += k;
                    kv.push_back('=');
                    kv += v.isString() ? v.asString() : std::to_string(v.asNumber(0.0));
                }
                packSpec.sfxrParams = eatsfxr::fromKeyValueString(kv);
            }
            packSpec.defaultGain = soundDef.gainBase;
        } else if (soundDef.hasModalResonators) {
            packSpec.backend = SoundBackendType::Modal;
            packSpec.foleyDef = soundDef;
        } else if (soundDef.numLayers > 0) {
            packSpec.backend = SoundBackendType::CustomDSP;
            packSpec.foleyDef = soundDef;
        } else {
            // Parameter-only override preserving built-in physical routine
            packSpec.backend = SoundBackendType::BuiltinPhysical;
            packSpec.builtinRoutineId = (sId < FoleySound::MaxCoreSounds) ? sId : FoleySound::Snap;
            if (auto existing = getSoundDescriptor(soundName); existing) {
                packSpec = existing->defaultSpec;
            }
            if (opts->hasKey("gain") || opts->hasKey("volume")) {
                packSpec.foleyDef.gainBase = soundDef.gainBase;
                packSpec.foleyDef.gainDev = soundDef.gainDev;
            }
            if (opts->hasKey("pan")) {
                packSpec.foleyDef.panBase = soundDef.panBase;
                packSpec.foleyDef.panDev = soundDef.panDev;
            }
            if (opts->hasKey("duration")) {
                packSpec.foleyDef.durationBase = soundDef.durationBase;
                packSpec.foleyDef.durationDev = soundDef.durationDev;
            }
        }
        if (!soundName.empty()) {
            pendingPackSpecs.emplace_back(soundName, std::move(packSpec));
        }

        if (sId < FoleySound::MaxCoreSounds) {
            if (soundDef.numLayers == 0 && !soundDef.hasModalResonators) {
                // Parameter-only override: preserve built-in physical routine while applying gain/pan/duration
                auto& dst = targetBank.coreSounds[sId];
                if (opts->hasKey("duration")) { dst.durationBase = soundDef.durationBase; dst.durationDev = soundDef.durationDev; }
                if (opts->hasKey("gain") || opts->hasKey("volume")) { dst.gainBase = soundDef.gainBase; dst.gainDev = soundDef.gainDev; }
                if (opts->hasKey("pan")) { dst.panBase = soundDef.panBase; dst.panDev = soundDef.panDev; }
            } else {
                targetBank.coreSounds[sId] = soundDef;
            }
        } else {
            bool found = false;
            for (auto& cs : targetBank.customSounds) {
                if (cs.name == soundName) {
                    cs = soundDef;
                    found = true;
                    break;
                }
            }
            if (!found) targetBank.customSounds.push_back(soundDef);
        }
        return eatsbits::eatscript::Value(true);
    };

    auto mapSoundFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                          const std::map<std::string, eatsbits::eatscript::Value>&) -> eatsbits::eatscript::Value {
        if (args.size() < 2 || !args[0].isString() || !args[1].isString()) {
            return eatsbits::eatscript::Value(false);
        }
        SoundSpec spec{};
        spec.backend = SoundBackendType::Alias;
        spec.aliasTargetId = args[1].asString();
        if (args.size() >= 3 && args[2].isNumber()) {
            spec.defaultGain = std::clamp(args[2].asFloat(1.0f), 0.0f, 2.0f);
        }
        pendingPackSpecs.emplace_back(args[0].asString(), std::move(spec));
        return eatsbits::eatscript::Value(true);
    };

    auto defineSeqFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                           const std::map<std::string, eatsbits::eatscript::Value>&) -> eatsbits::eatscript::Value {
        if (args.empty()) return eatsbits::eatscript::Value(false);
        std::string seqName = args[0].asString();
        uint16_t seqId = mapSoundName(seqName);

        const eatsbits::eatscript::Value* opts = nullptr;
        if (args.size() > 1 && args[1].isDict()) {
            opts = &args[1];
        }
        if (!opts) return eatsbits::eatscript::Value(false);

        FoleySequenceDef seq{};
        seq.name = seqName;
        seq.sequenceId = seqId;
        seq.isCustom = true;

        if (opts->hasKey("flips") && opts->get("flips").isDict()) {
            const auto& fDict = opts->get("flips");
            if (fDict.hasKey("count")) {
                if (fDict.get("count").isNumber()) {
                    seq.minFlips = seq.maxFlips = fDict.get("count").asInt();
                } else if (fDict.get("count").isDict()) {
                    seq.minFlips = fDict.get("count").get("min").asInt(6);
                    seq.maxFlips = fDict.get("count").get("max").asInt(8);
                }
            }
            if (fDict.hasKey("min_count")) seq.minFlips = fDict.get("min_count").asInt(6);
            if (fDict.hasKey("max_count")) seq.maxFlips = fDict.get("max_count").asInt(8);

            if (fDict.hasKey("base_gap")) seq.baseGapSec = fDict.get("base_gap").asFloat(0.056f);
            if (fDict.hasKey("gap_jitter")) seq.gapDev = fDict.get("gap_jitter").asFloat(0.15f);

            if (fDict.hasKey("deal_to_place_delay")) {
                auto [b, d] = parseDev(fDict.get("deal_to_place_delay"), 0.036f, 0.10f);
                seq.dealToPlaceDelaySec = b;
                seq.dealToPlaceDelayDev = d;
            }

            if (fDict.hasKey("double_drop_chance")) seq.doubleDropChance = fDict.get("double_drop_chance").asFloat(0.25f);
            if (fDict.hasKey("double_drop_delay") && fDict.get("double_drop_delay").isDict()) {
                seq.doubleDropMinSec = fDict.get("double_drop_delay").get("min").asFloat(0.008f);
                seq.doubleDropMaxSec = fDict.get("double_drop_delay").get("max").asFloat(0.014f);
            }

            if (fDict.hasKey("stereo_alternation")) seq.stereoAlternation = fDict.get("stereo_alternation").asFloat(0.12f);
        }

        if (opts->hasKey("intro_sound")) {
            seq.introSoundId = mapSoundName(opts->get("intro_sound").asString());
        }
        if (opts->hasKey("intro_gain")) seq.introGain = opts->get("intro_gain").asFloat(0.90f);

        if (opts->hasKey("interspersed_sweeps") && opts->get("interspersed_sweeps").isDict()) {
            const auto& swDict = opts->get("interspersed_sweeps");
            if (swDict.hasKey("chance")) seq.interspersedChance = swDict.get("chance").asFloat(0.40f);
            if (swDict.hasKey("max_sweeps")) seq.interspersedMaxCount = swDict.get("max_sweeps").asInt(3);
        }

        if (seqId < FoleySound::MaxCoreSounds) {
            targetBank.coreSequences[seqId] = seq;
        } else {
            targetBank.customSequences.push_back(seq);
        }
        return eatsbits::eatscript::Value(true);
    };

    auto setVarianceFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                             const std::map<std::string, eatsbits::eatscript::Value>&) -> eatsbits::eatscript::Value {
        if (!args.empty() && args[0].isNumber()) {
            targetBank.masterVariance = std::clamp(args[0].asFloat(1.0f), 0.0f, 3.0f);
            return eatsbits::eatscript::Value(true);
        }
        return eatsbits::eatscript::Value(false);
    };

    auto setVolumeFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                           const std::map<std::string, eatsbits::eatscript::Value>&) -> eatsbits::eatscript::Value {
        if (!args.empty() && args[0].isNumber()) {
            setMasterVolume(args[0].asFloat(0.85f));
            return eatsbits::eatscript::Value(true);
        }
        return eatsbits::eatscript::Value(false);
    };

    auto setPhysicalParamsFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                                   const std::map<std::string, eatsbits::eatscript::Value>&) -> eatsbits::eatscript::Value {
        if (!args.empty() && args[0].isDict()) {
            const auto& d = args[0];
            auto& p = targetBank.physicalParams;
            if (d.hasKey("velvet_density")) p.velvetDensity = d.get("velvet_density").asFloat(p.velvetDensity);
            if (d.hasKey("edge_snap")) p.edgeSnapCrispness = d.get("edge_snap").asFloat(p.edgeSnapCrispness);
            if (d.hasKey("air_boost")) p.airBoostDb = d.get("air_boost").asFloat(p.airBoostDb);
            if (d.hasKey("comb_delay")) p.combDelayTime = d.get("comb_delay").asFloat(p.combDelayTime);
            if (d.hasKey("felt_damping")) p.feltDampingCutoff = d.get("felt_damping").asFloat(p.feltDampingCutoff);
            if (d.hasKey("card_rigidity")) p.cardRigidityFreq = d.get("card_rigidity").asFloat(p.cardRigidityFreq);
            if (d.hasKey("flanger_depth")) p.flangerDepth = d.get("flanger_depth").asFloat(p.flangerDepth);
            if (d.hasKey("flanger_rate")) p.flangerRate = d.get("flanger_rate").asFloat(p.flangerRate);
            if (d.hasKey("flanger_feedback")) p.flangerFeedback = d.get("flanger_feedback").asFloat(p.flangerFeedback);
            regenerateVelvetBuffer(p.velvetDensity);
            return eatsbits::eatscript::Value(true);
        }
        return eatsbits::eatscript::Value(false);
    };

    auto applyPresetFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                             const std::map<std::string, eatsbits::eatscript::Value>&) -> eatsbits::eatscript::Value {
        if (!args.empty() && args[0].isString()) {
            std::string name = args[0].asString();
            std::string lower;
            for (char c : name) lower += static_cast<char>(std::tolower(c));
            auto& p = targetBank.physicalParams;
            if (lower == "casino" || lower == "casino_baize" || lower == "default") {
                p = {4200.0f, 0.85f, 5.0f, 0.00018f, 7500.0f, 3200.0f, 0.0f, 1.5f, 0.30f};
            } else if (lower == "glass" || lower == "crystal") {
                loadFromEatsFile("sounds/glass_crystal.eats");
                return eatsbits::eatscript::Value(true);
            } else if (lower == "plastic" || lower == "copag" || lower == "copag_plastic") {
                p = {6000.0f, 1.40f, 9.0f, 0.00009f, 13500.0f, 4800.0f, 0.0f, 1.5f, 0.30f};
            } else if (lower == "bicycle" || lower == "vintage_bicycle" || lower == "paper") {
                p = {2200.0f, 0.70f, -1.5f, 0.00026f, 4800.0f, 2350.0f, 0.0f, 1.5f, 0.30f};
            } else if (lower == "futuristic" || lower == "cyberdeck" || lower == "scifi") {
                p = {4800.0f, 1.15f, 8.5f, 0.00035f, 12500.0f, 4200.0f, 0.00055f, 1.8f, 0.38f};
            }
            regenerateVelvetBuffer(p.velvetDensity);
            return eatsbits::eatscript::Value(true);
        }
        return eatsbits::eatscript::Value(false);
    };

    auto embedNoop = [](const std::vector<eatsbits::eatscript::Value>&,
                        const std::map<std::string, eatsbits::eatscript::Value>&) -> eatsbits::eatscript::Value {
        return eatsbits::eatscript::Value(true);
    };

    evaluator.setVariable("sol", eatsbits::eatscript::Value(std::map<std::string, eatsbits::eatscript::Value>{}));
    evaluator.registerMemberFunction("sol", "define_sound_pack",
        [&](const std::vector<eatsbits::eatscript::Value>& args,
            const std::map<std::string, eatsbits::eatscript::Value>& kw) -> eatsbits::eatscript::Value {
            if (args.empty() || !args[0].isDict()) return eatsbits::eatscript::Value(false);
            const auto& d = args[0];
            if (d.hasKey("master_volume")) setVolumeFn({d.get("master_volume")}, kw);
            if (d.hasKey("master_variance")) setVarianceFn({d.get("master_variance")}, kw);
            if (d.hasKey("physical_params")) setPhysicalParamsFn({d.get("physical_params")}, kw);
            if (d.hasKey("configure") && d.get("configure").isFunction()) {
                evaluator.invokeCallable(d.get("configure"));
            }
            return eatsbits::eatscript::Value(true);
        });

    evaluator.setVariable("audio", eatsbits::eatscript::Value(std::map<std::string, eatsbits::eatscript::Value>{}));
    evaluator.registerMemberFunction("audio", "embed_sound", embedNoop);
    evaluator.registerMemberFunction("audio", "embed_sample", embedNoop);
    evaluator.registerMemberFunction("audio", "clear_embedded_sounds", embedNoop);
    evaluator.registerMemberFunction("audio", "clear_embeds", embedNoop);
    auto listSoundsFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                            const std::map<std::string, eatsbits::eatscript::Value>&) -> eatsbits::eatscript::Value {
        std::optional<SoundCategory> filter;
        if (!args.empty() && args[0].isString()) {
            std::string c = args[0].asString();
            for (char& ch : c) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            if (c == "ui") filter = SoundCategory::UI;
            else if (c == "cards" || c == "card" || c == "foley") filter = SoundCategory::CardFoley;
            else if (c == "gameplay" || c == "game" || c == "events") filter = SoundCategory::GameEvent;
            else if (c == "game_sfx" || c == "sfx" || c == "custom") filter = SoundCategory::GameCustom;
        }
        std::vector<eatsbits::eatscript::Value> list;
        for (const auto& d : listRegisteredSounds(filter)) {
            std::map<std::string, eatsbits::eatscript::Value> entry;
            entry["id"] = eatsbits::eatscript::Value(d.id);
            entry["name"] = eatsbits::eatscript::Value(d.displayName);
            entry["category"] = eatsbits::eatscript::Value(std::string(soundCategoryId(d.category)));
            entry["description"] = eatsbits::eatscript::Value(d.description);
            entry["muted"] = eatsbits::eatscript::Value(d.userOverride.muted);
            entry["gain"] = eatsbits::eatscript::Value(static_cast<double>(d.userOverride.gain));
            entry["remap"] = eatsbits::eatscript::Value(d.userOverride.remapTo);
            list.emplace_back(std::move(entry));
        }
        return eatsbits::eatscript::Value(std::move(list));
    };

    evaluator.registerMemberFunction("audio", "define_sound", defineSoundFn);
    evaluator.registerMemberFunction("audio", "map_sound", mapSoundFn);
    evaluator.registerMemberFunction("audio", "list_sounds", listSoundsFn);
    evaluator.registerMemberFunction("audio", "define_sequence", defineSeqFn);
    evaluator.registerMemberFunction("audio", "set_master_variance", setVarianceFn);
    evaluator.registerMemberFunction("audio", "set_master_volume", setVolumeFn);
    evaluator.registerMemberFunction("audio", "set_physical_params", setPhysicalParamsFn);
    evaluator.registerMemberFunction("audio", "apply_preset", applyPresetFn);

    evaluator.registerFunction("embed_sound", embedNoop);
    evaluator.registerFunction("embed_sample", embedNoop);
    evaluator.registerFunction("clear_embedded_sounds", embedNoop);
    evaluator.registerFunction("clear_embeds", embedNoop);
    evaluator.registerFunction("define_sound", defineSoundFn);
    evaluator.registerFunction("map_sound", mapSoundFn);
    evaluator.registerFunction("define_sequence", defineSeqFn);
    evaluator.registerFunction("set_master_variance", setVarianceFn);
    evaluator.registerFunction("set_master_volume", setVolumeFn);
    evaluator.registerFunction("set_physical_params", setPhysicalParamsFn);
    evaluator.registerFunction("apply_preset", applyPresetFn);

    try {
        evaluator.evaluateSource(script);
        if (!evaluator.getLastError().empty()) {
            std::cerr << "[SolEngine Audio] Eatscript error: " << evaluator.getLastError() << std::endl;
            return false;
        }
    } catch (const std::exception& e) {
        std::cerr << "[SolEngine Audio] Exception parsing audio script: " << e.what() << std::endl;
        return false;
    }

    std::cout << "[SolEngine Audio] Successfully loaded custom audio soundpack. Master variance: "
              << targetBank.masterVariance << std::endl;

    // Atomically flip active bank and commit pack overrides to SoundRegistry
    masterVariance_.store(targetBank.masterVariance, std::memory_order_relaxed);
    activeBankIndex_.store(inactiveIdx, std::memory_order_release);
    lastBankSwapEpoch_ = audioCallbackEpoch_.load(std::memory_order_acquire);

    clearPackSoundSpecs();
    for (const auto& [name, spec] : pendingPackSpecs) {
        setPackSoundSpec(name, spec);
    }
    return true;
}

bool AudioFoleyEngine::loadFromEatsFile(const std::string& filePath) {
    const std::vector<std::string> searchPaths = {
        filePath,
        "sounds/" + filePath,
        "web/sounds/" + filePath,
        "web/" + filePath,
        "../" + filePath,
        "../../" + filePath,
        "../../sounds/" + filePath,
        "../../web/sounds/" + filePath
    };

    for (const auto& candidate : searchPaths) {
        std::ifstream file(candidate);
        if (file.is_open()) {
            std::string script((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
            return loadFromEatsScript(script);
        }
    }
    return false;
}

void AudioFoleyEngine::setSoundPackId(const std::string& packId) {
    std::string target = packId.empty() ? "default" : packId;
    if (target == activeSoundPackId_) {
        return;
    }
    for (const auto& sp : availableSoundPacks()) {
        if (sp.id == target) {
            if (!sp.scriptSource.empty() && loadFromEatsScript(sp.scriptSource)) {
                activeSoundPackId_ = target;
                return;
            }
            if (!sp.filePath.empty() && loadFromEatsFile(sp.filePath)) {
                activeSoundPackId_ = target;
                return;
            }
        }
    }
    if (target == "default") {
        if (!loadFromEatsFile("sounds/default.eats")) {
            resetToDefaults();
        }
        activeSoundPackId_ = "default";
        return;
    }
    std::string filename = target;
    if (filename.size() < 5 || filename.substr(filename.size() - 5) != ".eats") {
        filename += ".eats";
    }
    if (loadFromEatsFile(filename)) {
        activeSoundPackId_ = target;
    } else {
        resetToDefaults();
        activeSoundPackId_ = "default";
    }
}

void AudioFoleyEngine::clearAmbience() {
    activeAmbienceId_ = "off";
    ambienceEnabled_.store(false, std::memory_order_release);
}

bool AudioFoleyEngine::setAmbience(const std::string& envId) {
    std::string lower;
    for (char c : envId) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (lower.empty() || lower == "off" || lower == "none") {
        if (activeAmbienceId_ == "off" && !ambienceEnabled_.load(std::memory_order_acquire)) {
            return true;
        }
        clearAmbience();
        return true;
    }
    if ((lower == activeAmbienceId_ || envId == activeAmbienceId_) &&
        ambienceEnabled_.load(std::memory_order_acquire)) {
        return true;
    }

    for (const auto& amb : availableAmbiences()) {
        if (amb.id == lower || amb.id == envId) {
            if (!amb.layers.empty()) {
                std::lock_guard<std::recursive_mutex> lk(bankWriteMutex_);
                waitForAudioEpochSafe(lastAmbienceSwapEpoch_);
                uint32_t inactiveIdx = 1 - activeAmbienceBankIdx_.load(std::memory_order_relaxed);
                ambienceBanks_[inactiveIdx] = amb;
                activeAmbienceBankIdx_.store(inactiveIdx, std::memory_order_release);
                lastAmbienceSwapEpoch_ = audioCallbackEpoch_.load(std::memory_order_acquire);
                ambienceGeneration_.fetch_add(1, std::memory_order_release);
                ambienceEnabled_.store(true, std::memory_order_release);
                activeAmbienceId_ = amb.id;
                resetAmbienceLayerGains();
                return true;
            }
            if (!amb.filePath.empty() && loadAmbienceFromEatsFile(amb.filePath)) {
                activeAmbienceId_ = amb.id;
                resetAmbienceLayerGains();
                return true;
            }
        }
    }

    std::string filename = lower;
    if (filename.size() < 5 || filename.substr(filename.size() - 5) != ".eats") {
        filename += ".eats";
    }
    if (loadAmbienceFromEatsFile(filename)) {
        activeAmbienceId_ = lower;
        resetAmbienceLayerGains();
        return true;
    }

    // Fallback to built-in procedural definition if .eats file wasn't found
    AmbienceEnvDef def{};
    if (populateBuiltinAmbience(lower, def)) {
        std::lock_guard<std::recursive_mutex> lk(bankWriteMutex_);
        waitForAudioEpochSafe(lastAmbienceSwapEpoch_);
        uint32_t inactiveIdx = 1 - activeAmbienceBankIdx_.load(std::memory_order_relaxed);
        ambienceBanks_[inactiveIdx] = std::move(def);
        activeAmbienceBankIdx_.store(inactiveIdx, std::memory_order_release);
        lastAmbienceSwapEpoch_ = audioCallbackEpoch_.load(std::memory_order_acquire);
        ambienceGeneration_.fetch_add(1, std::memory_order_release);
        ambienceEnabled_.store(true, std::memory_order_release);
        activeAmbienceId_ = lower;
        resetAmbienceLayerGains();
        return true;
    }
    return false;
}

bool AudioFoleyEngine::loadAmbienceFromEatsFile(const std::string& filePath) {
    const std::vector<std::string> searchPaths = {
        filePath,
        "ambience/" + filePath,
        "web/ambience/" + filePath,
        "../ambience/" + filePath,
        "../../ambience/" + filePath,
        "../" + filePath,
        "../../" + filePath
    };

    for (const auto& candidate : searchPaths) {
        std::ifstream file(candidate);
        if (file.is_open()) {
            std::string script((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
            return loadAmbienceFromEatsScript(script);
        }
    }
    return false;
}

bool AudioFoleyEngine::parseAmbienceDict(const eatsbits::eatscript::Value& d, AmbienceEnvDef& parsedEnv) {
    if (!d.isDict()) return false;
    if (d.hasKey("id") && d.get("id").isString()) parsedEnv.id = d.get("id").asString();
    if (d.hasKey("name") && d.get("name").isString()) parsedEnv.name = d.get("name").asString();
    if (d.hasKey("master_gain")) parsedEnv.masterGain = std::clamp(d.get("master_gain").asFloat(1.0f), 0.0f, 2.0f);

    parsedEnv.layers.clear();
    if (d.hasKey("layers") && d.get("layers").isList()) {
        const auto layersVal = d.get("layers");
        const auto& list = layersVal.asList();
        size_t noiseCount = 0;
        size_t grainCount = 0;
        size_t chirpCount = 0;
        size_t waveCount = 0;
        auto slugifyLayerId = [](const std::string& raw) -> std::string {
            std::string slug;
            slug.reserve(raw.size());
            bool prevUnderscore = false;
            for (char c : raw) {
                unsigned char uc = static_cast<unsigned char>(c);
                if (std::isalnum(uc)) {
                    slug.push_back(static_cast<char>(std::tolower(uc)));
                    prevUnderscore = false;
                } else if (!prevUnderscore && !slug.empty()) {
                    slug.push_back('_');
                    prevUnderscore = true;
                }
            }
            while (!slug.empty() && slug.back() == '_') slug.pop_back();
            return slug;
        };

        for (const auto& item : list) {
            if (!item.isDict() || parsedEnv.layers.size() >= kMaxAmbienceLayers) continue;
            AmbienceLayerDef layer{};

            std::string typeStr = (item.hasKey("type") && item.get("type").isString()) ? item.get("type").asString() : "noise_bed";
            for (char& c : typeStr) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (typeStr == "stochastic_grains" || typeStr == "grains") {
                layer.type = AmbienceLayerType::StochasticGrains;
                ++grainCount;
            } else if (typeStr == "chirp_spawner" || typeStr == "chirps") {
                layer.type = AmbienceLayerType::ChirpSpawner;
                ++chirpCount;
            } else if (typeStr == "ocean_wave" || typeStr == "ocean_waves" || typeStr == "wave" || typeStr == "waves") {
                layer.type = AmbienceLayerType::OceanWave;
                ++waveCount;
            } else if (typeStr == "clock_tick" || typeStr == "clock" || typeStr == "escapement") {
                layer.type = AmbienceLayerType::ClockTick;
                ++grainCount;
            } else if (typeStr == "music_box" || typeStr == "tines" || typeStr == "celesta") {
                layer.type = AmbienceLayerType::MusicBox;
                ++grainCount;
            } else if (typeStr == "gear_train" || typeStr == "train_chug" || typeStr == "running_gear") {
                layer.type = AmbienceLayerType::GearTrain;
                ++noiseCount;
            } else if (typeStr == "gear_mesh" || typeStr == "gear_grit" || typeStr == "ratchet") {
                layer.type = AmbienceLayerType::GearMesh;
                ++grainCount;
            } else if (typeStr == "transit_pass" || typeStr == "monorail_pass" || typeStr == "transit" || typeStr == "air_tram") {
                layer.type = AmbienceLayerType::TransitPass;
                layer.syncToTransitGobo = true;
                layer.spatialEnabled = true;
                ++noiseCount;
            } else if (typeStr == "clockwork_bird" || typeStr == "automaton_bird" || typeStr == "tech_bird") {
                layer.type = AmbienceLayerType::ClockworkBird;
                layer.tonal = true;
                layer.rate = 0.17f;
                layer.freqMin = 2093.0f;
                layer.decaySec = 0.085f;
                ++chirpCount;
            } else {
                layer.type = AmbienceLayerType::NoiseBed;
                ++noiseCount;
            }

            if (item.hasKey("name") && item.get("name").isString()) {
                layer.name = item.get("name").asString();
            }
            if (layer.name.empty()) {
                if (layer.type == AmbienceLayerType::StochasticGrains) {
                    layer.name = "Grains " + std::to_string(grainCount);
                } else if (layer.type == AmbienceLayerType::ChirpSpawner) {
                    layer.name = "Chirps " + std::to_string(chirpCount);
                } else if (layer.type == AmbienceLayerType::OceanWave) {
                    layer.name = "Ocean Waves " + std::to_string(waveCount);
                } else if (layer.type == AmbienceLayerType::ClockTick) {
                    layer.name = "Clock Escapement";
                } else if (layer.type == AmbienceLayerType::MusicBox) {
                    layer.name = "Music Box";
                } else if (layer.type == AmbienceLayerType::GearTrain) {
                    layer.name = "Brass Gear Train";
                } else if (layer.type == AmbienceLayerType::GearMesh) {
                    layer.name = "Gear Mesh Grit";
                } else if (layer.type == AmbienceLayerType::TransitPass) {
                    layer.name = "Elevated Transit Pass";
                } else if (layer.type == AmbienceLayerType::ClockworkBird) {
                    layer.name = "Clockwork Songbirds";
                } else {
                    layer.name = "Noise Bed " + std::to_string(noiseCount);
                }
            }

            if (item.hasKey("id") && item.get("id").isString()) {
                layer.id = slugifyLayerId(item.get("id").asString());
            }
            if (layer.id.empty()) {
                layer.id = slugifyLayerId(layer.name);
            }
            if (layer.id.empty()) {
                layer.id = "layer_" + std::to_string(parsedEnv.layers.size() + 1);
            }
            // Ensure unique layer id within this ambience
            std::string baseId = layer.id;
            int suffix = 2;
            while (std::any_of(parsedEnv.layers.begin(), parsedEnv.layers.end(),
                               [&](const AmbienceLayerDef& existing) { return existing.id == layer.id; })) {
                layer.id = baseId + "_" + std::to_string(suffix++);
            }

            std::string colorStr = (item.hasKey("color") && item.get("color").isString()) ? item.get("color").asString() : "pink";
            for (char& c : colorStr) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (colorStr == "white") layer.noiseColor = AmbienceNoiseColor::White;
            else if (colorStr == "brown" || colorStr == "red") layer.noiseColor = AmbienceNoiseColor::Brown;
            else layer.noiseColor = AmbienceNoiseColor::Pink;

            std::string filtStr = (item.hasKey("filter") && item.get("filter").isString()) ? item.get("filter").asString() : "lowpass";
            for (char& c : filtStr) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (filtStr == "none") layer.filterType = FoleyFilter::None;
            else if (filtStr == "highpass") layer.filterType = FoleyFilter::Highpass;
            else if (filtStr == "bandpass") layer.filterType = FoleyFilter::Bandpass;
            else layer.filterType = FoleyFilter::Lowpass;

            if (item.hasKey("gain")) layer.gain = std::clamp(item.get("gain").asFloat(0.35f), 0.0f, 2.0f);
            if (item.hasKey("default_level")) {
                layer.defaultLevel = std::clamp(item.get("default_level").asFloat(1.0f), 0.0f, kMaxAmbienceLayerGain);
            } else if (item.hasKey("default_gain")) {
                layer.defaultLevel = std::clamp(item.get("default_gain").asFloat(1.0f), 0.0f, kMaxAmbienceLayerGain);
            }
            if (item.hasKey("cutoff")) {
                layer.cutoff = std::clamp(item.get("cutoff").asFloat(1000.0f), 20.0f, 20000.0f);
            } else if (layer.type == AmbienceLayerType::MusicBox) {
                layer.cutoff = 20000.0f;
            }
            if (item.hasKey("q")) layer.q = std::clamp(item.get("q").asFloat(0.707f), 0.1f, 20.0f);
            if (item.hasKey("lfo_rate")) layer.lfoRate = std::clamp(item.get("lfo_rate").asFloat(0.0f), 0.0f, 20.0f);
            if (item.hasKey("lfo_depth")) layer.lfoDepth = std::max(0.0f, item.get("lfo_depth").asFloat(0.0f));
            if (item.hasKey("amp_mod")) layer.ampModDepth = std::clamp(item.get("amp_mod").asFloat(0.0f), 0.0f, 0.95f);
            if (item.hasKey("detune")) {
                layer.detuneCents = std::clamp(item.get("detune").asFloat(22.0f), 0.0f, 60.0f);
            } else if (item.hasKey("detune_cents")) {
                layer.detuneCents = std::clamp(item.get("detune_cents").asFloat(22.0f), 0.0f, 60.0f);
            }

            if (item.hasKey("rate")) layer.rate = std::clamp(item.get("rate").asFloat(8.0f), 0.05f, 200.0f);
            if (item.hasKey("freq_min")) layer.freqMin = std::clamp(item.get("freq_min").asFloat(800.0f), 40.0f, 18000.0f);
            if (item.hasKey("freq_max")) layer.freqMax = std::clamp(item.get("freq_max").asFloat(4000.0f), layer.freqMin, 19000.0f);
            if (item.hasKey("freq_sweep")) layer.freqSweep = std::clamp(item.get("freq_sweep").asFloat(1.0f), 0.1f, 4.0f);
            if (item.hasKey("attack") && layer.type != AmbienceLayerType::OceanWave) {
                layer.attackSec = std::clamp(item.get("attack").asFloat(0.0f), 0.0f, 1.0f);
            }
            if (item.hasKey("decay")) {
                if (layer.type == AmbienceLayerType::OceanWave) {
                    layer.waveDecaySec = std::clamp(item.get("decay").asFloat(5.5f), 1.0f, 18.0f);
                } else {
                    layer.decaySec = std::clamp(item.get("decay").asFloat(0.02f), 0.002f, 1.5f);
                }
            }
            if (item.hasKey("stereo_spread")) layer.stereoSpread = std::clamp(item.get("stereo_spread").asFloat(0.5f), 0.0f, 1.0f);
            if (item.hasKey("tonal")) layer.tonal = item.get("tonal").asBoolean(false);

            // Procedural OceanWave parameters
            if (layer.type == AmbienceLayerType::OceanWave) {
                if (item.hasKey("period_min")) layer.wavePeriodMin = std::clamp(item.get("period_min").asFloat(6.0f), 1.5f, 30.0f);
                if (item.hasKey("period_max")) layer.wavePeriodMax = std::clamp(item.get("period_max").asFloat(11.0f), layer.wavePeriodMin, 45.0f);
                if (item.hasKey("attack")) layer.waveAttackSec = std::clamp(item.get("attack").asFloat(2.8f), 0.3f, 12.0f);
                if (item.hasKey("crest")) layer.waveCrestSec = std::clamp(item.get("crest").asFloat(0.65f), 0.1f, 4.0f);
                if (item.hasKey("wave_decay")) layer.waveDecaySec = std::clamp(item.get("wave_decay").asFloat(5.5f), 1.0f, 18.0f);
                if (item.hasKey("amp_min")) layer.waveAmpMin = std::clamp(item.get("amp_min").asFloat(0.48f), 0.1f, 1.2f);
                if (item.hasKey("amp_max")) layer.waveAmpMax = std::clamp(item.get("amp_max").asFloat(1.0f), layer.waveAmpMin, 1.5f);
                if (item.hasKey("floor")) layer.waveFloor = std::clamp(item.get("floor").asFloat(0.09f), 0.0f, 0.4f);
                if (item.hasKey("stereo_delay_ms")) {
                    layer.waveStereoDelaySec = std::clamp(item.get("stereo_delay_ms").asFloat(260.0f), 0.0f, 800.0f) * 0.001f;
                } else if (item.hasKey("stereo_delay")) {
                    layer.waveStereoDelaySec = std::clamp(item.get("stereo_delay").asFloat(0.26f), 0.0f, 0.8f);
                }
                if (item.hasKey("rumble_gain")) layer.waveRumbleGain = std::clamp(item.get("rumble_gain").asFloat(0.72f), 0.0f, 2.0f);
                if (item.hasKey("rumble_cutoff_min")) layer.waveRumbleCutMin = std::clamp(item.get("rumble_cutoff_min").asFloat(80.0f), 30.0f, 400.0f);
                if (item.hasKey("rumble_cutoff_max")) layer.waveRumbleCutMax = std::clamp(item.get("rumble_cutoff_max").asFloat(360.0f), layer.waveRumbleCutMin, 900.0f);
                if (item.hasKey("rumble_density")) layer.waveRumbleDensity = std::clamp(item.get("rumble_density").asFloat(115.0f), 10.0f, 400.0f);
                if (item.hasKey("surf_gain")) layer.waveSurfGain = std::clamp(item.get("surf_gain").asFloat(0.58f), 0.0f, 2.0f);
                if (item.hasKey("surf_cutoff_min")) layer.waveSurfCutMin = std::clamp(item.get("surf_cutoff_min").asFloat(260.0f), 100.0f, 1200.0f);
                if (item.hasKey("surf_cutoff_max")) layer.waveSurfCutMax = std::clamp(item.get("surf_cutoff_max").asFloat(2100.0f), layer.waveSurfCutMin, 6000.0f);
                if (item.hasKey("fizz_gain")) layer.waveFizzGain = std::clamp(item.get("fizz_gain").asFloat(0.26f), 0.0f, 1.5f);
                if (item.hasKey("fizz_cutoff")) layer.waveFizzCutHz = std::clamp(item.get("fizz_cutoff").asFloat(3600.0f), 1500.0f, 8000.0f);
                if (item.hasKey("fizz_density")) layer.waveFizzDensity = std::clamp(item.get("fizz_density").asFloat(2200.0f), 200.0f, 8000.0f);
            }

            // Optional 3D Binaural Spatialization parameters
            if (item.hasKey("pos")) {
                const auto posVal = item.get("pos");
                if (posVal.isList() && posVal.asList().size() >= 3) {
                    const auto& posList = posVal.asList();
                    const float px = posList[0].asFloat(0.0f);
                    const float py = posList[1].asFloat(2.5f);
                    const float pz = posList[2].asFloat(0.0f);
                    const float horiz = std::sqrt(px * px + py * py);
                    const float dist = std::sqrt(px * px + py * py + pz * pz);
                    layer.azimuthDeg = std::atan2(px, py) * (180.0f / kPi);
                    layer.elevationDeg = std::atan2(pz, std::max(0.001f, horiz)) * (180.0f / kPi);
                    layer.distanceM = std::clamp(dist, 0.5f, 50.0f);
                    layer.spatialEnabled = true;
                }
            }
            if (item.hasKey("azimuth")) {
                layer.azimuthDeg = std::clamp(item.get("azimuth").asFloat(0.0f), -180.0f, 180.0f);
                layer.spatialEnabled = true;
            }
            if (item.hasKey("azimuth_spread")) {
                layer.azimuthSpreadDeg = std::clamp(item.get("azimuth_spread").asFloat(0.0f), 0.0f, 180.0f);
                layer.hasExplicitAzSpread = true;
            }
            if (item.hasKey("elevation")) {
                layer.elevationDeg = std::clamp(item.get("elevation").asFloat(0.0f), -90.0f, 90.0f);
                layer.spatialEnabled = true;
            }
            if (item.hasKey("elevation_spread")) {
                layer.elevationSpreadDeg = std::clamp(item.get("elevation_spread").asFloat(0.0f), 0.0f, 90.0f);
            }
            if (item.hasKey("distance")) {
                layer.distanceM = std::clamp(item.get("distance").asFloat(2.5f), 0.5f, 50.0f);
                layer.spatialEnabled = true;
            }
            if (item.hasKey("distance_spread")) {
                layer.distanceSpreadM = std::clamp(item.get("distance_spread").asFloat(0.0f), 0.0f, 30.0f);
            }
            if (item.hasKey("drift_rate")) {
                layer.driftRateHz = std::clamp(item.get("drift_rate").asFloat(0.0f), 0.0f, 2.0f);
                if (layer.driftRateHz > 0.0001f) layer.spatialEnabled = true;
            }
            if (item.hasKey("drift_arc")) {
                layer.driftArcDeg = std::clamp(item.get("drift_arc").asFloat(0.0f), 0.0f, 180.0f);
                if (layer.driftArcDeg > 0.01f) layer.spatialEnabled = true;
            }
            if (layer.driftRateHz > 0.0001f && layer.driftArcDeg <= 0.01f) {
                layer.driftArcDeg = layer.hasExplicitAzSpread ? layer.azimuthSpreadDeg : 35.0f;
            }
            if (item.hasKey("reverb_send")) {
                layer.reverbSend = std::clamp(item.get("reverb_send").asFloat(0.0f), 0.0f, 1.0f);
            }
            if (item.hasKey("spatial")) {
                layer.spatialEnabled = item.get("spatial").asBoolean(layer.spatialEnabled);
            }
            if (item.hasKey("sync") && item.get("sync").isString()) {
                std::string syncStr = item.get("sync").asString();
                for (char& c : syncStr) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (syncStr == "transit" || syncStr == "transit_gantry" || syncStr == "monorail") {
                    layer.syncToTransitGobo = true;
                }
            }

            parsedEnv.layers.push_back(layer);
        }
    }

    // Environmental space acoustics profile defined by the .eats script
    // (falls back to legacy id-based inference only when an .eats file omits `acoustics:`)
    if (d.hasKey("acoustics") && d.get("acoustics").isDict()) {
        const auto& ac = d.get("acoustics");
        SpaceAcousticProfile prof{};
        if (ac.hasKey("preset") && ac.get("preset").isString()) {
            std::string pStr = ac.get("preset").asString();
            for (char& c : pStr) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (pStr == "open_air" || pStr == "beach" || pStr == "outdoor") {
                prof = spaceAcousticsForPreset(SpaceAcousticPreset::OpenAir);
            } else if (pStr == "woodland" || pStr == "forest") {
                prof = spaceAcousticsForPreset(SpaceAcousticPreset::Woodland);
            } else if (pStr == "warm_room" || pStr == "parlor" || pStr == "room") {
                prof = spaceAcousticsForPreset(SpaceAcousticPreset::WarmRoom);
            } else if (pStr == "stone_hall" || pStr == "vault" || pStr == "dungeon") {
                prof = spaceAcousticsForPreset(SpaceAcousticPreset::StoneHall);
            } else {
                prof = spaceAcousticsForPreset(SpaceAcousticPreset::NeutralRoom);
            }
        }
        if (ac.hasKey("open_air")) prof.openAirAmount = std::clamp(ac.get("open_air").asFloat(prof.openAirAmount), 0.0f, 1.0f);
        if (ac.hasKey("reflection_gain")) prof.reflectionGain = std::clamp(ac.get("reflection_gain").asFloat(prof.reflectionGain), 0.0f, 0.55f);
        if (ac.hasKey("room_size_ms")) prof.roomSizeMs = std::clamp(ac.get("room_size_ms").asFloat(prof.roomSizeMs), 0.0f, 82.0f);
        if (ac.hasKey("wall_damping_hz")) prof.wallDampingHz = std::clamp(ac.get("wall_damping_hz").asFloat(prof.wallDampingHz), 800.0f, 16000.0f);
        if (ac.hasKey("air_cutoff_hz")) prof.airCutoffHz = std::clamp(ac.get("air_cutoff_hz").asFloat(prof.airCutoffHz), 3000.0f, 20000.0f);
        if (ac.hasKey("low_mid_cut_db")) prof.lowMidCutDb = std::clamp(ac.get("low_mid_cut_db").asFloat(prof.lowMidCutDb), -12.0f, 3.0f);
        if (ac.hasKey("reverb_decay_s")) prof.reverbDecaySec = std::clamp(ac.get("reverb_decay_s").asFloat(prof.reverbDecaySec), 0.0f, 4.0f);
        if (ac.hasKey("reverb_gain")) prof.reverbGain = std::clamp(ac.get("reverb_gain").asFloat(prof.reverbGain), 0.0f, 0.85f);
        if (ac.hasKey("reverb_damping_hz")) prof.reverbDampingHz = std::clamp(ac.get("reverb_damping_hz").asFloat(prof.reverbDampingHz), 500.0f, 12000.0f);
        if (ac.hasKey("foley_late_send")) prof.foleyLateSend = std::clamp(ac.get("foley_late_send").asFloat(prof.foleyLateSend), 0.0f, 1.0f);
        prof.hasExplicitOverride = true;
        parsedEnv.acoustics = prof;
    } else {
        parsedEnv.acoustics = inferSpaceAcoustics(parsedEnv.id);
    }

    // Optional ambience-driven composable Diegetic Music Source FX (source character, dual-path occlusion,
    // dynamic swells/transit ducking, 3D placement, and sends into the unified Shared Scene Space Bus)
    parsedEnv.musicFx = MusicSceneEffect{};
    if (d.hasKey("music_fx") && d.get("music_fx").isDict()) {
        const auto& mf = d.get("music_fx");
        MusicSceneEffect fx{};
        fx.enabled = true;
        if (mf.hasKey("enabled")) fx.enabled = mf.get("enabled").asBoolean(true);
        if (mf.hasKey("drive")) fx.drive = std::clamp(mf.get("drive").asFloat(0.0f), 0.0f, 1.0f);
        if (mf.hasKey("bass_boost_db")) fx.bassBoostDb = std::clamp(mf.get("bass_boost_db").asFloat(0.0f), -12.0f, 12.0f);
        if (mf.hasKey("wall_bass_hz")) fx.wallBassHz = std::clamp(mf.get("wall_bass_hz").asFloat(0.0f), 0.0f, 450.0f);
        if (mf.hasKey("wall_bass_gain")) fx.wallBassGain = std::clamp(mf.get("wall_bass_gain").asFloat(0.85f), 0.0f, 2.0f);
        if (mf.hasKey("lowpass_hz")) fx.lowpassHz = std::clamp(mf.get("lowpass_hz").asFloat(20000.0f), 180.0f, 20000.0f);
        else if (mf.hasKey("cutoff")) fx.lowpassHz = std::clamp(mf.get("cutoff").asFloat(20000.0f), 180.0f, 20000.0f);
        if (mf.hasKey("highpass_hz")) fx.highpassHz = std::clamp(mf.get("highpass_hz").asFloat(20.0f), 20.0f, 6000.0f);
        if (mf.hasKey("q")) fx.filterQ = std::clamp(mf.get("q").asFloat(0.707f), 0.35f, 4.0f);
        if (mf.hasKey("steep_lowpass")) fx.steepLowpass = mf.get("steep_lowpass").asBoolean(false);
        if (mf.hasKey("swell_rate")) fx.swellRateHz = std::clamp(mf.get("swell_rate").asFloat(0.0f), 0.0f, 0.5f);
        if (mf.hasKey("swell_open_hz")) fx.swellOpenHz = std::clamp(mf.get("swell_open_hz").asFloat(3200.0f), 250.0f, 18000.0f);
        if (mf.hasKey("swell_gain_boost")) fx.swellGainBoost = std::clamp(mf.get("swell_gain_boost").asFloat(0.35f), 0.0f, 1.5f);
        if (mf.hasKey("swell_hold_s")) fx.swellHoldSec = std::clamp(mf.get("swell_hold_s").asFloat(2.2f), 0.3f, 12.0f);
        if (mf.hasKey("transit_duck")) fx.transitDuck = std::clamp(mf.get("transit_duck").asFloat(0.0f), 0.0f, 0.9f);
        if (mf.hasKey("azimuth")) fx.azimuthDeg = std::clamp(mf.get("azimuth").asFloat(0.0f), -180.0f, 180.0f);
        if (mf.hasKey("elevation")) fx.elevationDeg = std::clamp(mf.get("elevation").asFloat(0.0f), -90.0f, 90.0f);
        if (mf.hasKey("distance")) fx.distanceM = std::clamp(mf.get("distance").asFloat(2.5f), 0.8f, 40.0f);
        if (mf.hasKey("stereo_width")) fx.stereoWidth = std::clamp(mf.get("stereo_width").asFloat(1.0f), 0.0f, 1.0f);
        if (mf.hasKey("reverb_send")) fx.reverbSend = std::clamp(mf.get("reverb_send").asFloat(0.0f), 0.0f, 1.5f);
        if (mf.hasKey("late_reverb_send")) fx.lateReverbSend = std::clamp(mf.get("late_reverb_send").asFloat(-1.0f), -1.0f, 1.5f);
        if (mf.hasKey("gain")) fx.gainScale = std::clamp(mf.get("gain").asFloat(1.0f), 0.1f, 2.5f);
        parsedEnv.musicFx = fx;
    }

    return !parsedEnv.layers.empty();
}

bool AudioFoleyEngine::activeAmbienceSupportsTransitSync() const noexcept {
    if (!ambienceEnabled_.load(std::memory_order_acquire)) return false;
    const uint32_t bankIdx = activeAmbienceBankIdx_.load(std::memory_order_acquire) & 1u;
    const AmbienceEnvDef& env = ambienceBanks_[bankIdx];
    for (const auto& layer : env.layers) {
        if (layer.syncToTransitGobo || layer.type == AmbienceLayerType::TransitPass) {
            return true;
        }
    }
    return false;
}

void AudioFoleyEngine::setSurfaceMaterialFromTheme(const std::string& themeSlug) noexcept {
    std::string s;
    s.reserve(themeSlug.size());
    for (char c : themeSlug) s += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    SurfaceAcousticMaterial mat = SurfaceAcousticMaterial::Felt;
    if (s.find("sand") != std::string::npos || s.find("beach") != std::string::npos ||
        s.find("dune") != std::string::npos || s.find("shore") != std::string::npos) {
        mat = SurfaceAcousticMaterial::Sand;
    } else if (s.find("marble") != std::string::npos || s.find("stone") != std::string::npos ||
               s.find("slate") != std::string::npos || s.find("granite") != std::string::npos) {
        mat = SurfaceAcousticMaterial::Stone;
    } else if (s.find("chrome") != std::string::npos || s.find("metal") != std::string::npos ||
               s.find("steel") != std::string::npos || s.find("iron") != std::string::npos) {
        mat = SurfaceAcousticMaterial::Metal;
    } else if (s.find("wood") != std::string::npos || s.find("oak") != std::string::npos ||
               s.find("mahogany") != std::string::npos || s.find("walnut") != std::string::npos) {
        mat = SurfaceAcousticMaterial::Wood;
    } else if (s.find("moss") != std::string::npos || s.find("forest") != std::string::npos ||
               s.find("grass") != std::string::npos || s.find("meadow") != std::string::npos) {
        mat = SurfaceAcousticMaterial::Moss;
    } else if (s.find("leather") != std::string::npos || s.find("cowhide") != std::string::npos ||
               s.find("hide") != std::string::npos) {
        mat = SurfaceAcousticMaterial::Leather;
    }
    surfaceMaterial_.store(mat, std::memory_order_relaxed);
}

SpaceAcousticProfile AudioFoleyEngine::spaceAcousticsForPreset(SpaceAcousticPreset preset) noexcept {
    SpaceAcousticProfile p{};
    p.preset = preset;
    switch (preset) {
        case SpaceAcousticPreset::OpenAir:
            // Wide open coastal air: zero wall reflections, gentle proximity low-mid cut, natural open-air high roll-off
            p.openAirAmount = 1.0f;
            p.reflectionGain = 0.0f;
            p.roomSizeMs = 0.0f;
            p.wallDampingHz = 4000.0f;
            p.airCutoffHz = 11200.0f;
            p.lowMidCutDb = -2.6f;
            p.reverbDecaySec = 0.0f;
            p.reverbGain = 0.0f;
            p.reverbDampingHz = 2000.0f;
            p.foleyLateSend = 0.0f;
            break;
        case SpaceAcousticPreset::Woodland:
            // Semi-open forest clearing: mostly open air with barely-there distant scatter
            p.openAirAmount = 0.78f;
            p.reflectionGain = 0.035f;
            p.roomSizeMs = 28.0f;
            p.wallDampingHz = 2600.0f;
            p.airCutoffHz = 12600.0f;
            p.lowMidCutDb = -1.8f;
            p.reverbDecaySec = 0.35f;
            p.reverbGain = 0.08f;
            p.reverbDampingHz = 1600.0f;
            p.foleyLateSend = 0.12f;
            break;
        case SpaceAcousticPreset::StoneHall:
            // Stone hall / vault / urban canyon: crisp early reflections + dark resonant FDN tail
            p.openAirAmount = 0.0f;
            p.reflectionGain = 0.22f;
            p.roomSizeMs = 64.0f;
            p.wallDampingHz = 6400.0f;
            p.airCutoffHz = 16500.0f;
            p.lowMidCutDb = 0.0f;
            p.reverbDecaySec = 1.65f;
            p.reverbGain = 0.36f;
            p.reverbDampingHz = 2100.0f;
            p.foleyLateSend = 0.28f;
            break;
        case SpaceAcousticPreset::WarmRoom:
            // Warm cozy indoor room: tight, intimate wood/fabric early reflections + short warm tail
            p.openAirAmount = 0.0f;
            p.reflectionGain = 0.095f;
            p.roomSizeMs = 17.0f;
            p.wallDampingHz = 3400.0f;
            p.airCutoffHz = 15800.0f;
            p.lowMidCutDb = 0.0f;
            p.reverbDecaySec = 0.45f;
            p.reverbGain = 0.16f;
            p.reverbDampingHz = 2200.0f;
            p.foleyLateSend = 0.18f;
            break;
        case SpaceAcousticPreset::NeutralRoom:
        default:
            break;
    }
    return p;
}

SpaceAcousticProfile AudioFoleyEngine::inferSpaceAcoustics(const std::string& envId) noexcept {
    // Zero-allocation ASCII case-insensitive substring check (safe on RT audio thread)
    auto containsCI = [](std::string_view hay, std::string_view needle) noexcept -> bool {
        if (needle.empty() || needle.size() > hay.size()) return false;
        const size_t limit = hay.size() - needle.size();
        for (size_t i = 0; i <= limit; ++i) {
            bool match = true;
            for (size_t j = 0; j < needle.size(); ++j) {
                unsigned char c = static_cast<unsigned char>(hay[i + j]);
                if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c - 'A' + 'a');
                if (c != static_cast<unsigned char>(needle[j])) {
                    match = false;
                    break;
                }
            }
            if (match) return true;
        }
        return false;
    };

    const std::string_view s(envId);
    if (containsCI(s, "ocean") || containsCI(s, "shore") ||
        containsCI(s, "cove") || containsCI(s, "beach") ||
        containsCI(s, "wind")) {
        return spaceAcousticsForPreset(SpaceAcousticPreset::OpenAir);
    }
    if (containsCI(s, "woodland") || containsCI(s, "river") ||
        containsCI(s, "campfire") || containsCI(s, "forest")) {
        return spaceAcousticsForPreset(SpaceAcousticPreset::Woodland);
    }
    if (containsCI(s, "catacomb") || containsCI(s, "vault") ||
        containsCI(s, "dungeon") || containsCI(s, "crypt")) {
        return spaceAcousticsForPreset(SpaceAcousticPreset::StoneHall);
    }
    if (containsCI(s, "fireplace") || containsCI(s, "rain") ||
        containsCI(s, "parlor")) {
        return spaceAcousticsForPreset(SpaceAcousticPreset::WarmRoom);
    }
    return spaceAcousticsForPreset(SpaceAcousticPreset::NeutralRoom);
}

void AudioFoleyEngine::rebuildSpaceAcoustics(const SpaceAcousticProfile& prof, float sampleRate) noexcept {
    currentOpenAirAmount_ = std::clamp(prof.openAirAmount, 0.0f, 1.0f);
    // 1. Direct-path low-mid proximity shelf (strips indoor warmth in open air)
    if (std::abs(prof.lowMidCutDb) > 0.1f) {
        const auto c = makeLowshelf(320.0f, prof.lowMidCutDb, sampleRate);
        directLowShelfL_.c = c;
        directLowShelfR_.c = c;
        directLowShelfL_.reset();
        directLowShelfR_.reset();
        directLowShelfActive_ = true;
    } else {
        directLowShelfActive_ = false;
    }

    // 2. Direct-path 1-pole air absorption lowpass
    if (prof.airCutoffHz < sampleRate * 0.34f) {
        const float rc = 1.0f / (kTwoPi * std::max(1000.0f, prof.airCutoffHz));
        const float dt = 1.0f / sampleRate;
        directAirAlpha_ = std::clamp(dt / (rc + dt), 0.05f, 1.0f);
    } else {
        directAirAlpha_ = 1.0f;
    }
    directAirLpL_ = 0.0f;
    directAirLpR_ = 0.0f;

    // 3. Shared Sparse Velvet-Noise Early-Reflection FIR (0 taps for open air, 10-20 taps for enclosed spaces)
    earlyReflBufL_.fill(0.0f);
    earlyReflBufR_.fill(0.0f);
    earlyReflWriteIdx_ = 0;
    earlyReflLpL_ = 0.0f;
    earlyReflLpR_ = 0.0f;

    const float dt = 1.0f / sampleRate;
    if (prof.reflectionGain <= 0.005f || prof.roomSizeMs <= 1.0f) {
        numEarlyReflTaps_ = 0;
        earlyReflWetGain_ = 0.0f;
    } else {
        const float dampRc = 1.0f / (kTwoPi * std::clamp(prof.wallDampingHz, 600.0f, 16000.0f));
        earlyReflDampAlpha_ = std::clamp(dt / (dampRc + dt), 0.05f, 0.95f);

        const uint8_t tapCount = (prof.preset == SpaceAcousticPreset::Woodland) ? 10u
                               : (prof.preset == SpaceAcousticPreset::WarmRoom) ? 14u
                               : static_cast<uint8_t>(kMaxEarlyReflTaps);
        numEarlyReflTaps_ = tapCount;
        earlyReflWetGain_ = std::clamp(prof.reflectionGain, 0.0f, 0.55f);

        const float minMs = (prof.preset == SpaceAcousticPreset::Woodland) ? 11.0f : 3.5f;
        const float maxMs = std::clamp(prof.roomSizeMs, minMs + 4.0f, 82.0f);
        const float spanMs = maxMs - minMs;

        // Deterministic velvet-noise tap placement with alternating signs & stereo decorrelation
        uint32_t h = 0x2F6E2B1u ^ (static_cast<uint32_t>(prof.preset) * 2654435761u);
        auto nextU = [&]() noexcept -> float {
            h ^= (h << 13);
            h ^= (h >> 17);
            h ^= (h << 5);
            return static_cast<float>(h & 0xFFFFu) / 65535.0f;
        };

        float energySum = 0.0f;
        for (uint8_t i = 0; i < tapCount; ++i) {
            const float frac = (static_cast<float>(i) + 0.25f + 0.50f * nextU()) / static_cast<float>(tapCount);
            const float ms = minMs + spanMs * (frac * frac * 0.45f + frac * 0.55f);
            const uint16_t dSamp = static_cast<uint16_t>(std::clamp(ms * 0.001f * sampleRate, 16.0f, static_cast<float>(kEarlyReflBufferSize - 2)));

            const float decay = std::exp(-2.3f * frac);
            const float signL = ((i & 1u) == 0u) ? 1.0f : -1.0f;
            const float signR = (((i + (nextU() > 0.5f ? 1u : 0u)) & 1u) == 0u) ? 1.0f : -1.0f;
            const float panBias = 0.72f + 0.28f * nextU();
            const float gL = signL * decay * ((i & 1u) ? panBias : (1.72f - panBias));
            const float gR = signR * decay * ((i & 1u) ? (1.72f - panBias) : panBias);
            earlyReflTaps_[i] = EarlyReflTap{dSamp, gL, gR};
            energySum += 0.5f * (gL * gL + gR * gR);
        }

        const float norm = (energySum > 0.0001f) ? (1.0f / std::sqrt(energySum)) : 1.0f;
        for (uint8_t i = 0; i < tapCount; ++i) {
            earlyReflTaps_[i].gainL *= norm;
            earlyReflTaps_[i].gainR *= norm;
        }
    }

    // 4. Shared 4-Line Hadamard FDN Late Reverb Tail
    sharedFdn_.reset();
    sharedFdn_.foleyLateSend = std::clamp(prof.foleyLateSend, 0.0f, 1.0f);
    if (prof.reverbDecaySec <= 0.05f || prof.reverbGain <= 0.005f) {
        sharedFdn_.active = false;
        sharedFdn_.wetGain = 0.0f;
        sharedFdn_.fbGains.fill(0.0f);
    } else {
        sharedFdn_.active = true;
        sharedFdn_.wetGain = std::clamp(prof.reverbGain, 0.0f, 0.85f);
        const float fdnDampRc = 1.0f / (kTwoPi * std::clamp(prof.reverbDampingHz, 500.0f, 12000.0f));
        sharedFdn_.dampAlpha = std::clamp(dt / (fdnDampRc + dt), 0.04f, 0.92f);

        // Scale 4 mutually-prime base delays by room size and sample rate
        const float sizeScale = std::clamp(0.55f + (prof.roomSizeMs / 64.0f) * 0.55f, 0.55f, 1.35f);
        const float srScale = sampleRate / 48000.0f;
        static constexpr float kBaseDelays48k[4] = {1129.0f, 1511.0f, 2027.0f, 2713.0f};
        const float rt60 = std::clamp(prof.reverbDecaySec, 0.15f, 4.0f);
        for (int k = 0; k < 4; ++k) {
            const uint16_t d = static_cast<uint16_t>(std::clamp(
                kBaseDelays48k[k] * sizeScale * srScale, 128.0f, static_cast<float>(kFdnBufferSize - 2)));
            sharedFdn_.delays[k] = d;
            const float delaySec = static_cast<float>(d) / sampleRate;
            // g = 10^(-3 * delaySec / RT60)
            sharedFdn_.fbGains[k] = std::clamp(std::pow(10.0f, -3.0f * delaySec / rt60), 0.15f, 0.96f);
        }
    }
}

namespace {
std::vector<SoundPackDef>& soundPackRegistryStorage() {
    static std::vector<SoundPackDef> s_packs;
    return s_packs;
}
bool& soundPacksScannedFlag() {
    static bool s_scanned = false;
    return s_scanned;
}
std::vector<AmbienceEnvDef>& ambienceRegistryStorage() {
    static std::vector<AmbienceEnvDef> s_ambiences;
    return s_ambiences;
}
bool& ambiencesScannedFlag() {
    static bool s_scanned = false;
    return s_scanned;
}
} // namespace

void AudioFoleyEngine::registerSoundPack(const SoundPackDef& def) {
    if (def.id.empty()) return;
    if (!soundPacksScannedFlag()) {
        scanSoundPacks("sounds");
    }
    auto& packs = soundPackRegistryStorage();
    for (auto& sp : packs) {
        if (sp.id == def.id) {
            sp = def;
            return;
        }
    }
    packs.push_back(def);
}

namespace {

std::string prettifyAudioStem(const std::string& stem) {
    std::string out;
    out.reserve(stem.size());
    bool capNext = true;
    for (char c : stem) {
        if (c == '_' || c == '-') {
            out.push_back(' ');
            capNext = true;
        } else {
            out.push_back(capNext
                ? static_cast<char>(std::toupper(static_cast<unsigned char>(c)))
                : c);
            capNext = false;
        }
    }
    return out;
}

std::string toLowerAudioStr(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

} // namespace

void AudioFoleyEngine::scanSoundPacks(const std::string& dir) {
    soundPacksScannedFlag() = true;
    auto& packs = soundPackRegistryStorage();

    // 1. Unified dynamic discovery: scan all *.eats files in /sounds/ via EatsPackageLoader
    const auto files = EatsPackageLoader::listEatsFiles(dir);
    for (const auto& filePath : files) {
        EatsLoadResult pkgRes;
        if (EatsPackageLoader::loadFile(filePath, pkgRes) && !pkgRes.soundPackIds.empty()) {
            continue;
        }
        // Fallback for legacy sound pack scripts without an explicit sol.define_sound_pack({...})
        const std::filesystem::path p(filePath);
        const std::string stem = p.stem().string();
        const std::string id = toLowerAudioStr(stem);
        if (id.empty()) continue;
        bool exists = false;
        for (const auto& sp : packs) {
            if (sp.id == id) { exists = true; break; }
        }
        if (!exists) {
            SoundPackDef def{};
            def.id = id;
            def.name = prettifyAudioStem(stem);
            def.filePath = filePath;
            packs.push_back(std::move(def));
        }
    }

    // 2. Fallback to built-in list only if the sounds directory wasn't found on disk
    if (files.empty()) {
        const std::vector<std::pair<std::string, std::string>> builtins = {
            {"default", "Default"},
            {"copag_plastic", "Copag"},
            {"vintage_bicycle", "Bicycle"},
            {"bass_heavy", "Bass"},
            {"glass_crystal", "Crystal"},
            {"futuristic", "Futuristic"},
            {"retro_8bit", "8-Bit"}
        };
        for (const auto& [id, name] : builtins) {
            bool exists = false;
            for (const auto& sp : packs) {
                if (sp.id == id) { exists = true; break; }
            }
            if (!exists) {
                SoundPackDef def{};
                def.id = id;
                def.name = name;
                def.filePath = dir + "/" + id + ".eats";
                packs.push_back(std::move(def));
            }
        }
    }

    // Always ensure "default" exists
    bool hasDefault = false;
    for (const auto& sp : packs) {
        if (sp.id == "default") { hasDefault = true; break; }
    }
    if (!hasDefault) {
        SoundPackDef def{};
        def.id = "default";
        def.name = "Default";
        packs.push_back(std::move(def));
    }

    // Keep "default" pinned first; sort all remaining sound packs alphabetically by display name
    std::stable_sort(packs.begin(), packs.end(), [](const SoundPackDef& a, const SoundPackDef& b) {
        if (a.id == "default" && b.id != "default") return true;
        if (b.id == "default" && a.id != "default") return false;
        return toLowerAudioStr(a.name.empty() ? a.id : a.name) <
               toLowerAudioStr(b.name.empty() ? b.id : b.name);
    });
}

const std::vector<SoundPackDef>& AudioFoleyEngine::availableSoundPacks() {
    if (!soundPacksScannedFlag()) {
        scanSoundPacks("sounds");
    }
    return soundPackRegistryStorage();
}

void AudioFoleyEngine::registerAmbience(const AmbienceEnvDef& def) {
    if (def.id.empty()) return;
    if (!ambiencesScannedFlag()) {
        scanAmbiences("ambience");
    }
    auto& ambiences = ambienceRegistryStorage();
    for (auto& amb : ambiences) {
        if (amb.id == def.id) {
            amb = def;
            return;
        }
    }
    ambiences.push_back(def);
}

void AudioFoleyEngine::scanAmbiences(const std::string& dir) {
    ambiencesScannedFlag() = true;
    auto& ambiences = ambienceRegistryStorage();

    // Always ensure "off" exists
    bool hasOff = false;
    for (const auto& amb : ambiences) {
        if (amb.id == "off") { hasOff = true; break; }
    }
    if (!hasOff) {
        AmbienceEnvDef offDef{};
        offDef.id = "off";
        offDef.name = "Off";
        ambiences.push_back(std::move(offDef));
    }

    // 1. Unified dynamic discovery: scan all *.eats files in /ambience/ via EatsPackageLoader
    const auto files = EatsPackageLoader::listEatsFiles(dir);
    for (const auto& filePath : files) {
        EatsLoadResult pkgRes;
        if (EatsPackageLoader::loadFile(filePath, pkgRes) && !pkgRes.ambienceIds.empty()) {
            continue;
        }
        // Fallback if an ambience .eats file didn't register through EatsPackageLoader
        const std::filesystem::path p(filePath);
        const std::string stem = p.stem().string();
        const std::string id = toLowerAudioStr(stem);
        if (id.empty() || id == "off") continue;
        bool exists = false;
        for (const auto& amb : ambiences) {
            if (amb.id == id) { exists = true; break; }
        }
        if (!exists) {
            AmbienceEnvDef def{};
            def.id = id;
            def.name = prettifyAudioStem(stem);
            def.filePath = filePath;
            ambiences.push_back(std::move(def));
        }
    }

    // 2. Fallback to built-in list only if the ambience directory wasn't found on disk
    if (files.empty()) {
        const std::vector<std::pair<std::string, std::string>> builtins = {
            {"rain", "Rain"},
            {"fireplace", "Fireplace"},
            {"campfire", "Campfire"},
            {"wind", "Wind"},
            {"woodlands", "Woodlands"},
            {"riverbed", "Riverbed"},
            {"ocean_surf", "Ocean Surf"},
            {"rocky_cove", "Rocky Cove"},
            {"night_shore", "Night Shore"},
            {"torchlit_dungeon", "Torchlit Dungeon"},
            {"catacombs", "Dripping Catacombs"},
            {"deep_vault", "Deep Vault"},
            {"whitenoise", "White Noise"}
        };
        for (const auto& [id, name] : builtins) {
            bool exists = false;
            for (const auto& amb : ambiences) {
                if (amb.id == id) { exists = true; break; }
            }
            if (!exists) {
                AmbienceEnvDef def{};
                def.id = id;
                def.name = name;
                ambiences.push_back(std::move(def));
            }
        }
    }

    // Keep "off" pinned first; sort all remaining ambiences alphabetically by display name
    std::stable_sort(ambiences.begin(), ambiences.end(), [](const AmbienceEnvDef& a, const AmbienceEnvDef& b) {
        if (a.id == "off" && b.id != "off") return true;
        if (b.id == "off" && a.id != "off") return false;
        return toLowerAudioStr(a.name.empty() ? a.id : a.name) <
               toLowerAudioStr(b.name.empty() ? b.id : b.name);
    });
}

const std::vector<AmbienceEnvDef>& AudioFoleyEngine::availableAmbiences() {
    if (!ambiencesScannedFlag()) {
        scanAmbiences("ambience");
    }
    return ambienceRegistryStorage();
}

const AmbienceEnvDef* AudioFoleyEngine::findAmbience(const std::string& envId) {
    if (envId.empty()) return nullptr;
    const std::string lower = toLowerAudioStr(envId);
    for (const auto& amb : availableAmbiences()) {
        if (amb.id == lower || amb.id == envId) {
            return &amb;
        }
    }
    return nullptr;
}

void AudioFoleyEngine::setAmbienceLayerGain(size_t layerIndex, float multiplier) noexcept {
    if (layerIndex >= kMaxAmbienceLayers) return;
    ambienceLayerGains_[layerIndex].store(std::clamp(multiplier, 0.0f, kMaxAmbienceLayerGain), std::memory_order_relaxed);
}

int AudioFoleyEngine::findAmbienceLayerIndex(const std::string& layerNameOrId) const noexcept {
    if (layerNameOrId.empty()) return -1;
    std::string target = layerNameOrId;
    std::transform(target.begin(), target.end(), target.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const auto& env = ambienceBanks_[activeAmbienceBankIdx_.load(std::memory_order_acquire)];
    const size_t n = std::min(env.layers.size(), kMaxAmbienceLayers);
    for (size_t i = 0; i < n; ++i) {
        std::string lid = env.layers[i].id;
        std::string lname = env.layers[i].name;
        std::transform(lid.begin(), lid.end(), lid.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        std::transform(lname.begin(), lname.end(), lname.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (lid == target || lname == target) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool AudioFoleyEngine::setAmbienceLayerGainByName(const std::string& layerNameOrId, float multiplier) noexcept {
    const int idx = findAmbienceLayerIndex(layerNameOrId);
    if (idx < 0) return false;
    setAmbienceLayerGain(static_cast<size_t>(idx), multiplier);
    return true;
}

float AudioFoleyEngine::getAmbienceLayerGain(size_t layerIndex) const noexcept {
    if (layerIndex >= kMaxAmbienceLayers) return 1.0f;
    return ambienceLayerGains_[layerIndex].load(std::memory_order_relaxed);
}

void AudioFoleyEngine::resetAmbienceLayerGains() noexcept {
    const auto& env = ambienceBanks_[activeAmbienceBankIdx_.load(std::memory_order_acquire)];
    const size_t n = std::min(env.layers.size(), kMaxAmbienceLayers);
    for (size_t i = 0; i < kMaxAmbienceLayers; ++i) {
        const float defLevel = (i < n)
            ? std::clamp(env.layers[i].defaultLevel, 0.0f, kMaxAmbienceLayerGain)
            : 1.0f;
        ambienceLayerGains_[i].store(defLevel, std::memory_order_relaxed);
    }
    ambienceRateScale_.store(1.0f, std::memory_order_relaxed);
}

void AudioFoleyEngine::applyAmbienceLayerOverrides(const std::unordered_map<std::string, float>& overrides) {
    resetAmbienceLayerGains();
    if (overrides.empty()) return;
    const auto& env = ambienceBanks_[activeAmbienceBankIdx_.load(std::memory_order_acquire)];
    const size_t n = std::min(env.layers.size(), kMaxAmbienceLayers);
    for (size_t i = 0; i < n; ++i) {
        auto it = overrides.find(env.layers[i].id);
        if (it != overrides.end()) {
            setAmbienceLayerGain(i, it->second);
        }
    }
}

bool AudioFoleyEngine::loadAmbienceFromEatsScript(const std::string& script) {
    if (script.empty()) return false;

    AmbienceEnvDef parsedEnv{};
    bool hasEnv = false;

    eatsbits::eatscript::Evaluator evaluator;

    auto defineEnvFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                           const std::map<std::string, eatsbits::eatscript::Value>&) -> eatsbits::eatscript::Value {
        if (args.empty()) return eatsbits::eatscript::Value(false);
        hasEnv = parseAmbienceDict(args[0], parsedEnv);
        return eatsbits::eatscript::Value(hasEnv);
    };

    evaluator.setVariable("sol", eatsbits::eatscript::Value(std::map<std::string, eatsbits::eatscript::Value>{}));
    evaluator.registerMemberFunction("sol", "define_ambience", defineEnvFn);
    evaluator.setVariable("ambience", eatsbits::eatscript::Value(std::map<std::string, eatsbits::eatscript::Value>{}));
    evaluator.registerMemberFunction("ambience", "define_environment", defineEnvFn);
    evaluator.registerFunction("define_environment", defineEnvFn);

    try {
        evaluator.evaluateSource(script);
        if (!evaluator.getLastError().empty() || !hasEnv) {
            return false;
        }
    } catch (...) {
        return false;
    }

    {
        std::lock_guard<std::recursive_mutex> lk(bankWriteMutex_);
        waitForAudioEpochSafe(lastAmbienceSwapEpoch_);
        uint32_t inactiveIdx = 1 - activeAmbienceBankIdx_.load(std::memory_order_relaxed);
        ambienceBanks_[inactiveIdx] = std::move(parsedEnv);
        activeAmbienceBankIdx_.store(inactiveIdx, std::memory_order_release);
        lastAmbienceSwapEpoch_ = audioCallbackEpoch_.load(std::memory_order_acquire);
    }
    ambienceGeneration_.fetch_add(1, std::memory_order_release);
    ambienceEnabled_.store(true, std::memory_order_release);
    return true;
}

bool AudioFoleyEngine::populateBuiltinAmbience(const std::string& envId, AmbienceEnvDef& outDef) {
    outDef = AmbienceEnvDef{};
    outDef.id = envId;
    if (envId == "whitenoise") {
        outDef.name = "White Noise";
        AmbienceLayerDef l{};
        l.type = AmbienceLayerType::NoiseBed;
        l.noiseColor = AmbienceNoiseColor::White;
        l.filterType = FoleyFilter::Lowpass;
        l.cutoff = 11000.0f;
        l.q = 0.707f;
        l.gain = 0.22f;
        outDef.layers.push_back(l);
        return true;
    }
    if (envId == "rain") {
        outDef.name = "Rain";
        AmbienceLayerDef sheet{};
        sheet.type = AmbienceLayerType::NoiseBed;
        sheet.noiseColor = AmbienceNoiseColor::Pink;
        sheet.filterType = FoleyFilter::Lowpass;
        sheet.cutoff = 2400.0f;
        sheet.q = 0.7f;
        sheet.lfoRate = 0.08f;
        sheet.lfoDepth = 450.0f;
        sheet.ampModDepth = 0.15f;
        sheet.gain = 0.34f;
        AmbienceLayerDef drops{};
        drops.type = AmbienceLayerType::StochasticGrains;
        drops.rate = 38.0f;
        drops.freqMin = 1400.0f;
        drops.freqMax = 5200.0f;
        drops.decaySec = 0.012f;
        drops.q = 3.2f;
        drops.gain = 0.28f;
        drops.stereoSpread = 0.85f;
        outDef.layers = { sheet, drops };
        return true;
    }
    if (envId == "fireplace") {
        outDef.name = "Fireplace Crackle";
        AmbienceLayerDef rumble{};
        rumble.type = AmbienceLayerType::NoiseBed;
        rumble.noiseColor = AmbienceNoiseColor::Brown;
        rumble.filterType = FoleyFilter::Lowpass;
        rumble.cutoff = 240.0f;
        rumble.gain = 0.42f;
        rumble.lfoRate = 0.14f;
        rumble.lfoDepth = 60.0f;
        AmbienceLayerDef crackle{};
        crackle.type = AmbienceLayerType::StochasticGrains;
        crackle.rate = 14.0f;
        crackle.freqMin = 2000.0f;
        crackle.freqMax = 6500.0f;
        crackle.decaySec = 0.007f;
        crackle.q = 2.4f;
        crackle.gain = 0.48f;
        crackle.stereoSpread = 0.55f;
        outDef.layers = { rumble, crackle };
        return true;
    }
    return false;
}

void AudioFoleyEngine::mixAmbience(float* outInterleavedStereo, uint32_t frameCount, float sampleRate, float ambVol) noexcept {
    const bool enabled = ambienceEnabled_.load(std::memory_order_acquire);
    const uint32_t gen = ambienceGeneration_.load(std::memory_order_acquire);

    if (gen != lastObservedAmbienceGen_) {
        lastObservedAmbienceGen_ = gen;
        for (auto& bed : ambienceBedStates_) bed.reset();
        for (auto& w : ambienceWaveStates_) w.reset();
        for (auto& g : ambienceGrains_) {
            g.active = false;
            g.spatial.reset();
        }
        for (size_t i = 0; i < kMaxAmbienceLayers; ++i) {
            ambienceLayerSmoothedGains_[i] = ambienceLayerGains_[i].load(std::memory_order_relaxed);
        }
        ambienceFadeGain_ = 0.0f;
    }

    if (!enabled && ambienceFadeGain_ <= 0.0001f) {
        return;
    }

    const auto& env = ambienceBanks_[activeAmbienceBankIdx_.load(std::memory_order_acquire)];
    const float dt = 1.0f / sampleRate;
    const float fadeStep = dt / 0.35f; // 350ms smooth fade in/out
    const float targetFade = enabled ? 1.0f : 0.0f;
    const size_t numLayers = std::min(env.layers.size(), kMaxAmbienceLayers);
    const float openAir = currentOpenAirAmount_;
    const bool hasEarlyRefl = (numEarlyReflTaps_ > 0 && earlyReflWetGain_ > 0.001f) || sharedFdn_.active;

    auto rand01 = [&]() noexcept -> float {
        return static_cast<float>(nextRng() & 0x00FFFFFFu) / 16777216.0f;
    };

    auto configureSpatial = [&](AmbienceSpatialState& st, float azDeg, float elDeg, float distM,
                                float explicitReverbSend, bool isBed) noexcept {
        constexpr float kDegToRad = kPi / 180.0f;
        const float az = azDeg * kDegToRad;
        const float el = std::clamp(elDeg, -90.0f, 90.0f) * kDegToRad;
        const float cosEl = std::cos(el);
        const float sinEl = std::sin(el);
        const float sinAz = std::sin(az);
        const float cosAz = std::cos(az);

        const float lat = std::clamp(sinAz * cosEl, -1.0f, 1.0f);
        const float absLat = std::abs(lat);
        const float dist = std::clamp(distM, 0.5f, 50.0f);

        // Perceptual inverse-distance roll-off anchored at 2.5m reference distance
        st.distAtten = std::clamp(std::pow(2.5f / dist, 0.55f), 0.18f, 1.65f);

        // Constant-power ILD panning driven by horizontal lateral projection
        const float panAngle = (lat * 0.92f + 1.0f) * 0.25f * kPi;
        st.gainL = std::cos(panAngle) * st.distAtten;
        st.gainR = std::sin(panAngle) * st.distAtten;

        // Woodworth spherical-head ITD (0 .. ~0.65ms -> 0 .. ~31 samples at 48kHz)
        const float theta = std::asin(absLat);
        const float itdSec = 0.000255f * (theta + absLat);
        st.itdDelaySamples = std::clamp(itdSec * sampleRate, 0.0f, static_cast<float>(kAmbItdBufferSize - 3));
        st.itdDelayRight = (lat < 0.0f);

        // Far-ear head-shadow lowpass
        if (absLat > 0.06f) {
            const float shadowCut = std::max(2800.0f, 16000.0f - absLat * 12600.0f);
            const float rc = 1.0f / (kTwoPi * shadowCut);
            st.headShadowAlpha = std::clamp(dt / (rc + dt), 0.14f, 1.0f);
        } else {
            st.headShadowAlpha = 1.0f;
        }

        // Combined distance air absorption + rear-hemisphere pinna damping
        const float farFactor = std::clamp((dist - 2.0f) / 22.0f, 0.0f, 1.0f);
        const float rearAmt = std::clamp(-cosAz * cosEl, 0.0f, 1.0f);
        float airCut = 18000.0f - farFactor * (9500.0f + openAir * 3800.0f);
        airCut *= (1.0f - rearAmt * 0.45f);
        if (airCut < 17200.0f) {
            const float rc = 1.0f / (kTwoPi * std::max(2400.0f, airCut));
            st.airAlpha = std::clamp(dt / (rc + dt), 0.12f, 1.0f);
        } else {
            st.airAlpha = 1.0f;
        }

        // Lightweight 1st-order elevation tilt cue (overhead = brighter air, below = warmer)
        st.elevTilt = std::clamp(sinEl * 0.28f, -0.22f, 0.28f);

        if (explicitReverbSend >= 0.0f) {
            st.reverbSend = explicitReverbSend;
        } else if (!isBed) {
            st.reverbSend = std::clamp((dist - 1.5f) / 14.0f, 0.08f, 0.65f);
        } else {
            st.reverbSend = 0.0f;
        }
    };

    auto processSpatial = [](AmbienceSpatialState& st, float sample, float& outL, float& outR) noexcept {
        float s = sample;
        if (std::abs(st.elevTilt) > 0.01f) {
            s = sample + st.elevTilt * (sample - st.prevSample);
        }
        st.prevSample = sample;

        if (st.airAlpha < 0.995f) {
            st.airLp += st.airAlpha * (s - st.airLp);
            s = st.airLp;
        }

        st.itdBuf[st.itdWriteIdx] = s;
        float farSample = s;
        if (st.itdDelaySamples > 0.05f) {
            const uint8_t dInt = static_cast<uint8_t>(st.itdDelaySamples);
            const float frac = st.itdDelaySamples - static_cast<float>(dInt);
            const uint8_t idx0 = static_cast<uint8_t>((st.itdWriteIdx + kAmbItdBufferSize - dInt) & (kAmbItdBufferSize - 1));
            const uint8_t idx1 = static_cast<uint8_t>((idx0 + kAmbItdBufferSize - 1) & (kAmbItdBufferSize - 1));
            farSample = st.itdBuf[idx0] + frac * (st.itdBuf[idx1] - st.itdBuf[idx0]);
        }
        st.itdWriteIdx = static_cast<uint8_t>((st.itdWriteIdx + 1) & (kAmbItdBufferSize - 1));

        if (st.headShadowAlpha < 0.995f) {
            st.headShadowLp += st.headShadowAlpha * (farSample - st.headShadowLp);
            farSample = st.headShadowLp;
        }

        if (st.itdDelayRight) {
            outL = s * st.gainL;
            outR = farSample * st.gainR;
        } else {
            outL = farSample * st.gainL;
            outR = s * st.gainR;
        }
    };

    // Hoist per-layer atomic gain loads out of the inner sample loop
    std::array<float, kMaxAmbienceLayers> targetLayerGains{};
    for (size_t li = 0; li < numLayers; ++li) {
        targetLayerGains[li] = ambienceLayerGains_[li].load(std::memory_order_relaxed);
    }

    int activeGrainCount = 0;
    for (const auto& g : ambienceGrains_) {
        if (g.active) ++activeGrainCount;
    }

    const int64_t blockWallMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();

    auto fastTanh = [](float x) noexcept -> float {
        if (x >= 3.0f) return 1.0f;
        if (x <= -3.0f) return -1.0f;
        const float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    };

    const float waveChurnDecay = std::exp(-dt / 0.00095f);
    const float waveRumbleDcAlpha = std::clamp(kTwoPi * 26.0f * dt, 0.0005f, 0.05f);
    const float waveSurfHpAlpha = std::clamp(kTwoPi * 180.0f * dt, 0.005f, 0.25f);
    const float waveFizzDecay = std::exp(-dt / 0.000024f);
    const float waveFizzAirOmega = kTwoPi * 11000.0f * dt;
    const float waveFizzAirAlpha = std::clamp(waveFizzAirOmega / (1.0f + waveFizzAirOmega), 0.20f, 0.95f);

    auto evalWaveEar = [](const AmbienceWaveSlot& s, float t,
                          float& outRumble, float& outSurf, float& outFizz) noexcept {
        if (t <= 0.0f) {
            outRumble = outSurf = outFizz = 0.0f;
            return;
        }
        // Layer 1: Deep Body & Impact — builds first, peaks just before the surf crest
        const float rAtk = std::max(0.25f, s.attackSec * 0.85f);
        const float rHold = s.crestSec * 0.35f;
        float eRumble = 0.0f;
        if (t < rAtk) {
            const float u = t / rAtk;
            eRumble = u * u * (3.0f - 2.0f * u);
        } else if (t < rAtk + rHold) {
            eRumble = 1.0f;
        } else {
            eRumble = std::exp(-(t - (rAtk + rHold)) / std::max(0.4f, s.decaySec * 0.38f));
        }
        outRumble = eRumble * s.peakAmp * (0.80f + 0.26f * s.peakAmp);

        // Layer 2: Crash & Surf — slight delay after rumble, surges sharply at crest, long exponential recession
        const float tSurf = t - s.attackSec * 0.16f;
        const float sAtk = std::max(0.25f, s.attackSec * 0.84f);
        const float sHold = s.crestSec * 0.55f;
        float eSurf = 0.0f;
        if (tSurf > 0.0f) {
            if (tSurf < sAtk) {
                const float u = tSurf / sAtk;
                eSurf = 0.26f * u + 0.74f * (u * u * u);
            } else if (tSurf < sAtk + sHold) {
                eSurf = 1.0f;
            } else {
                eSurf = std::exp(-(tSurf - (sAtk + sHold)) / std::max(0.8f, s.decaySec * 0.52f));
            }
        }
        outSurf = eSurf * s.peakAmp;

        // Layer 3: Receding Foam Fizz — lags behind crash, blooms as water spreads and soaks into sand
        const float tFizz = t - s.attackSec * 0.72f;
        const float fAtk = s.crestSec + 0.85f;
        float eFizz = 0.0f;
        if (tFizz > 0.0f) {
            if (tFizz < fAtk) {
                const float u = tFizz / fAtk;
                eFizz = u * u * (3.0f - 2.0f * u);
            } else {
                eFizz = std::exp(-(tFizz - fAtk) / std::max(1.2f, s.decaySec * 0.92f));
            }
        }
        outFizz = eFizz * s.peakAmp;
    };

    for (uint32_t f = 0; f < frameCount; ++f) {
        if (ambienceFadeGain_ < targetFade) {
            ambienceFadeGain_ = std::min(targetFade, ambienceFadeGain_ + fadeStep);
        } else if (ambienceFadeGain_ > targetFade) {
            ambienceFadeGain_ = std::max(targetFade, ambienceFadeGain_ - fadeStep);
        }
        if (ambienceFadeGain_ <= 0.0001f && !enabled) {
            break;
        }

        float ambL = 0.0f;
        float ambR = 0.0f;
        float reflInL = 0.0f;
        float reflInR = 0.0f;

        for (size_t li = 0; li < numLayers; ++li) {
            const auto& layer = env.layers[li];
            auto& bed = ambienceBedStates_[li];
            const float targetLayerGain = targetLayerGains[li];
            ambienceLayerSmoothedGains_[li] += (targetLayerGain - ambienceLayerSmoothedGains_[li]) * 0.002f;
            const float layerGain = ambienceLayerSmoothedGains_[li];

            if (layer.type == AmbienceLayerType::NoiseBed) {
                float wL = nextNoise();
                float wR = nextNoise();
                float sL = wL;
                float sR = wR;

                if (layer.noiseColor == AmbienceNoiseColor::Pink) {
                    bed.pinkL0 = 0.99765f * bed.pinkL0 + wL * 0.0990460f;
                    bed.pinkL1 = 0.96300f * bed.pinkL1 + wL * 0.2965164f;
                    bed.pinkL2 = 0.57000f * bed.pinkL2 + wL * 1.0526913f;
                    sL = (bed.pinkL0 + bed.pinkL1 + bed.pinkL2 + wL * 0.1848f) * 0.18f;

                    bed.pinkR0 = 0.99765f * bed.pinkR0 + wR * 0.0990460f;
                    bed.pinkR1 = 0.96300f * bed.pinkR1 + wR * 0.2965164f;
                    bed.pinkR2 = 0.57000f * bed.pinkR2 + wR * 1.0526913f;
                    sR = (bed.pinkR0 + bed.pinkR1 + bed.pinkR2 + wR * 0.1848f) * 0.18f;
                } else if (layer.noiseColor == AmbienceNoiseColor::Brown) {
                    bed.brownL = std::clamp((bed.brownL + wL * 0.045f) * 0.9965f, -1.0f, 1.0f);
                    bed.brownR = std::clamp((bed.brownR + wR * 0.045f) * 0.9965f, -1.0f, 1.0f);
                    sL = bed.brownL * 1.6f;
                    sR = bed.brownR * 1.6f;
                } else {
                    sL = wL * 0.45f;
                    sR = wR * 0.45f;
                }

                const bool isControlTick = ((bed.subCounter++ & 31) == 0);

                // Dual-sine organic LFO evaluated at 32-sample control rate with linear per-sample interpolation
                float lfoVal = 0.0f;
                if (layer.lfoRate > 0.001f) {
                    if (isControlTick) {
                        const float ctrlDt = 32.0f * dt;
                        bed.lfoPhase1 += kTwoPi * layer.lfoRate * ctrlDt;
                        bed.lfoPhase2 += kTwoPi * (layer.lfoRate * 1.37f) * ctrlDt;
                        if (bed.lfoPhase1 >= kTwoPi) bed.lfoPhase1 -= kTwoPi;
                        if (bed.lfoPhase2 >= kTwoPi) bed.lfoPhase2 -= kTwoPi;
                        const float targetLfo = 0.65f * std::sin(bed.lfoPhase1) + 0.35f * std::sin(bed.lfoPhase2);
                        bed.lfoStep = (targetLfo - bed.lfoVal) * (1.0f / 32.0f);
                    }
                    bed.lfoVal += bed.lfoStep;
                    lfoVal = bed.lfoVal;
                }

                if (isControlTick && layer.filterType != FoleyFilter::None) {
                    float modCutoff = std::clamp(layer.cutoff + lfoVal * layer.lfoDepth, 30.0f, sampleRate * 0.42f);
                    BiquadCoeffs c{};
                    if (layer.filterType == FoleyFilter::Highpass) c = makeHighpass(modCutoff, layer.q, sampleRate);
                    else if (layer.filterType == FoleyFilter::Bandpass) c = makeBandpass(modCutoff, layer.q, sampleRate);
                    else c = makeLowpass(modCutoff, layer.q, sampleRate);
                    bed.filterL.c = c;
                    bed.filterR.c = c;
                }

                if (layer.filterType != FoleyFilter::None) {
                    sL = bed.filterL.process(sL);
                    sR = bed.filterR.process(sR);
                }

                const float ampMod = 1.0f + lfoVal * layer.ampModDepth;
                const float bedGain = layer.gain * layerGain * ampMod;

                if (layer.spatialEnabled) {
                    if (isControlTick) {
                        const bool hasDrift = (layer.driftRateHz > 0.0001f && layer.driftArcDeg > 0.01f);
                        if (hasDrift || !bed.spatialInitialized) {
                            float curAz = layer.azimuthDeg;
                            if (hasDrift) {
                                const float ctrlDt = 32.0f * dt;
                                bed.driftPhase1 += kTwoPi * layer.driftRateHz * ctrlDt;
                                bed.driftPhase2 += kTwoPi * (layer.driftRateHz * 0.618f) * ctrlDt;
                                if (bed.driftPhase1 >= kTwoPi) bed.driftPhase1 -= kTwoPi;
                                if (bed.driftPhase2 >= kTwoPi) bed.driftPhase2 -= kTwoPi;
                                const float drift = 0.65f * std::sin(bed.driftPhase1) + 0.35f * std::sin(bed.driftPhase2);
                                curAz += drift * layer.driftArcDeg;
                            }
                            configureSpatial(bed.spatial, curAz, layer.elevationDeg, layer.distanceM, layer.reverbSend, true);
                            bed.spatialInitialized = true;
                        }
                    }
                    float spL = 0.0f;
                    float spR = 0.0f;
                    const float mono = 0.5f * (sL + sR);
                    processSpatial(bed.spatial, mono, spL, spR);

                    // Blend between localized 3D binaural point-source and diffuse stereo width
                    const float diffMix = std::clamp(layer.stereoSpread, 0.0f, 1.0f) * 0.55f;
                    const float locMix = 1.0f - diffMix;
                    const float outL = (spL * locMix + sL * diffMix * bed.spatial.distAtten) * bedGain;
                    const float outR = (spR * locMix + sR * diffMix * bed.spatial.distAtten) * bedGain;
                    ambL += outL;
                    ambR += outR;
                    if (hasEarlyRefl && bed.spatial.reverbSend > 0.001f) {
                        reflInL += outL * bed.spatial.reverbSend;
                        reflInR += outR * bed.spatial.reverbSend;
                    }
                } else {
                    ambL += sL * bedGain;
                    ambR += sR * bedGain;
                }
            } else if (layer.type == AmbienceLayerType::OceanWave) {
                auto& wave = ambienceWaveStates_[li];
                const bool isControlTick = ((wave.subCounter++ & 31) == 0);

                if (!wave.initialized) {
                    const BiquadCoeffs fizzC = makeHighpass(layer.waveFizzCutHz, 0.707f, sampleRate);
                    wave.fizzHpL.c = fizzC;
                    wave.fizzHpR.c = fizzC;
                    const float shimmHz = std::clamp(layer.waveFizzCutHz * 1.25f, 3200.0f, std::min(7200.0f, sampleRate * 0.35f));
                    const BiquadCoeffs shimmC = makeBandpass(shimmHz, 0.55f, sampleRate);
                    wave.fizzShimmL.c = shimmC;
                    wave.fizzShimmR.c = shimmC;

                    // Pre-seed slot 0 mid-swell so ambience enters naturally without a silent wait
                    auto& s0 = wave.slots[0];
                    s0.active = true;
                    s0.attackSec = layer.waveAttackSec;
                    s0.crestSec = layer.waveCrestSec;
                    s0.decaySec = layer.waveDecaySec;
                    s0.peakAmp = layer.waveAmpMin + (layer.waveAmpMax - layer.waveAmpMin) * (0.45f + 0.35f * rand01());
                    s0.stereoOffsetSec = (rand01() < 0.5f ? 1.0f : -1.0f) * layer.waveStereoDelaySec;
                    s0.ageSec = s0.attackSec * 0.50f;
                    wave.nextWaveTimerSec = layer.wavePeriodMin * (0.65f + 0.35f * rand01());
                    wave.initialized = true;
                }

                if (isControlTick) {
                    const float ctrlDt = 32.0f * dt;
                    wave.nextWaveTimerSec -= ctrlDt;
                    if (wave.nextWaveTimerSec <= 0.0f) {
                        // Pick inactive slot, or recycle the oldest slot
                        size_t slotIdx = 0;
                        if (!wave.slots[0].active) {
                            slotIdx = 0;
                        } else if (!wave.slots[1].active) {
                            slotIdx = 1;
                        } else {
                            slotIdx = (wave.slots[0].ageSec >= wave.slots[1].ageSec) ? 0 : 1;
                        }
                        auto& s = wave.slots[slotIdx];
                        s.active = true;
                        s.ageSec = 0.0f;
                        s.attackSec = layer.waveAttackSec * (0.78f + 0.44f * rand01());
                        s.crestSec = layer.waveCrestSec * (0.75f + 0.50f * rand01());
                        s.decaySec = layer.waveDecaySec * (0.80f + 0.42f * rand01());
                        const float r = rand01();
                        const float shaped = r * r * 0.35f + r * 0.65f;
                        s.peakAmp = layer.waveAmpMin + (layer.waveAmpMax - layer.waveAmpMin) * shaped;
                        const float dir = (rand01() < 0.5f) ? 1.0f : -1.0f;
                        s.stereoOffsetSec = dir * layer.waveStereoDelaySec * (0.65f + 0.60f * rand01());

                        wave.nextWaveTimerSec = layer.wavePeriodMin +
                            (layer.wavePeriodMax - layer.wavePeriodMin) * rand01();
                    }

                    auto softSum = [](float a, float b) noexcept -> float {
                        return std::min(1.22f, a + b - 0.35f * a * b);
                    };

                    float sumRumbleL = 0.0f, sumRumbleR = 0.0f;
                    float sumSurfL = 0.0f,   sumSurfR = 0.0f;
                    float sumFizzL = 0.0f,   sumFizzR = 0.0f;

                    for (auto& s : wave.slots) {
                        if (!s.active) continue;
                        s.ageSec += ctrlDt;
                        const float maxAge = s.attackSec + s.crestSec + s.decaySec * 5.2f + std::abs(s.stereoOffsetSec);
                        if (s.ageSec > maxAge) {
                            s.active = false;
                            continue;
                        }
                        const float tL = (s.stereoOffsetSec >= 0.0f) ? s.ageSec : (s.ageSec + s.stereoOffsetSec);
                        const float tR = (s.stereoOffsetSec >= 0.0f) ? (s.ageSec - s.stereoOffsetSec) : s.ageSec;
                        float rL, sfL, fzL, rR, sfR, fzR;
                        evalWaveEar(s, tL, rL, sfL, fzL);
                        evalWaveEar(s, tR, rR, sfR, fzR);
                        sumRumbleL = softSum(sumRumbleL, rL);
                        sumRumbleR = softSum(sumRumbleR, rR);
                        sumSurfL   = softSum(sumSurfL, sfL);
                        sumSurfR   = softSum(sumSurfR, sfR);
                        sumFizzL   = softSum(sumFizzL, fzL);
                        sumFizzR   = softSum(sumFizzR, fzR);
                    }

                    const float fl = layer.waveFloor;
                    const float targetRumbleL = std::clamp(fl + sumRumbleL * (1.0f - fl * 0.45f), 0.0f, 1.25f);
                    const float targetRumbleR = std::clamp(fl + sumRumbleR * (1.0f - fl * 0.45f), 0.0f, 1.25f);
                    const float targetSurfL   = std::clamp(fl * 0.85f + sumSurfL * (1.0f - fl * 0.40f), 0.0f, 1.25f);
                    const float targetSurfR   = std::clamp(fl * 0.85f + sumSurfR * (1.0f - fl * 0.40f), 0.0f, 1.25f);
                    const float targetFizzL   = std::clamp(fl * 0.15f + sumFizzL, 0.0f, 1.25f);
                    const float targetFizzR   = std::clamp(fl * 0.15f + sumFizzR, 0.0f, 1.25f);

                    constexpr float kInvCtrl = 1.0f / 32.0f;
                    wave.envRumbleStepL = (targetRumbleL - wave.envRumbleL) * kInvCtrl;
                    wave.envRumbleStepR = (targetRumbleR - wave.envRumbleR) * kInvCtrl;
                    wave.envSurfStepL   = (targetSurfL   - wave.envSurfL)   * kInvCtrl;
                    wave.envSurfStepR   = (targetSurfR   - wave.envSurfR)   * kInvCtrl;
                    wave.envFizzStepL   = (targetFizzL   - wave.envFizzL)   * kInvCtrl;
                    wave.envFizzStepR   = (targetFizzR   - wave.envFizzR)   * kInvCtrl;

                    // Tie filter cutoffs directly to each ear's envelope (opens on crest, closes on recession)
                    const float rCutL = std::clamp(
                        layer.waveRumbleCutMin + (layer.waveRumbleCutMax - layer.waveRumbleCutMin) * std::min(1.0f, targetRumbleL),
                        35.0f, 1200.0f);
                    const float rCutR = std::clamp(
                        layer.waveRumbleCutMin + (layer.waveRumbleCutMax - layer.waveRumbleCutMin) * std::min(1.0f, targetRumbleR),
                        35.0f, 1200.0f);
                    wave.rumbleLpL.c = makeLowpass(rCutL, 0.85f, sampleRate);
                    wave.rumbleLpR.c = makeLowpass(rCutR, 0.85f, sampleRate);

                    const float sNormL = std::min(1.0f, targetSurfL);
                    const float sNormR = std::min(1.0f, targetSurfR);
                    const float sCurveL = sNormL * (0.32f + 0.68f * sNormL);
                    const float sCurveR = sNormR * (0.32f + 0.68f * sNormR);
                    const float sCutL = std::clamp(
                        layer.waveSurfCutMin + (layer.waveSurfCutMax - layer.waveSurfCutMin) * sCurveL,
                        120.0f, sampleRate * 0.40f);
                    const float sCutR = std::clamp(
                        layer.waveSurfCutMin + (layer.waveSurfCutMax - layer.waveSurfCutMin) * sCurveR,
                        120.0f, sampleRate * 0.40f);
                    wave.surfLpL.c = makeLowpass(sCutL, 0.707f, sampleRate);
                    wave.surfLpR.c = makeLowpass(sCutR, 0.707f, sampleRate);
                }

                wave.envRumbleL += wave.envRumbleStepL;
                wave.envRumbleR += wave.envRumbleStepR;
                wave.envSurfL   += wave.envSurfStepL;
                wave.envSurfR   += wave.envSurfStepR;
                wave.envFizzL   += wave.envFizzStepL;
                wave.envFizzR   += wave.envFizzStepR;

                if (layerGain <= 0.001f) {
                    continue;
                }

                const float wL = nextNoise();
                const float wR = nextNoise();

                // Voice 1: Deep Body & Impact (granular impulse churn + modulated brown noise)
                wave.brownL = std::clamp((wave.brownL + wL * 0.042f) * 0.9962f, -1.0f, 1.0f);
                wave.brownR = std::clamp((wave.brownR + wR * 0.042f) * 0.9962f, -1.0f, 1.0f);
                const float churnProbL = layer.waveRumbleDensity * (0.18f + 0.82f * wave.envRumbleL) * dt;
                const float churnProbR = layer.waveRumbleDensity * (0.18f + 0.82f * wave.envRumbleR) * dt;
                const float cImpL = (rand01() < churnProbL) ? (nextNoise() * 1.90f) : 0.0f;
                const float cImpR = (rand01() < churnProbR) ? (nextNoise() * 1.90f) : 0.0f;
                wave.churnL = wave.churnL * waveChurnDecay + cImpL;
                wave.churnR = wave.churnR * waveChurnDecay + cImpR;

                const float rawRumbleL = wave.rumbleLpL.process(wave.churnL * 0.62f + wave.brownL * 1.15f);
                const float rawRumbleR = wave.rumbleLpR.process(wave.churnR * 0.62f + wave.brownR * 1.15f);
                wave.rumbleDcL += waveRumbleDcAlpha * (rawRumbleL - wave.rumbleDcL);
                wave.rumbleDcR += waveRumbleDcAlpha * (rawRumbleR - wave.rumbleDcR);
                const float vRumbleL = (rawRumbleL - wave.rumbleDcL) * wave.envRumbleL * layer.waveRumbleGain;
                const float vRumbleR = (rawRumbleR - wave.rumbleDcR) * wave.envRumbleR * layer.waveRumbleGain;

                // Voice 2: Crash & Surf (swept-filter pink noise with gentle sub-cleanup)
                wave.pinkL0 = 0.99765f * wave.pinkL0 + wL * 0.0990460f;
                wave.pinkL1 = 0.96300f * wave.pinkL1 + wL * 0.2965164f;
                wave.pinkL2 = 0.57000f * wave.pinkL2 + wL * 1.0526913f;
                const float pL = (wave.pinkL0 + wave.pinkL1 + wave.pinkL2 + wL * 0.1848f) * 0.20f;

                wave.pinkR0 = 0.99765f * wave.pinkR0 + wR * 0.0990460f;
                wave.pinkR1 = 0.96300f * wave.pinkR1 + wR * 0.2965164f;
                wave.pinkR2 = 0.57000f * wave.pinkR2 + wR * 1.0526913f;
                const float pR = (wave.pinkR0 + wave.pinkR1 + wave.pinkR2 + wR * 0.1848f) * 0.20f;

                wave.surfHpL += waveSurfHpAlpha * (pL - wave.surfHpL);
                wave.surfHpR += waveSurfHpAlpha * (pR - wave.surfHpR);
                const float vSurfL = wave.surfLpL.process(pL - wave.surfHpL) * wave.envSurfL * layer.waveSurfGain;
                const float vSurfR = wave.surfLpR.process(pR - wave.surfHpR) * wave.envSurfR * layer.waveSurfGain;

                // Voice 3: Receding Foam Fizz (high-passed sparse effervescent micro-impulses)
                const float fizzProbL = layer.waveFizzDensity * (0.06f + 0.94f * wave.envFizzL) * dt;
                const float fizzProbR = layer.waveFizzDensity * (0.06f + 0.94f * wave.envFizzR) * dt;
                const float fImpL = (rand01() < fizzProbL) ? (nextNoise() * (0.45f + 0.55f * rand01())) : 0.0f;
                const float fImpR = (rand01() < fizzProbR) ? (nextNoise() * (0.45f + 0.55f * rand01())) : 0.0f;
                wave.fizzImpL = wave.fizzImpL * waveFizzDecay + fImpL;
                wave.fizzImpR = wave.fizzImpR * waveFizzDecay + fImpR;

                const float fHpL = wave.fizzHpL.process(wave.fizzImpL);
                const float fHpR = wave.fizzHpR.process(wave.fizzImpR);
                wave.fizzAirL += waveFizzAirAlpha * (fHpL - wave.fizzAirL);
                wave.fizzAirR += waveFizzAirAlpha * (fHpR - wave.fizzAirR);

                // Blend effervescent micro-bubble pops with airy broad seafoam shimmer
                const float shimmEnvL = 0.35f * wave.envSurfL + 0.65f * wave.envFizzL;
                const float shimmEnvR = 0.35f * wave.envSurfR + 0.65f * wave.envFizzR;
                const float fShimmL = wave.fizzShimmL.process(wL * 0.26f) * shimmEnvL;
                const float fShimmR = wave.fizzShimmR.process(wR * 0.26f) * shimmEnvR;

                const float vFizzL = (wave.fizzAirL * wave.envFizzL * 0.72f + fShimmL * 0.55f) * layer.waveFizzGain;
                const float vFizzR = (wave.fizzAirR * wave.envFizzR * 0.72f + fShimmR * 0.55f) * layer.waveFizzGain;

                const float wGain = layer.gain * layerGain;
                ambL += (vRumbleL + vSurfL + vFizzL) * wGain;
                ambR += (vRumbleR + vSurfR + vFizzR) * wGain;
            } else if (layer.type == AmbienceLayerType::ClockTick) {
                // Real-system-time horological escapement tick-tock synced to wall clock
                if (layerGain <= 0.001f) {
                    continue;
                }
                if ((bed.subCounter++ & 31) == 0) {
                    const int64_t beatPeriodMs = std::max<int64_t>(
                        125, static_cast<int64_t>(std::llround(1000.0 / std::max(0.25, static_cast<double>(layer.rate)))));
                    const int64_t curMs = blockWallMs + static_cast<int64_t>(static_cast<double>(f) * static_cast<double>(dt) * 1000.0);
                    const int64_t curBeat = curMs / beatPeriodMs;
                    if (bed.lastClockBeat == 0) {
                        bed.lastClockBeat = curBeat;
                    } else if (curBeat != bed.lastClockBeat) {
                        bed.lastClockBeat = curBeat;
                        const bool isTick = ((curBeat & 1) == 0);
                        const float baseFreq = std::clamp(layer.freqMin, 400.0f, 7000.0f);
                        const float clickFreq = isTick ? baseFreq : (baseFreq * 0.84f);
                        const float clickAmp = layer.gain * layerGain * (isTick ? 1.0f : 0.86f);
                        const float az = layer.azimuthDeg + (isTick ? -1.2f : 1.2f);
                        const float el = layer.elevationDeg;
                        const float dist = std::clamp(layer.distanceM, 0.5f, 50.0f);

                        auto spawnClockGrain = [&](bool tonal, bool tine, float freq, float decayS, float qVal, float amp, float delayS = 0.0f) {
                            for (auto& g : ambienceGrains_) {
                                if (!g.active) {
                                    g.active = true;
                                    g.isChirp = false;
                                    g.tonal = tonal;
                                    g.isTine = tine;
                                    g.isMetalClick = false;
                                    g.isClockworkBird = false;
                                    g.useTineFilter = false;
                                    g.tinePhase2 = 0.0f;
                                    g.tinePhase3 = 0.0f;
                                    g.delaySec = delayS;
                                    g.ageSec = 0.0f;
                                    g.attackSec = 0.0f;
                                    g.durationSec = std::max(0.008f, decayS * 5.0f);
                                    g.decayRate = 1.0f / std::max(0.002f, decayS);
                                    g.env = 1.0f;
                                    g.envDecayMult = std::exp(-g.decayRate * dt);
                                    g.phase = 0.0f;
                                    g.freq = freq;
                                    g.freqMult = 1.0f;
                                    g.filterQ = qVal;
                                    g.subCounter = 0;
                                    g.chirpModPhase = 0.0f;
                                    g.chirpModRate = 0.0f;
                                    g.chirpModDepth = 0.0f;
                                    g.amp = amp;
                                    g.filter.reset();
                                    if (!tonal) {
                                        g.filter.c = makeBandpass(std::clamp(freq, 60.0f, sampleRate * 0.42f), qVal, sampleRate);
                                    }
                                    g.spatial.reset();
                                    configureSpatial(g.spatial, az, el, dist, layer.reverbSend, false);
                                    ++activeGrainCount;
                                    break;
                                }
                            }
                        };

                        // 0. Slightly offset, softer varied-volume pre-tick ("ka-tick / ka-tock" escapement click)
                        const float preVol = 0.30f + 0.24f * rand01();
                        const float mainDelay = 0.015f + 0.007f * rand01();
                        spawnClockGrain(false, false, clickFreq * 1.18f, 0.0028f, std::max(2.0f, layer.q * 0.85f), clickAmp * preVol, 0.0f);
                        // 1. Crisp brass/steel pallet-fork escapement click (offset 15..22ms after pre-tick)
                        spawnClockGrain(false, false, clickFreq, std::max(0.003f, layer.decaySec), std::max(1.5f, layer.q), clickAmp, mainDelay);
                        // 2. Warm wooden regulator-case resonance knock
                        spawnClockGrain(false, false, isTick ? 540.0f : 465.0f, 0.011f, 2.8f, clickAmp * 0.40f, mainDelay);
                        // 3. Real-world minute / quarter-hour / hour Westminster chimes
                        if (beatPeriodMs == 1000 && (curBeat % 60) == 0) {
                            std::time_t nowSec = static_cast<std::time_t>(curMs / 1000);
                            std::tm localTm{};
#if defined(_WIN32)
                            localtime_s(&localTm, &nowSec);
#else
                            localtime_r(&nowSec, &localTm);
#endif
                            if (localTm.tm_min == 15) {
                                bed.chimePendingCount = 2;
                                bed.chimePlayedCount = 0;
                                bed.chimeHourStrikes = 0;
                                bed.chimeTimerSec = 0.05f;
                            } else if (localTm.tm_min == 30) {
                                bed.chimePendingCount = 3;
                                bed.chimePlayedCount = 0;
                                bed.chimeHourStrikes = 0;
                                bed.chimeTimerSec = 0.05f;
                            } else if (localTm.tm_min == 45) {
                                bed.chimePendingCount = 4;
                                bed.chimePlayedCount = 0;
                                bed.chimeHourStrikes = 0;
                                bed.chimeTimerSec = 0.05f;
                            } else if (localTm.tm_min == 0) {
                                bed.chimePendingCount = 4;
                                bed.chimePlayedCount = 0;
                                int hr12 = localTm.tm_hour % 12;
                                bed.chimeHourStrikes = static_cast<uint8_t>(hr12 == 0 ? 12 : hr12);
                                bed.chimeTimerSec = 0.05f;
                            } else {
                                // Subtle single distant regulator bell whisper on regular minutes
                                spawnClockGrain(true, true, 1174.66f, 0.85f, 1.0f, clickAmp * 0.16f);
                            }
                        }
                    }

                    // Advance staggered Westminster quarter-hour / hour chime sequence
                    if (bed.chimePendingCount > 0 || bed.chimeHourStrikes > 0) {
                        const float ctrlDt = 32.0f * dt;
                        bed.chimeTimerSec -= ctrlDt;
                        if (bed.chimeTimerSec <= 0.0f) {
                            const float az = layer.azimuthDeg;
                            const float el = layer.elevationDeg + 4.0f;
                            const float dist = std::clamp(layer.distanceM + 2.5f, 0.5f, 50.0f);
                            const float chimeAmp = layer.gain * layerGain * 0.34f;

                            auto spawnChimeBell = [&](float hz, float decS, float amp) {
                                for (auto& g : ambienceGrains_) {
                                    if (!g.active) {
                                        g.active = true;
                                        g.isChirp = false;
                                        g.tonal = true;
                                        g.isTine = true;
                                        g.isMetalClick = false;
                                        g.isClockworkBird = false;
                                        g.useTineFilter = false;
                                        g.tinePhase2 = 0.0f;
                                        g.tinePhase3 = 0.0f;
                                        g.tinePhase4 = 0.0f;
                                        g.tineDetunePhase = 0.0f;
                                        g.delaySec = 0.0f;
                                        g.ageSec = 0.0f;
                                        g.attackSec = 0.0f;
                                        g.durationSec = decS * 4.5f;
                                        g.decayRate = 1.0f / std::max(0.1f, decS);
                                        g.env = 1.0f;
                                        g.envDecayMult = std::exp(-g.decayRate * dt);
                                        g.phase = 0.0f;
                                        g.freq = hz;
                                        g.freqMult = 1.0f;
                                        g.filterQ = 1.0f;
                                        g.subCounter = 0;
                                        g.chirpModPhase = 0.0f;
                                        g.chirpModRate = 0.0f;
                                        g.chirpModDepth = 0.0f;
                                        g.amp = amp;
                                        g.filter.reset();
                                        g.spatial.reset();
                                        configureSpatial(g.spatial, az, el, dist, std::max(0.45f, layer.reverbSend), false);
                                        ++activeGrainCount;
                                        break;
                                    }
                                }
                            };

                            if (bed.chimePendingCount > 0) {
                                // Westminster quarters motif: E5 - D5 - C5 - G4
                                static constexpr float kWestminster[4] = { 659.25f, 587.33f, 523.25f, 392.00f };
                                const float hz = kWestminster[bed.chimePlayedCount & 3u];
                                spawnChimeBell(hz, 1.35f, chimeAmp);
                                ++bed.chimePlayedCount;
                                --bed.chimePendingCount;
                                bed.chimeTimerSec = (bed.chimePendingCount == 0 && bed.chimeHourStrikes > 0) ? 1.15f : 0.62f;
                            } else if (bed.chimeHourStrikes > 0) {
                                // Deep warm mantle-clock hour gong (C4 + soft octave shimmer)
                                spawnChimeBell(261.63f, 1.85f, chimeAmp * 1.15f);
                                --bed.chimeHourStrikes;
                                bed.chimeTimerSec = 1.35f;
                            }
                        }
                    }
                }
            } else if (layer.type == AmbienceLayerType::MusicBox) {
                // Distant antique Victorian Swiss cylinder music box (cantilever steel tines + vintage detune + mechanical pin clicks)
                if (layerGain <= 0.001f) {
                    continue;
                }
                if ((bed.subCounter++ & 31) == 0) {
                    const float ctrlDt = 32.0f * dt;
                    bed.stepTimerSec -= ctrlDt;
                    if (bed.stepTimerSec <= 0.0f) {
                        // Gentle wind-up mainspring tension sway (antique mechanical wow/rubato)
                        bed.lfoPhase1 += 0.24f;
                        if (bed.lfoPhase1 >= kTwoPi) bed.lfoPhase1 -= kTwoPi;
                        const float springSway = 1.0f + 0.032f * std::sin(bed.lfoPhase1);
                        const float baseStep = (1.0f / std::max(0.25f, layer.rate)) * springSway;
                        bed.stepTimerSec = baseStep * (0.96f + 0.08f * rand01());

                        // 32-step crystalline Victorian music-box lullaby (C6..G7 register matching antique Swiss combs; 0 = rest)
                        static constexpr float kMotifHz[32] = {
                            1174.66f, 1760.00f, 1396.91f, 1318.51f, 1174.66f, 0.0f,     1760.00f, 1567.98f,
                            1396.91f, 1318.51f, 1046.50f, 0.0f,     1046.50f, 1567.98f, 1318.51f, 1174.66f,
                            1174.66f, 1760.00f, 2093.00f, 1760.00f, 1567.98f, 1396.91f, 1318.51f, 0.0f,
                            1046.50f, 1318.51f, 1174.66f, 0.0f,     0.0f,     0.0f,     0.0f,     0.0f
                        };
                        // Optional soft harmony tine on key downbeats (real pinned cylinder dyads)
                        static constexpr float kHarmonyHz[32] = {
                            587.33f,  0.0f,     0.0f,     0.0f,     880.00f,  0.0f,     0.0f,     0.0f,
                            698.46f,  0.0f,     0.0f,     0.0f,     523.25f,  0.0f,     0.0f,     0.0f,
                            587.33f,  0.0f,     1396.91f, 0.0f,     0.0f,     0.0f,     880.00f,  0.0f,
                            523.25f,  0.0f,     880.00f,  0.0f,     0.0f,     0.0f,     0.0f,     0.0f
                        };
                        const uint32_t stepIdx = bed.musicBoxStep & 31u;
                        const float noteHz = kMotifHz[stepIdx];
                        const float harmHz = kHarmonyHz[stepIdx];
                        bed.musicBoxStep = (bed.musicBoxStep + 1u) & 31u;

                        const float pitchScale = (layer.freqMin > 200.0f) ? (layer.freqMin / 1174.66f) : 1.0f;
                        const bool useDistantLp = (layer.filterType == FoleyFilter::Lowpass && layer.cutoff < 18000.0f);
                        const float lpCutoff = std::clamp(layer.cutoff, 250.0f, sampleRate * 0.42f);
                        const float lpQ = std::clamp(layer.q, 0.5f, 4.0f);

                        auto spawnMusicBoxTine = [&](float rawHz, float ampMul, float delayS) {
                            if (rawHz <= 1.0f) return;
                            // Deterministic per-tooth vintage detune (+-detuneCents) + subtle per-pluck drift
                            const uint32_t toothHash = (static_cast<uint32_t>(rawHz * 13.7f) * 2654435761u) >> 16;
                            const float detuneSpan = std::max(0.0f, layer.detuneCents);
                            const float cents = (static_cast<float>(toothHash & 255u) / 255.0f - 0.5f) * (2.0f * detuneSpan)
                                              + (rand01() - 0.5f) * 6.0f;
                            const float detuneMul = std::pow(2.0f, cents / 1200.0f);
                            const float freq = std::clamp(rawHz * pitchScale * detuneMul, 260.0f, 4800.0f);

                            for (auto& g : ambienceGrains_) {
                                if (!g.active) {
                                    g.active = true;
                                    g.isChirp = false;
                                    g.tonal = true;
                                    g.isTine = true;
                                    g.isMetalClick = false;
                                    g.isClockworkBird = false;
                                    g.useTineFilter = useDistantLp;
                                    g.tinePhase2 = 0.0f;
                                    g.tinePhase3 = 0.0f;
                                    g.tinePhase4 = 0.0f;
                                    g.tineDetunePhase = 0.0f;
                                    g.delaySec = delayS;
                                    g.ageSec = 0.0f;
                                    g.attackSec = 0.0f;
                                    const float dec = std::max(0.18f, layer.decaySec) * (0.90f + 0.20f * rand01());
                                    g.durationSec = dec * 4.0f;
                                    g.decayRate = 1.0f / dec;
                                    g.env = 1.0f;
                                    g.envDecayMult = std::exp(-g.decayRate * dt);
                                    g.phase = 0.0f;
                                    g.freq = freq;
                                    g.freqMult = 1.0f;
                                    g.filterQ = lpQ;
                                    g.subCounter = 0;
                                    g.chirpModPhase = 0.0f;
                                    g.chirpModRate = 0.0f;
                                    g.chirpModDepth = 0.0f;
                                    g.amp = layer.gain * layerGain * ampMul * (0.82f + 0.18f * rand01());
                                    g.filter.reset();
                                    if (useDistantLp) {
                                        g.filter.c = makeLowpass(lpCutoff, lpQ, sampleRate);
                                    }
                                    const float az = layer.azimuthDeg + (rand01() * 2.0f - 1.0f) * layer.azimuthSpreadDeg;
                                    const float el = layer.elevationDeg + (rand01() * 2.0f - 1.0f) * layer.elevationSpreadDeg;
                                    const float dist = std::clamp(layer.distanceM, 0.5f, 50.0f);
                                    g.spatial.reset();
                                    configureSpatial(g.spatial, az, el, dist, layer.reverbSend, false);
                                    ++activeGrainCount;
                                    break;
                                }
                            }
                        };

                        if (noteHz > 1.0f) {
                            spawnMusicBoxTine(noteHz, 1.0f, 0.0f);
                            if (harmHz > 1.0f) {
                                // Slight human/mechanical pin stagger (8..18ms)
                                spawnMusicBoxTine(harmHz, 0.52f, 0.008f + 0.010f * rand01());
                            }
                            // Faint mechanical brass-cylinder / governor tick accompanying the pluck
                            for (auto& g : ambienceGrains_) {
                                if (!g.active) {
                                    g.active = true;
                                    g.isChirp = false;
                                    g.tonal = false;
                                    g.isTine = false;
                                    g.isMetalClick = false;
                                    g.isClockworkBird = false;
                                    g.useTineFilter = false;
                                    g.delaySec = 0.0f;
                                    g.ageSec = 0.0f;
                                    g.attackSec = 0.0f;
                                    g.durationSec = 0.018f;
                                    g.decayRate = 1.0f / 0.0034f;
                                    g.env = 1.0f;
                                    g.envDecayMult = std::exp(-g.decayRate * dt);
                                    g.phase = 0.0f;
                                    const float rawClickHz = 3200.0f + 1600.0f * rand01();
                                    g.freq = useDistantLp ? std::min(rawClickHz, lpCutoff * 1.15f) : rawClickHz;
                                    g.freqMult = 1.0f;
                                    g.filterQ = useDistantLp ? 2.2f : 3.2f;
                                    g.subCounter = 0;
                                    g.amp = layer.gain * layerGain * (useDistantLp ? 0.085f : 0.14f);
                                    g.filter.reset();
                                    g.filter.c = makeBandpass(g.freq, g.filterQ, sampleRate);
                                    g.spatial.reset();
                                    configureSpatial(g.spatial, layer.azimuthDeg, layer.elevationDeg,
                                                     std::clamp(layer.distanceM, 0.5f, 50.0f), layer.reverbSend, false);
                                    ++activeGrainCount;
                                    break;
                                }
                            }
                        }
                    }
                }
            } else if (layer.type == AmbienceLayerType::GearTrain) {
                // Rhythmic mechanical brass running-gear / locomotive chug cadence
                if (layerGain <= 0.001f) {
                    continue;
                }
                const bool isControlTick = ((bed.subCounter++ & 31) == 0);
                if (isControlTick) {
                    const float ctrlDt = 32.0f * dt;
                    const float targetRateScale = ambienceRateScale_.load(std::memory_order_relaxed);
                    ambienceSmoothedRateScale_ += (targetRateScale - ambienceSmoothedRateScale_) * std::min(1.0f, ctrlDt * 4.0f);
                    const float rateScale = std::clamp(ambienceSmoothedRateScale_, 0.0f, 3.0f);
                    if (layer.lfoRate > 0.001f) {
                        bed.lfoPhase1 += kTwoPi * layer.lfoRate * ctrlDt * std::max(0.15f, rateScale);
                        bed.lfoPhase2 += kTwoPi * (layer.lfoRate * 0.618f) * ctrlDt * std::max(0.15f, rateScale);
                        if (bed.lfoPhase1 >= kTwoPi) bed.lfoPhase1 -= kTwoPi;
                        if (bed.lfoPhase2 >= kTwoPi) bed.lfoPhase2 -= kTwoPi;
                        const float targetLfo = 0.65f * std::sin(bed.lfoPhase1) + 0.35f * std::sin(bed.lfoPhase2);
                        bed.lfoStep = (targetLfo - bed.lfoVal) * (1.0f / 32.0f);
                    }
                    if (rateScale > 0.03f) {
                        bed.stepTimerSec -= ctrlDt * rateScale;
                    }
                    if (rateScale > 0.03f && bed.stepTimerSec <= 0.0f) {
                        // 8-step running-gear cycle: accented heavy strokes alternating with lighter return linkages
                        static constexpr float kChugAccent[8] = {1.00f, 0.48f, 0.84f, 0.42f, 0.94f, 0.46f, 0.78f, 0.54f};
                        static constexpr float kChugPitch[8]  = {0.93f, 1.14f, 0.99f, 1.18f, 0.95f, 1.15f, 1.02f, 1.09f};
                        static constexpr float kChugSwing[8]  = {1.06f, 0.94f, 1.04f, 0.96f, 1.05f, 0.95f, 1.03f, 0.97f};
                        const uint32_t stepIdx = bed.musicBoxStep & 7u;
                        bed.musicBoxStep = (bed.musicBoxStep + 1u) & 7u;

                        const float rateHz = std::clamp(layer.rate, 1.0f, 20.0f);
                        const float sway = 1.0f + 0.025f * std::sin(bed.lfoPhase1);
                        bed.stepTimerSec = (1.0f / rateHz) * kChugSwing[stepIdx] * sway * (0.96f + 0.08f * rand01());

                        bed.gearStepAccent = kChugAccent[stepIdx] * (0.88f + 0.24f * rand01());
                        bed.gearStepPitch = kChugPitch[stepIdx];
                        bed.gearChugEnv = std::min(1.35f, bed.gearChugEnv * 0.22f + bed.gearStepAccent);
                        bed.gearClackEnv = std::min(1.35f, bed.gearClackEnv * 0.14f + bed.gearStepAccent * (0.80f + 0.36f * rand01()));
                        bed.gearThumpEnv = std::min(1.25f, bed.gearThumpEnv * 0.18f + bed.gearStepAccent);
                        const float chugBase = (layer.freqMin > 60.0f && layer.freqMin < 750.0f)
                            ? layer.freqMin
                            : std::min(layer.cutoff * 0.72f, 320.0f);
                        bed.gearThumpFreq = std::clamp(chugBase * 0.46f * bed.gearStepPitch, 80.0f, 220.0f);

                        const float chugCut = std::clamp((chugBase + bed.lfoVal * layer.lfoDepth) * bed.gearStepPitch,
                                                         120.0f, sampleRate * 0.30f);
                        const float clackCut = std::clamp(chugCut * 1.95f, 320.0f, sampleRate * 0.32f);
                        bed.filterL.c = makeBandpass(chugCut, std::clamp(layer.q, 0.8f, 5.0f), sampleRate);
                        bed.filterR.c = makeBandpass(clackCut, 2.2f, sampleRate);
                        if (layer.filterType == FoleyFilter::Lowpass) {
                            const float outLpCut = std::clamp(layer.cutoff + bed.lfoVal * (layer.lfoDepth * 0.5f),
                                                              140.0f, sampleRate * 0.42f);
                            bed.gearOutLp.c = makeLowpass(outLpCut, 0.707f, sampleRate);
                        }
                    }
                    if (layer.spatialEnabled && !bed.spatialInitialized) {
                        configureSpatial(bed.spatial, layer.azimuthDeg, layer.elevationDeg,
                                         layer.distanceM, layer.reverbSend, true);
                        bed.spatialInitialized = true;
                    }
                }
                bed.lfoVal += bed.lfoStep;

                const float w = nextNoise();
                bed.pinkL0 = 0.99765f * bed.pinkL0 + w * 0.0990460f;
                bed.pinkL1 = 0.96300f * bed.pinkL1 + w * 0.2965164f;
                bed.pinkL2 = 0.57000f * bed.pinkL2 + w * 1.0526913f;
                const float pink = (bed.pinkL0 + bed.pinkL1 + bed.pinkL2 + w * 0.1848f) * 0.18f;

                // Per-sample exponential decays for chug body (~58ms), linkage clack (~17ms), and iron thump (~36ms)
                bed.gearChugEnv *= (1.0f - std::min(0.5f, dt * 17.2f));
                bed.gearClackEnv *= (1.0f - std::min(0.5f, dt * 58.0f));
                bed.gearThumpEnv *= (1.0f - std::min(0.5f, dt * 28.0f));

                bed.gearThumpPhase += kTwoPi * bed.gearThumpFreq * dt;
                if (bed.gearThumpPhase >= kTwoPi) bed.gearThumpPhase -= kTwoPi;

                const float thump = std::sin(bed.gearThumpPhase) * bed.gearThumpEnv * 0.30f;
                const float chugBody = bed.filterL.process(pink) * (0.05f + 0.95f * bed.gearChugEnv) * 1.65f;
                const float clack = bed.filterR.process(pink) * bed.gearClackEnv * 0.45f;

                float rawMono = thump + chugBody + clack;
                if (layer.filterType == FoleyFilter::Lowpass) {
                    // 3-pole steep lowpass (2-pole biquad + 1-pole cascade) to roll off high end substantially
                    rawMono = bed.gearOutLp.process(rawMono);
                    const float lp1Alpha = std::clamp(kTwoPi * std::max(140.0f, layer.cutoff * 1.25f) * dt, 0.01f, 0.85f);
                    bed.gearOutLp1 += lp1Alpha * (rawMono - bed.gearOutLp1);
                    rawMono = bed.gearOutLp1;
                }

                const float ampMod = 1.0f + bed.lfoVal * layer.ampModDepth;
                const float mono = rawMono * layer.gain * layerGain * ampMod;

                if (layer.spatialEnabled) {
                    float spL = 0.0f;
                    float spR = 0.0f;
                    processSpatial(bed.spatial, mono, spL, spR);
                    const float diffMix = std::clamp(layer.stereoSpread, 0.0f, 1.0f) * 0.35f;
                    const float locMix = 1.0f - diffMix;
                    const float outL = spL * locMix + mono * diffMix * bed.spatial.distAtten;
                    const float outR = spR * locMix + mono * diffMix * bed.spatial.distAtten;
                    ambL += outL;
                    ambR += outR;
                    if (hasEarlyRefl && bed.spatial.reverbSend > 0.001f) {
                        reflInL += outL * bed.spatial.reverbSend;
                        reflInR += outR * bed.spatial.reverbSend;
                    }
                } else {
                    ambL += mono;
                    ambR += mono;
                }
            } else if (layer.type == AmbienceLayerType::GearMesh) {
                // Dry, crisp tooth-by-tooth metallic gear-meshing ratchet chatter
                if (layerGain <= 0.001f) {
                    continue;
                }
                if ((bed.subCounter++ & 31) == 0) {
                    const float ctrlDt = 32.0f * dt;
                    const float targetRateScale = ambienceRateScale_.load(std::memory_order_relaxed);
                    ambienceSmoothedRateScale_ += (targetRateScale - ambienceSmoothedRateScale_) * std::min(1.0f, ctrlDt * 4.0f);
                    const float rateScale = std::clamp(ambienceSmoothedRateScale_, 0.0f, 3.0f);
                    if (layer.lfoRate > 0.001f) {
                        bed.lfoPhase1 += kTwoPi * layer.lfoRate * ctrlDt * std::max(0.15f, rateScale);
                        bed.lfoPhase2 += kTwoPi * (layer.lfoRate * 0.73f) * ctrlDt * std::max(0.15f, rateScale);
                        if (bed.lfoPhase1 >= kTwoPi) bed.lfoPhase1 -= kTwoPi;
                        if (bed.lfoPhase2 >= kTwoPi) bed.lfoPhase2 -= kTwoPi;
                    }
                    if (rateScale > 0.03f) {
                        bed.stepTimerSec -= ctrlDt * rateScale;
                    }
                    if (rateScale > 0.03f && bed.stepTimerSec <= 0.0f) {
                        const float toothRate = std::clamp(layer.rate, 1.0f, 40.0f);
                        bed.stepTimerSec = (1.0f / toothRate) * (0.74f + 0.52f * rand01());

                        // Wheel-eccentricity pressure modulation so teeth ebb and bite organically
                        const float ecc = 0.5f + 0.5f * (0.65f * std::sin(bed.lfoPhase1) + 0.35f * std::sin(bed.lfoPhase2));
                        const float pressure = (1.0f - layer.ampModDepth) + layer.ampModDepth * ecc;

                        auto spawnToothClick = [&](float ampScale, float freqMul, float delayS) {
                            for (auto& g : ambienceGrains_) {
                                if (!g.active) {
                                    g.active = true;
                                    g.isChirp = false;
                                    g.tonal = false;
                                    g.isTine = false;
                                    g.isMetalClick = true;
                                    g.isClockworkBird = false;
                                    g.useTineFilter = false;
                                    g.tinePhase2 = 0.0f;
                                    g.delaySec = delayS;
                                    g.ageSec = 0.0f;
                                    g.attackSec = 0.0f;
                                    const float dec = std::clamp(layer.decaySec, 0.0018f, 0.015f) * (0.75f + 0.55f * rand01());
                                    g.durationSec = dec * 4.5f;
                                    g.decayRate = 1.0f / dec;
                                    g.env = 1.0f;
                                    g.envDecayMult = std::exp(-g.decayRate * dt);
                                    g.phase = 0.0f;
                                    const float rawFreq = (layer.freqMin + (layer.freqMax - layer.freqMin) * rand01()) * freqMul;
                                    g.freq = std::clamp(rawFreq, 900.0f, sampleRate * 0.42f);
                                    g.freqMult = 1.0f;
                                    g.filterQ = std::clamp(layer.q, 1.2f, 6.0f);
                                    g.subCounter = 0;
                                    g.amp = layer.gain * layerGain * pressure * ampScale * (0.55f + 0.45f * rand01());
                                    g.filter.reset();
                                    g.filter.c = makeBandpass(g.freq, g.filterQ, sampleRate);
                                    const float azSpread = layer.hasExplicitAzSpread
                                        ? layer.azimuthSpreadDeg
                                        : (layer.stereoSpread * 40.0f);
                                    const float az = layer.azimuthDeg + (rand01() * 2.0f - 1.0f) * azSpread;
                                    const float el = layer.elevationDeg + (rand01() * 2.0f - 1.0f) * layer.elevationSpreadDeg;
                                    const float dist = std::clamp(
                                        layer.distanceM + (rand01() * 2.0f - 1.0f) * layer.distanceSpreadM,
                                        0.5f, 50.0f);
                                    g.spatial.reset();
                                    configureSpatial(g.spatial, az, el, dist, layer.reverbSend, false);
                                    ++activeGrainCount;
                                    break;
                                }
                            }
                        };

                        spawnToothClick(1.0f, 1.0f, 0.0f);
                        // Occasional micro-chatter double-tooth engagement
                        if (rand01() < 0.18f) {
                            spawnToothClick(0.58f, 1.16f, 0.010f + 0.012f * rand01());
                        }
                    }
                }
            } else if (layer.type == AmbienceLayerType::TransitPass) {
                // Overhead Elevated Monorail / Air-Tram Flyby synchronized with TransitGantry shadow gobo
                if (layerGain <= 0.001f || !transitGoboActive_.load(std::memory_order_relaxed)) {
                    bed.gearChugEnv *= 0.995f;
                    continue;
                }
                const float cyclePhase = transitCyclePhase_.load(std::memory_order_relaxed);
                const float passWindow = transitPassWindow_.load(std::memory_order_relaxed);
                // Center acoustic peak dead-on the visual shadow pass [0..passWindow] with smooth approach/recede wings
                const float passCenter = passWindow * 0.5f;
                float delta = cyclePhase - passCenter;
                if (delta > 0.5f) delta -= 1.0f;
                if (delta < -0.5f) delta += 1.0f;
                const float halfSpan = std::max(0.05f, passWindow * 1.18f);
                const float u = delta / halfSpan; // -1 (approaching left) .. 0 (overhead) .. +1 (receding right)

                const bool inPass = (std::abs(u) < 1.0f);
                const float targetEnv = inPass ? ((1.0f - u * u) * (1.0f - u * u)) : 0.0f;
                bed.gearChugEnv += (targetEnv - bed.gearChugEnv) * std::min(1.0f, dt * 16.0f);
                if (bed.gearChugEnv <= 0.0004f && !inPass) {
                    continue;
                }

                const float uClamped = std::clamp(u, -1.0f, 1.0f);
                const float doppler = 1.0f - 0.145f * std::tanh(uClamped * 2.6f);
                const bool isControlTick = ((bed.subCounter++ & 31) == 0);
                if (isControlTick) {
                    const float ctrlDt = 32.0f * dt;
                    // Smoothly sweep 3D binaural position from left (-78 deg) -> overhead (0 deg, +62 deg elev) -> right (+78 deg)
                    const float curAz = uClamped * 78.0f;
                    const float curEl = 16.0f + 46.0f * (1.0f - uClamped * uClamped);
                    const float baseDist = std::clamp(layer.distanceM, 2.0f, 16.0f);
                    const float curDist = baseDist * (1.0f + 2.4f * uClamped * uClamped);
                    configureSpatial(bed.spatial, curAz, curEl, curDist,
                                     (layer.reverbSend >= 0.0f) ? layer.reverbSend : 0.44f, true);
                    bed.spatialInitialized = true;

                    // Whoosh bandpass sweeps upward as train approaches, drops via Doppler as it recedes
                    const float whooshCut = std::clamp((layer.cutoff * 0.45f + layer.cutoff * 0.85f * bed.gearChugEnv) * doppler,
                                                       140.0f, sampleRate * 0.36f);
                    bed.filterL.c = makeBandpass(whooshCut, std::clamp(layer.q, 0.6f, 2.8f), sampleRate);
                    // Metallic rail-car coupler clack resonant filter
                    const float clackCut = std::clamp(740.0f * doppler, 260.0f, sampleRate * 0.34f);
                    bed.filterR.c = makeBandpass(clackCut, 2.6f, sampleRate);
                    // Deep viaduct iron rumble lowpass
                    bed.gearOutLp.c = makeLowpass(std::clamp(115.0f + 55.0f * bed.gearChugEnv, 70.0f, 260.0f), 0.85f, sampleRate);

                    // Rhythmic rail-car coupler clack cadence (~6.8 Hz * doppler) matching the segmented shadow cars
                    bed.stepTimerSec -= ctrlDt;
                    if (inPass && bed.stepTimerSec <= 0.0f) {
                        const float carRate = std::clamp(layer.rate, 2.5f, 16.0f) * doppler;
                        bed.stepTimerSec = (1.0f / carRate) * (0.94f + 0.12f * rand01());
                        bed.gearClackEnv = std::min(1.25f, bed.gearClackEnv * 0.2f + (0.65f + 0.35f * rand01()));
                    }
                }

                const float w = nextNoise();
                bed.pinkL0 = 0.99765f * bed.pinkL0 + w * 0.0990460f;
                bed.pinkL1 = 0.96300f * bed.pinkL1 + w * 0.2965164f;
                bed.pinkL2 = 0.57000f * bed.pinkL2 + w * 1.0526913f;
                const float pink = (bed.pinkL0 + bed.pinkL1 + bed.pinkL2 + w * 0.1848f) * 0.18f;
                bed.brownL = std::clamp((bed.brownL + w * 0.045f) * 0.9965f, -1.0f, 1.0f);

                // Electric traction motor dual-harmonic whine with smooth Doppler shift
                const float motorBase = std::clamp(layer.freqMin, 90.0f, 420.0f) * doppler;
                bed.gearThumpPhase += kTwoPi * motorBase * dt;
                if (bed.gearThumpPhase >= kTwoPi) bed.gearThumpPhase -= kTwoPi;
                bed.lfoPhase1 += kTwoPi * (motorBase * 2.006f) * dt;
                if (bed.lfoPhase1 >= kTwoPi) bed.lfoPhase1 -= kTwoPi;
                const float motorWhine = (std::sin(bed.gearThumpPhase) * 0.62f +
                                          std::sin(bed.lfoPhase1) * 0.26f +
                                          std::sin(bed.gearThumpPhase * 3.0f) * 0.09f) * 0.16f;

                bed.gearClackEnv *= (1.0f - std::min(0.5f, dt * 42.0f));
                const float rumble = bed.gearOutLp.process(bed.brownL * 1.8f) * 0.78f;
                const float whoosh = bed.filterL.process(pink) * 0.92f;
                const float clack = bed.filterR.process(pink) * bed.gearClackEnv * 0.55f;

                const float mono = (rumble + whoosh + motorWhine + clack) * bed.gearChugEnv * layer.gain * layerGain;
                float spL = 0.0f, spR = 0.0f;
                processSpatial(bed.spatial, mono, spL, spR);
                const float outL = spL * 0.86f + mono * 0.14f * bed.spatial.distAtten;
                const float outR = spR * 0.86f + mono * 0.14f * bed.spatial.distAtten;
                ambL += outL;
                ambR += outR;
                if (hasEarlyRefl && bed.spatial.reverbSend > 0.001f) {
                    reflInL += outL * bed.spatial.reverbSend;
                    reflInR += outR * bed.spatial.reverbSend;
                }
            } else if (layer.type == AmbienceLayerType::ClockworkBird) {
                // Sparse crystalline automaton / clockwork songbird phrases (pre-chirp brass valve click + FM pentatonic motifs)
                if (layerGain <= 0.001f) {
                    continue;
                }
                if ((bed.subCounter++ & 31) == 0) {
                    const float ctrlDt = 32.0f * dt;
                    if (!bed.spatialInitialized) {
                        bed.spatialInitialized = true;
                        bed.stepTimerSec = 1.2f + 2.4f * rand01();
                    }
                    bed.stepTimerSec -= ctrlDt;
                    if (bed.stepTimerSec <= 0.0f) {
                        const float birdRate = std::clamp(layer.rate, 0.04f, 2.0f);
                        bed.stepTimerSec = (1.0f / birdRate) * (0.55f + 0.90f * rand01());

                        // Pick a single 3D perch in the aviary dome for this entire bird phrase
                        const float azSpread = layer.hasExplicitAzSpread
                            ? layer.azimuthSpreadDeg
                            : (layer.stereoSpread * 95.0f);
                        const float az = layer.azimuthDeg + (rand01() * 2.0f - 1.0f) * azSpread;
                        const float el = layer.elevationDeg + (rand01() * 2.0f - 1.0f) * layer.elevationSpreadDeg;
                        const float dist = std::clamp(
                            layer.distanceM + (rand01() * 2.0f - 1.0f) * layer.distanceSpreadM,
                            0.5f, 50.0f);
                        const float pitchScale = (layer.freqMin > 200.0f) ? (layer.freqMin / 2093.0f) : 1.0f;
                        const float phraseAmp = layer.gain * layerGain * (0.78f + 0.34f * rand01());

                        // 1. Tiny mechanical brass wind-up / valve click right before the automaton bird sings
                        for (auto& g : ambienceGrains_) {
                            if (!g.active) {
                                g.active = true;
                                g.isChirp = false;
                                g.tonal = true;
                                g.isTine = false;
                                g.isMetalClick = false;
                                g.isClockworkBird = false;
                                g.useTineFilter = false;
                                g.tinePhase2 = 0.0f;
                                g.delaySec = 0.0f;
                                g.ageSec = 0.0f;
                                g.attackSec = 0.001f;
                                g.durationSec = 0.011f;
                                g.decayRate = 1.0f / 0.0026f;
                                g.env = 1.0f;
                                g.envDecayMult = std::exp(-g.decayRate * dt);
                                g.phase = 0.0f;
                                g.freq = std::clamp(4200.0f * pitchScale * (0.95f + 0.10f * rand01()), 1200.0f, sampleRate * 0.42f);
                                g.freqMult = 1.0f;
                                g.filterQ = 1.0f;
                                g.subCounter = 0;
                                g.chirpModPhase = 0.0f;
                                g.chirpModRate = 0.0f;
                                g.chirpModDepth = 0.0f;
                                g.amp = phraseAmp * 0.24f;
                                g.filter.reset();
                                g.spatial.reset();
                                configureSpatial(g.spatial, az, el, dist, layer.reverbSend, false);
                                ++activeGrainCount;
                                break;
                            }
                        }

                        // 2. Delicate pentatonic / clockwork flute motifs (2..4 staggered crystalline FM notes)
                        struct BirdMotif {
                            uint8_t count;
                            float notes[4];
                        };
                        static constexpr BirdMotif kMotifs[6] = {
                            { 3, { 2349.32f, 2793.83f, 3135.96f, 0.0f     } }, // D7-F7-G7 gentle rise
                            { 4, { 2637.02f, 2349.32f, 2093.00f, 2637.02f } }, // E7-D7-C7-E7 tiny trill
                            { 2, { 3135.96f, 3520.00f, 0.0f,     0.0f     } }, // G7-A7 quick two-note chirp
                            { 4, { 2093.00f, 2637.02f, 3135.96f, 2793.83f } }, // C7-E7-G7-F7 music-box warble
                            { 3, { 2793.83f, 3135.96f, 3520.00f, 0.0f     } }, // F7-G7-A7 airy ascending chirp
                            { 3, { 3135.96f, 2793.83f, 2349.32f, 0.0f     } }  // G7-F7-D7 soft descending sigh
                        };
                        uint32_t motifIdx = static_cast<uint32_t>(rand01() * 6.0f) % 6u;
                        if (motifIdx == (bed.musicBoxStep % 6u)) {
                            motifIdx = (motifIdx + 1u) % 6u;
                        }
                        bed.musicBoxStep = motifIdx;
                        const auto& motif = kMotifs[motifIdx];

                        const float baseDur = std::clamp(layer.decaySec, 0.035f, 0.22f);
                        float noteOffsetSec = 0.035f;
                        for (uint8_t ni = 0; ni < motif.count; ++ni) {
                            const float dur = baseDur * (0.65f + 0.65f * rand01());
                            const float f0 = std::clamp(
                                motif.notes[ni] * pitchScale * (0.97f + 0.06f * rand01()),
                                500.0f, sampleRate * 0.40f);
                            for (auto& g : ambienceGrains_) {
                                if (!g.active) {
                                    g.active = true;
                                    g.isChirp = false;
                                    g.tonal = true;
                                    g.isTine = false;
                                    g.isMetalClick = false;
                                    g.isClockworkBird = true;
                                    g.useTineFilter = false;
                                    g.tinePhase2 = 0.0f;
                                    g.delaySec = noteOffsetSec;
                                    g.ageSec = 0.0f;
                                    g.attackSec = 0.008f;
                                    g.durationSec = dur;
                                    g.decayRate = 3.2f / std::max(0.025f, dur);
                                    g.env = 1.0f;
                                    g.envDecayMult = std::exp(-g.decayRate * dt);
                                    g.phase = 0.0f;
                                    g.freq = f0;
                                    g.freqMult = 1.0f;
                                    g.filterQ = 1.0f;
                                    g.subCounter = 0;
                                    g.chirpModPhase = 0.0f;
                                    g.chirpModRate = 0.0f;
                                    g.chirpModDepth = 0.0f;
                                    g.amp = phraseAmp * (0.86f + 0.24f * rand01());
                                    g.filter.reset();
                                    g.spatial.reset();
                                    configureSpatial(g.spatial, az, el, dist, layer.reverbSend, false);
                                    ++activeGrainCount;
                                    break;
                                }
                            }
                            noteOffsetSec += dur + 0.028f + 0.035f * rand01();
                        }
                    }
                }
            } else {
                // StochasticGrains / ChirpSpawner: skip spawning when layer is muted
                if (layerGain <= 0.001f) {
                    continue;
                }
                // Check spawn every 32 samples
                if ((bed.subCounter++ & 31) == 0) {
                    float prob = layer.rate * (32.0f * dt);
                    if (rand01() < prob) {
                        for (auto& g : ambienceGrains_) {
                            if (!g.active) {
                                g.active = true;
                                g.isChirp = (layer.type == AmbienceLayerType::ChirpSpawner);
                                g.isTine = false;
                                g.isMetalClick = false;
                                g.isClockworkBird = false;
                                g.useTineFilter = false;
                                g.delaySec = 0.0f;
                                g.tonal = layer.tonal || g.isChirp;
                                g.ageSec = 0.0f;
                                g.attackSec = (!g.isChirp && layer.attackSec > 0.0005f)
                                    ? layer.attackSec * (0.75f + 0.50f * rand01())
                                    : 0.0f;
                                g.durationSec = g.isChirp
                                    ? layer.decaySec * (0.75f + 0.55f * rand01())
                                    : (g.attackSec + std::max(0.004f, layer.decaySec * (0.65f + 0.75f * rand01()) * 4.5f));
                                g.decayRate = 1.0f / std::max(0.002f, layer.decaySec * (0.75f + 0.5f * rand01()));
                                g.env = 1.0f;
                                g.envDecayMult = std::exp(-g.decayRate * dt);
                                g.phase = 0.0f;
                                g.freq = layer.freqMin + (layer.freqMax - layer.freqMin) * rand01();
                                float endFreq = std::clamp(g.freq * layer.freqSweep, 40.0f, sampleRate * 0.42f);
                                float totalSamples = std::max(1.0f, g.durationSec * sampleRate);
                                g.freqMult = std::pow(endFreq / std::max(40.0f, g.freq), 1.0f / totalSamples);
                                g.filterQ = layer.q;
                                g.subCounter = 0;
                                g.chirpModPhase = 0.0f;
                                const bool isLowNocturnalCall = g.isChirp && (g.freq < 700.0f);
                                g.chirpModRate = isLowNocturnalCall ? (3.5f + 2.5f * rand01()) : (14.0f + 16.0f * rand01());
                                g.chirpModDepth = g.isChirp ? (isLowNocturnalCall ? 0.012f : 0.14f) : 0.0f;

                                g.amp = layer.gain * layerGain * (0.55f + 0.45f * rand01());
                                g.filter.reset();
                                if (!g.tonal) {
                                    g.filter.c = makeBandpass(g.freq, layer.q, sampleRate);
                                }

                                // 3D spherical spawn position around the layer's anchor
                                const float azSpread = layer.hasExplicitAzSpread
                                    ? layer.azimuthSpreadDeg
                                    : (layer.stereoSpread * 85.0f);
                                const float az = layer.azimuthDeg + (rand01() * 2.0f - 1.0f) * azSpread;
                                const float el = layer.elevationDeg + (rand01() * 2.0f - 1.0f) * layer.elevationSpreadDeg;
                                const float dist = std::clamp(
                                    layer.distanceM + (rand01() * 2.0f - 1.0f) * layer.distanceSpreadM,
                                    0.5f, 50.0f);
                                g.spatial.reset();
                                configureSpatial(g.spatial, az, el, dist, layer.reverbSend, false);
                                ++activeGrainCount;
                                break;
                            }
                        }
                    }
                }
            }
        }

        // Render active ambient grains / chirps with 3D binaural spatialization
        if (activeGrainCount > 0) {
            for (auto& g : ambienceGrains_) {
                if (!g.active) continue;
                if (g.delaySec > 0.0f) {
                    g.delaySec -= dt;
                    continue;
                }
                g.ageSec += dt;
                if (g.ageSec >= g.durationSec) {
                    g.active = false;
                    --activeGrainCount;
                    continue;
                }
                if (g.attackSec <= 0.0005f || g.ageSec >= g.attackSec) {
                    g.env *= g.envDecayMult;
                }

                float sample = 0.0f;
                if (g.tonal) {
                    if (g.isClockworkBird) {
                        // Crystalline glassy automaton songbird: arched pitch contour + decaying 2.01x triangle FM
                        const float tNorm = std::clamp(g.ageSec / std::max(0.001f, g.durationSec), 0.0f, 1.0f);
                        const float pitchArch = (tNorm < 0.65f)
                            ? (0.94f + (1.05f - 0.94f) * (tNorm * (1.0f / 0.65f)))
                            : (1.05f + (0.98f - 1.05f) * ((tNorm - 0.65f) * (1.0f / 0.35f)));
                        const float modFreq = std::min(g.freq * 2.01f, sampleRate * 0.44f);
                        g.tinePhase2 += kTwoPi * modFreq * dt;
                        if (g.tinePhase2 >= kTwoPi) g.tinePhase2 -= kTwoPi;
                        const float tri = 4.0f * std::abs(g.tinePhase2 * (1.0f / kTwoPi) - 0.5f) - 1.0f;
                        const float fmDecay = (1.0f - tNorm) * (1.0f - tNorm);
                        const float fmHz = g.freq * 0.08f * fmDecay + 4.0f;
                        const float instFreq = std::clamp(g.freq * pitchArch + tri * fmHz, 80.0f, sampleRate * 0.44f);
                        g.phase += kTwoPi * instFreq * dt;
                        if (g.phase >= kTwoPi) g.phase -= kTwoPi;

                        const float att = std::min(1.0f, g.ageSec * (1.0f / 0.008f));
                        const float rel = (tNorm > 0.90f) ? ((1.0f - tNorm) * 10.0f) : 1.0f;
                        sample = std::sin(g.phase) * att * g.env * rel * 0.24f;
                    } else {
                    float instFreq = g.freq;
                    if (g.isChirp) {
                        g.chirpModPhase += kTwoPi * g.chirpModRate * dt;
                        instFreq *= (1.0f + g.chirpModDepth * std::sin(g.chirpModPhase));
                    }
                    g.phase += kTwoPi * instFreq * dt;
                    if (g.phase >= kTwoPi) g.phase -= kTwoPi;
                    g.freq *= g.freqMult;

                    if (g.isTine) {
                        // Subtle initial pitch deflection as brass pin releases the steel tine (+0.75% decaying in 10ms)
                        const float pitchKick = 1.0f + 0.0075f * std::exp(-g.ageSec * 110.0f);
                        const float fBase = instFreq * pitchKick;
                        // Sympathetic detuned chorus partial (~9 cents beating for antique comb shimmer)
                        g.tineDetunePhase += kTwoPi * (fBase * 1.0052f) * dt;
                        if (g.tineDetunePhase >= kTwoPi) g.tineDetunePhase -= kTwoPi;
                        // Warm wooden cavity 2nd harmonic
                        g.tinePhase2 += kTwoPi * std::min(fBase * 2.0f, sampleRate * 0.44f) * dt;
                        if (g.tinePhase2 >= kTwoPi) g.tinePhase2 -= kTwoPi;
                        // Shimmering metallic comb 2.76x overtone
                        g.tinePhase3 += kTwoPi * std::min(fBase * 2.756f, sampleRate * 0.44f) * dt;
                        if (g.tinePhase3 >= kTwoPi) g.tinePhase3 -= kTwoPi;
                        // Authentic Euler-Bernoulli cantilever steel beam 2nd bending mode (6.267x)
                        const float fMode2 = fBase * 6.267f;
                        const bool hasMode2 = (fMode2 < sampleRate * 0.45f);
                        if (hasMode2) {
                            g.tinePhase4 += kTwoPi * fMode2 * dt;
                            if (g.tinePhase4 >= kTwoPi) g.tinePhase4 -= kTwoPi;
                        }

                        const float att = std::min(1.0f, g.ageSec * (1.0f / 0.0014f));
                        const float mode2Env = hasMode2 ? std::exp(-g.ageSec * 36.0f) : 0.0f;
                        const float mode3Env = std::exp(-g.ageSec * 12.5f);
                        // Crisp brass cylinder-pin release click at onset
                        float pinClick = 0.0f;
                        if (g.ageSec < 0.0050f) {
                            const float hEnv = std::exp(-g.ageSec * (1.0f / 0.0013f));
                            pinClick = (std::sin(g.phase * 4.55f) * 0.45f + nextNoise() * 0.55f) * hEnv * 0.24f;
                        }
                        const float sig = std::sin(g.phase) * 0.56f
                                        + std::sin(g.tineDetunePhase) * 0.28f
                                        + std::sin(g.tinePhase2) * (0.14f * g.env)
                                        + std::sin(g.tinePhase3) * (0.11f * mode3Env)
                                        + (hasMode2 ? (std::sin(g.tinePhase4) * (0.15f * mode2Env)) : 0.0f)
                                        + pinClick;
                        sample = sig * att * g.env * 0.38f;
                        if (g.useTineFilter) {
                            sample = g.filter.process(sample);
                        }
                    } else {
                        float grainEnv = 1.0f;
                        if (g.isChirp) {
                            float tNorm = g.ageSec / g.durationSec;
                            if (g.chirpModDepth < 0.05f) {
                                // Soft distant owl hoot: gentle "hoo... hoooo" swell with zero harsh attack
                                const float breathD = (tNorm - 0.28f) * (1.0f / 0.075f);
                                float breathDip = 1.0f - 0.55f * std::exp(-(breathD * breathD));
                                grainEnv = std::sin(kPi * tNorm) * breathDip;
                            } else {
                                // Smooth bell/2-syllable woodland chirp envelope
                                grainEnv = std::sin(kPi * tNorm) * (0.65f + 0.35f * std::sin(kTwoPi * 2.0f * tNorm));
                            }
                        } else {
                            float att = std::min(1.0f, g.ageSec * (1.0f / 0.0025f));
                            grainEnv = att * g.env;
                        }
                        sample = std::sin(g.phase) * grainEnv * 0.35f;
                    }
                    }
                } else if (g.isMetalClick) {
                    // Dry, crisp metallic gear-tooth engagement impulse (high-frequency edge + brass tooth ping)
                    const float n = nextNoise();
                    const float body = g.filter.process(n) * g.env;
                    const float hpEdge = (n - g.tinePhase2) * 0.5f;
                    g.tinePhase2 = n;
                    const float edgeEnv = std::exp(-g.ageSec * 480.0f);
                    g.phase += kTwoPi * std::min(g.freq * 1.47f, sampleRate * 0.44f) * dt;
                    if (g.phase >= kTwoPi) g.phase -= kTwoPi;
                    const float ping = std::sin(g.phase) * edgeEnv * 0.22f;
                    sample = body * 0.95f + hpEdge * edgeEnv * 0.62f + ping;
                } else {
                    if (std::abs(g.freqMult - 1.0f) > 1e-6f) {
                        g.freq *= g.freqMult;
                        if ((g.subCounter++ & 31) == 0) {
                            g.filter.c = makeBandpass(std::clamp(g.freq, 40.0f, sampleRate * 0.42f), g.filterQ, sampleRate);
                        }
                    }
                    float grainEnv = g.env;
                    if (g.attackSec > 0.0005f && g.ageSec < g.attackSec) {
                        const float u = g.ageSec / g.attackSec;
                        grainEnv *= u * u * (3.0f - 2.0f * u);
                    }
                    sample = g.filter.process(nextNoise()) * grainEnv;
                }

                float gL = 0.0f;
                float gR = 0.0f;
                processSpatial(g.spatial, sample * g.amp, gL, gR);
                ambL += gL;
                ambR += gR;
                if (hasEarlyRefl && g.spatial.reverbSend > 0.001f) {
                    reflInL += gL * g.spatial.reverbSend;
                    reflInR += gR * g.spatial.reverbSend;
                }
            }
        }

        const float scale = ambVol * env.masterGain * ambienceFadeGain_;
        // Send spatialized ambience reflections into the unified Shared Scene Space Bus
        if (hasEarlyRefl) {
            spaceEarlySendL_[f] += reflInL * scale * 1.15f;
            spaceEarlySendR_[f] += reflInR * scale * 1.15f;
            spaceLateSendL_[f]  += reflInL * scale * 0.90f;
            spaceLateSendR_[f]  += reflInR * scale * 0.90f;
        }
        // Gentle Padé tanh soft-clip on the ambience bus prevents harsh distortion when boosting layers
        const float busL = fastTanh(ambL * scale);
        const float busR = fastTanh(ambR * scale);
        outInterleavedStereo[f * 2 + 0] = std::clamp(outInterleavedStereo[f * 2 + 0] + busL, -0.95f, 0.95f);
        outInterleavedStereo[f * 2 + 1] = std::clamp(outInterleavedStereo[f * 2 + 1] + busR, -0.95f, 0.95f);
    }
}

// ============================================================================
// Tracker / MOD Background Music Engine (libxmp-lite: .mod, .xm, .it, .s3m)
// ============================================================================

namespace {
std::vector<MusicTrackDef>& musicRegistry() {
    static std::vector<MusicTrackDef> registry = {
        MusicTrackDef{"off", "Off", "", "", "", {}}
    };
    return registry;
}

std::vector<MusicPlaylistDef>& musicPlaylistRegistry() {
    static std::vector<MusicPlaylistDef> registry;
    return registry;
}

std::string normalizeMusicId(const std::string& raw) {
    std::string id;
    id.reserve(raw.size());
    bool prevUnderscore = false;
    for (unsigned char ch : raw) {
        if (std::isalnum(ch)) {
            id.push_back(static_cast<char>(std::tolower(ch)));
            prevUnderscore = false;
        } else if (!prevUnderscore && !id.empty()) {
            id.push_back('_');
            prevUnderscore = true;
        }
    }
    while (!id.empty() && id.back() == '_') id.pop_back();
    return id.empty() ? "custom" : id;
}

std::string prettifyTrackName(const std::string& stem) {
    std::string out;
    out.reserve(stem.size());
    bool newWord = true;
    for (unsigned char ch : stem) {
        if (ch == '_' || ch == '-') {
            if (!out.empty() && out.back() != ' ') out.push_back(' ');
            newWord = true;
        } else {
            out.push_back(newWord ? static_cast<char>(std::toupper(ch)) : static_cast<char>(ch));
            newWord = (ch == ' ');
        }
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out.empty() ? "Untitled Module" : out;
}

std::string trimCString(const char* s) {
    if (!s) return {};
    std::string out(s);
    size_t start = 0;
    while (start < out.size() && std::isspace(static_cast<unsigned char>(out[start]))) ++start;
    size_t end = out.size();
    while (end > start && std::isspace(static_cast<unsigned char>(out[end - 1]))) --end;
    return out.substr(start, end - start);
}
} // namespace

bool AudioFoleyEngine::isTrackerMusicExtension(const std::string& extOrPath) {
    std::string ext = extOrPath;
    auto dotPos = ext.rfind('.');
    if (dotPos != std::string::npos) {
        ext = ext.substr(dotPos);
    }
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext == ".mod" || ext == ".xm" || ext == ".it" || ext == ".s3m";
}

const std::vector<MusicTrackDef>& AudioFoleyEngine::availableMusicTracks() {
    return musicRegistry();
}

const MusicTrackDef* AudioFoleyEngine::findMusicTrack(const std::string& trackId) {
    const auto& reg = musicRegistry();
    for (const auto& t : reg) {
        if (t.id == trackId) return &t;
    }
    return nullptr;
}

void AudioFoleyEngine::registerMusicTrack(const MusicTrackDef& def) {
    if (def.id.empty()) return;
    auto& reg = musicRegistry();
    for (auto& existing : reg) {
        if (existing.id == def.id) {
            existing = def;
            return;
        }
    }
    reg.push_back(def);
}

const std::vector<MusicPlaylistDef>& AudioFoleyEngine::availableMusicPlaylists() {
    return musicPlaylistRegistry();
}

const MusicPlaylistDef* AudioFoleyEngine::findMusicPlaylist(const std::string& playlistId) {
    const auto& reg = musicPlaylistRegistry();
    for (const auto& p : reg) {
        if (p.id == playlistId) return &p;
    }
    return nullptr;
}

void AudioFoleyEngine::registerMusicPlaylist(const MusicPlaylistDef& def) {
    if (def.id.empty()) return;
    auto& reg = musicPlaylistRegistry();
    for (auto& existing : reg) {
        if (existing.id == def.id) {
            existing = def;
            return;
        }
    }
    reg.push_back(def);
}

bool AudioFoleyEngine::applyMusicPlaylistPreset(const std::string& playlistId, bool startPlaying) {
    const MusicPlaylistDef* pl = findMusicPlaylist(playlistId);
    if (!pl || pl->tracks.empty()) return false;
    setMusicPlayMode(pl->defaultMode);
    setMusicPlaylist(pl->tracks);
    if (!startPlaying) return true;
    if (pl->defaultMode == MusicPlayMode::ShufflePlaylist && musicPlaylist_.size() > 1) {
        return nextMusicTrack();
    }
    return setMusic(musicPlaylist_[0]);
}

void AudioFoleyEngine::scanMusicTracks(const std::string& dir) {
    namespace fs = std::filesystem;
    auto& reg = musicRegistry();

    // Preserve "off" and any already-registered remote/embedded/custom entries
    std::vector<MusicTrackDef> preserved;
    preserved.push_back(MusicTrackDef{"off", "Off", "", "", "", {}});
    for (const auto& t : reg) {
        if (t.id != "off" && (!t.remoteUrl.empty() || !t.embeddedData.empty() || t.sourceLabel == "Custom" || t.sourceLabel == "Web" || t.sourceLabel == "Embedded")) {
            preserved.push_back(t);
        }
    }
    reg = std::move(preserved);

    auto scanDirectory = [&](const fs::path& searchDir, const std::string& sourceLabel) {
        std::error_code ec;
        if (!fs::exists(searchDir, ec) || !fs::is_directory(searchDir, ec)) return;

        std::vector<fs::path> found;
        for (const auto& entry : fs::directory_iterator(searchDir, ec)) {
            if (ec) break;
            if (!entry.is_regular_file(ec)) continue;
            const auto& p = entry.path();
            if (isTrackerMusicExtension(p.extension().string())) {
                found.push_back(p);
            }
        }
        std::sort(found.begin(), found.end());

        for (const auto& p : found) {
            std::string stem = p.stem().string();
            std::string id = normalizeMusicId(stem);
            if (id == "off") id = "track_off";
            // Don't overwrite an already-discovered higher-priority local track with a PySolFC duplicate
            if (findMusicTrack(id) != nullptr) continue;

            MusicTrackDef def;
            def.id = id;
            def.name = prettifyTrackName(stem);
            def.filePath = p.string();
            def.sourceLabel = sourceLabel;
            reg.push_back(std::move(def));
        }
    };

    // 1. Local SolEngine music folders (highest priority; checks cwd, ../, and ../../ for build/Release runs)
    if (!dir.empty()) {
        const std::array<fs::path, 3> prefixes = { fs::path("."), fs::path(".."), fs::path("..") / ".." };
        for (const auto& pref : prefixes) {
            fs::path base = (pref == ".") ? fs::path(dir) : (pref / dir);
            scanDirectory(base, "Local");
            scanDirectory(base / "pysol", "PySolFC");
        }
    }

    // 2. Native: automatically discover existing PySolFC / PySol music installations
#ifndef __EMSCRIPTEN__
    std::vector<fs::path> pysolDirs;
#ifdef _WIN32
    if (const char* userProfile = std::getenv("USERPROFILE")) {
        pysolDirs.push_back(fs::path(userProfile) / ".PySolFC" / "music");
    }
    if (const char* appData = std::getenv("APPDATA")) {
        pysolDirs.push_back(fs::path(appData) / "PySolFC" / "music");
    }
    pysolDirs.push_back(fs::path("C:/Program Files/PySolFC/data/music"));
    pysolDirs.push_back(fs::path("C:/Program Files (x86)/PySolFC/data/music"));
#elif defined(__APPLE__)
    if (const char* home = std::getenv("HOME")) {
        pysolDirs.push_back(fs::path(home) / ".PySolFC" / "music");
        pysolDirs.push_back(fs::path(home) / "Library" / "Application Support" / "PySolFC" / "music");
    }
    pysolDirs.push_back(fs::path("/Applications/PySolFC.app/Contents/Resources/data/music"));
#else
    if (const char* home = std::getenv("HOME")) {
        pysolDirs.push_back(fs::path(home) / ".PySolFC" / "music");
        pysolDirs.push_back(fs::path(home) / ".local" / "share" / "PySolFC" / "music");
    }
    if (const char* xdgData = std::getenv("XDG_DATA_HOME")) {
        if (*xdgData) {
            pysolDirs.push_back(fs::path(xdgData) / "PySolFC" / "music");
        }
    }
    pysolDirs.push_back(fs::path("/usr/share/PySolFC/music"));
    pysolDirs.push_back(fs::path("/usr/share/games/PySolFC/music"));
    pysolDirs.push_back(fs::path("/usr/share/games/pysol/music"));
    pysolDirs.push_back(fs::path("/usr/local/share/PySolFC/music"));
#endif
    for (const auto& pDir : pysolDirs) {
        scanDirectory(pDir, "PySolFC");
    }
#endif

    // 3. Auto-discover .eats music & playlist definitions inside /music
    if (!dir.empty()) {
        const auto eatsFiles = EatsPackageLoader::listEatsFiles(dir);
        for (const auto& ep : eatsFiles) {
            EatsLoadResult res{};
            EatsPackageLoader::loadFile(ep, res);
        }
    }
}

bool AudioFoleyEngine::loadMusicFromMemory(const void* data, size_t size, const std::string& trackId,
                                           const std::string& displayName) {
    if (!data || size == 0) return false;

    xmp_context newCtx = xmp_create_context();
    if (!newCtx) return false;

    if (xmp_load_module_from_memory(newCtx, data, static_cast<long>(size)) != 0) {
        xmp_free_context(newCtx);
        return false;
    }

    const uint32_t cachedSr = musicSampleRate_.load(std::memory_order_relaxed);
    const int sr = (cachedSr >= 8000 && cachedSr <= 96000)
        ? static_cast<int>(cachedSr) : 48000;
    if (xmp_start_player(newCtx, sr, 0) != 0) {
        xmp_release_module(newCtx);
        xmp_free_context(newCtx);
        return false;
    }

    // Warm cubic spline interpolation and gentle stereo separation
    xmp_set_player(newCtx, XMP_PLAYER_INTERP, XMP_INTERP_SPLINE);
    xmp_set_player(newCtx, XMP_PLAYER_MIX, 70);

    xmp_module_info mi{};
    xmp_get_module_info(newCtx, &mi);
    std::string embeddedTitle = (mi.mod) ? trimCString(mi.mod->name) : std::string{};

    xmp_context oldCtx = nullptr;
    {
        std::lock_guard<std::mutex> lk(musicMutex_);
        oldCtx = static_cast<xmp_context>(xmpCtx_);
        xmpCtx_ = newCtx;
        musicResetFade_.store(true, std::memory_order_release); // Gentle fade-in on track switch
        musicPlaying_.store(true, std::memory_order_release);
    }

    if (oldCtx) {
        xmp_end_player(oldCtx);
        xmp_release_module(oldCtx);
        xmp_free_context(oldCtx);
    }

    activeMusicId_ = trackId.empty() ? "custom" : trackId;
    if (!displayName.empty()) {
        activeMusicTitle_ = displayName;
    } else if (!embeddedTitle.empty()) {
        activeMusicTitle_ = embeddedTitle;
    } else {
        activeMusicTitle_ = prettifyTrackName(activeMusicId_);
    }

    return true;
}

bool AudioFoleyEngine::loadMusicFromFile(const std::string& filePath, const std::string& trackId) {
    if (filePath.empty()) return false;
    std::ifstream in(filePath, std::ios::binary | std::ios::ate);
    if (!in.is_open()) return false;
    const std::streamsize sz = in.tellg();
    if (sz <= 0 || sz > 32 * 1024 * 1024) return false; // 32 MB safety cap
    in.seekg(0, std::ios::beg);
    std::vector<uint8_t> bytes(static_cast<size_t>(sz));
    if (!in.read(reinterpret_cast<char*>(bytes.data()), sz)) return false;

    std::filesystem::path p(filePath);
    std::string resolvedId = trackId.empty() ? normalizeMusicId(p.stem().string()) : trackId;
    std::string prettyName = prettifyTrackName(p.stem().string());
    return loadMusicFromMemory(bytes.data(), bytes.size(), resolvedId, prettyName);
}

void AudioFoleyEngine::stopMusic() {
    xmp_context oldCtx = nullptr;
    {
        std::lock_guard<std::mutex> lk(musicMutex_);
        musicPlaying_.store(false, std::memory_order_release);
        oldCtx = static_cast<xmp_context>(xmpCtx_);
        xmpCtx_ = nullptr;
        musicResetFade_.store(true, std::memory_order_release);
    }
    if (oldCtx) {
        xmp_end_player(oldCtx);
        xmp_release_module(oldCtx);
        xmp_free_context(oldCtx);
    }
    activeMusicId_ = "off";
    activeMusicTitle_.clear();
}

bool AudioFoleyEngine::setMusic(const std::string& trackId) {
    if (trackId.empty() || trackId == "off") {
        stopMusic();
        return true;
    }
    if (trackId == activeMusicId_ && musicPlaying_.load(std::memory_order_relaxed)) {
        return true;
    }

    const MusicTrackDef* def = findMusicTrack(trackId);
    if (!def) {
        // Fallback: allow passing a direct file path
        std::error_code ec;
        if (std::filesystem::exists(trackId, ec)) {
            return loadMusicFromFile(trackId);
        }
        return false;
    }

    if (!def->embeddedData.empty()) {
        return loadMusicFromMemory(def->embeddedData.data(), def->embeddedData.size(), def->id, def->name);
    }

    if (!def->filePath.empty()) {
        std::error_code ec;
        if (std::filesystem::exists(def->filePath, ec)) {
            return loadMusicFromFile(def->filePath, def->id);
        }
    }

#ifdef __EMSCRIPTEN__
    if (!def->remoteUrl.empty()) {
        activeMusicId_ = def->id;
        activeMusicTitle_ = def->name;
        EM_ASM({
            if (typeof window !== 'undefined' && typeof window.solengineFetchMusic === 'function') {
                window.solengineFetchMusic(UTF8ToString($0), UTF8ToString($1), UTF8ToString($2));
            }
        }, def->id.c_str(), def->name.c_str(), def->remoteUrl.c_str());
        return true;
    }
#endif

    return false;
}

void AudioFoleyEngine::refreshMusicLoopPolicy() noexcept {
    const bool singleLoop = (musicPlayMode_ == MusicPlayMode::RepeatOne) || (musicPlaylist_.size() <= 1);
    musicSingleTrackLoop_.store(singleLoop, std::memory_order_relaxed);
}

void AudioFoleyEngine::refillMusicShuffleBag() {
    musicShuffleBag_ = musicPlaylist_;
    if (musicShuffleBag_.size() <= 1) return;

    auto nextRand = [&]() -> uint32_t {
        musicShuffleRng_ ^= musicShuffleRng_ << 13;
        musicShuffleRng_ ^= musicShuffleRng_ >> 17;
        musicShuffleRng_ ^= musicShuffleRng_ << 5;
        return musicShuffleRng_;
    };
    for (size_t i = musicShuffleBag_.size() - 1; i > 0; --i) {
        size_t j = nextRand() % (i + 1);
        std::swap(musicShuffleBag_[i], musicShuffleBag_[j]);
    }
    // Avoid immediately repeating the currently playing track at the back (pop_back order)
    if (musicShuffleBag_.size() > 1 && musicShuffleBag_.back() == activeMusicId_) {
        std::swap(musicShuffleBag_.front(), musicShuffleBag_.back());
    }
}

void AudioFoleyEngine::setMusicPlaylist(const std::vector<std::string>& trackIds) {
    musicPlaylist_.clear();
    musicPlaylist_.reserve(trackIds.size());
    for (const auto& id : trackIds) {
        if (id.empty() || id == "off") continue;
        if (std::find(musicPlaylist_.begin(), musicPlaylist_.end(), id) == musicPlaylist_.end()) {
            musicPlaylist_.push_back(id);
        }
    }
    musicShuffleBag_.clear();
    if (musicPlayMode_ == MusicPlayMode::ShufflePlaylist) {
        refillMusicShuffleBag();
    }
    refreshMusicLoopPolicy();
}

void AudioFoleyEngine::setMusicPlayMode(MusicPlayMode mode) {
    musicPlayMode_ = mode;
    if (mode == MusicPlayMode::ShufflePlaylist) {
        refillMusicShuffleBag();
    } else {
        musicShuffleBag_.clear();
    }
    refreshMusicLoopPolicy();
}

bool AudioFoleyEngine::nextMusicTrack() {
    if (musicPlaylist_.empty()) {
        // Fallback: step through discovered tracks (excluding "off")
        const auto& all = availableMusicTracks();
        std::vector<std::string> nonOff;
        for (const auto& t : all) {
            if (t.id != "off") nonOff.push_back(t.id);
        }
        if (nonOff.empty()) return false;
        size_t curIdx = nonOff.size();
        for (size_t i = 0; i < nonOff.size(); ++i) {
            if (nonOff[i] == activeMusicId_) { curIdx = i; break; }
        }
        const size_t nextIdx = (curIdx >= nonOff.size()) ? 0 : ((curIdx + 1) % nonOff.size());
        return setMusic(nonOff[nextIdx]);
    }

    if (musicPlaylist_.size() == 1) {
        const std::string target = musicPlaylist_[0];
        if (target == activeMusicId_) {
            std::lock_guard<std::mutex> lk(musicMutex_);
            if (xmpCtx_) {
                xmp_restart_module(static_cast<xmp_context>(xmpCtx_));
                musicPlaying_.store(true, std::memory_order_release);
                return true;
            }
        }
        return setMusic(target);
    }

    if (musicPlayMode_ == MusicPlayMode::ShufflePlaylist) {
        if (musicShuffleBag_.empty()) {
            refillMusicShuffleBag();
        }
        if (musicShuffleBag_.empty()) return false;
        std::string target = musicShuffleBag_.back();
        musicShuffleBag_.pop_back();
        if (target == activeMusicId_ && !musicShuffleBag_.empty()) {
            std::string alt = musicShuffleBag_.back();
            musicShuffleBag_.pop_back();
            musicShuffleBag_.insert(musicShuffleBag_.begin(), target);
            target = std::move(alt);
        }
        return setMusic(target);
    }

    // Sequential LoopPlaylist (or explicit Next in RepeatOne)
    size_t curIdx = musicPlaylist_.size();
    for (size_t i = 0; i < musicPlaylist_.size(); ++i) {
        if (musicPlaylist_[i] == activeMusicId_) { curIdx = i; break; }
    }
    const size_t nextIdx = (curIdx >= musicPlaylist_.size()) ? 0 : ((curIdx + 1) % musicPlaylist_.size());
    return setMusic(musicPlaylist_[nextIdx]);
}

bool AudioFoleyEngine::prevMusicTrack() {
    if (musicPlaylist_.empty()) {
        const auto& all = availableMusicTracks();
        std::vector<std::string> nonOff;
        for (const auto& t : all) {
            if (t.id != "off") nonOff.push_back(t.id);
        }
        if (nonOff.empty()) return false;
        size_t curIdx = 0;
        for (size_t i = 0; i < nonOff.size(); ++i) {
            if (nonOff[i] == activeMusicId_) { curIdx = i; break; }
        }
        const size_t prevIdx = (curIdx + nonOff.size() - 1) % nonOff.size();
        return setMusic(nonOff[prevIdx]);
    }

    if (musicPlaylist_.size() == 1) {
        return nextMusicTrack();
    }

    size_t curIdx = 0;
    for (size_t i = 0; i < musicPlaylist_.size(); ++i) {
        if (musicPlaylist_[i] == activeMusicId_) { curIdx = i; break; }
    }
    const size_t prevIdx = (curIdx + musicPlaylist_.size() - 1) % musicPlaylist_.size();
    return setMusic(musicPlaylist_[prevIdx]);
}

void AudioFoleyEngine::updateMusicPlayback() {
    if (musicTrackEnded_.exchange(false, std::memory_order_acq_rel)) {
        nextMusicTrack();
    }
}

void AudioFoleyEngine::mixMusic(float* outInterleavedStereo, uint32_t frameCount, float sampleRate, float musicVol) noexcept {
    if (musicResetFade_.exchange(false, std::memory_order_acquire)) {
        musicSmoothedGain_ = 0.0f;
    }
    if (!musicPlaying_.load(std::memory_order_acquire) || musicVol <= 0.0001f) {
        musicSmoothedGain_ *= 0.90f;
        if (musicSmoothedGain_ < 0.0001f) musicSmoothedGain_ = 0.0f;
        return;
    }

    std::unique_lock<std::mutex> lk(musicMutex_, std::try_to_lock);
    if (!lk.owns_lock() || !xmpCtx_) return;

    auto* ctx = static_cast<xmp_context>(xmpCtx_);
    const uint32_t srInt = (sampleRate > 8000.0f) ? static_cast<uint32_t>(sampleRate) : 48000u;
    if (srInt != musicSampleRate_.load(std::memory_order_relaxed)) {
        musicSampleRate_.store(srInt, std::memory_order_relaxed);
        xmp_end_player(ctx);
        if (xmp_start_player(ctx, static_cast<int>(srInt), 0) != 0) {
            return;
        }
        xmp_set_player(ctx, XMP_PLAYER_INTERP, XMP_INTERP_SPLINE);
        xmp_set_player(ctx, XMP_PLAYER_MIX, 70);
    }

    constexpr uint32_t kChunkFrames = 512;
    int16_t pcmBuf[kChunkFrames * 2];
    constexpr float kInvInt16 = 1.0f / 32768.0f;
    // Tracker modules can be quite hot; 0.65 headroom keeps card foley & ambience crisp on top
    const float targetGain = musicVol * 0.65f;
    const float smoothAlpha = std::min(1.0f, 30.0f / std::max(8000.0f, sampleRate));
    // loop=0 loops a single track forever; loop=1 finishes after 1 full cycle to advance playlist
    const int loopLimit = musicSingleTrackLoop_.load(std::memory_order_relaxed) ? 0 : 1;

    // Ambience-driven Composable Diegetic Music Source FX (lock-free read from active ambience bank)
    MusicSceneEffect activeFx{};
    if (ambienceEnabled_.load(std::memory_order_acquire)) {
        const uint32_t bankIdx = activeAmbienceBankIdx_.load(std::memory_order_acquire) & 1u;
        activeFx = ambienceBanks_[bankIdx].musicFx;
    }
    const float targetFxMix = activeFx.enabled ? 1.0f : 0.0f;
    const float fxMixStep = std::min(1.0f, 1.0f / std::max(1.0f, sampleRate * 0.18f));
    const float dt = 1.0f / std::max(8000.0f, sampleRate);
    const bool hasSpaceBus = (numEarlyReflTaps_ > 0 && earlyReflWetGain_ > 0.001f) || sharedFdn_.active;

    const bool useDrive = (activeFx.drive > 0.005f);
    const bool useBassShelf = (std::abs(activeFx.bassBoostDb) > 0.1f);
    const bool useWallBass = (activeFx.wallBassHz > 30.0f && activeFx.wallBassGain > 0.001f);
    const bool useLp = (activeFx.lowpassHz < 19500.0f);
    const bool useHp = (activeFx.highpassHz > 22.0f);
    const bool useSwell = (activeFx.swellRateHz > 0.0005f && useLp && activeFx.swellOpenHz > activeFx.lowpassHz + 30.0f);
    const bool useTransitDuck = (activeFx.transitDuck > 0.005f);
    const float lateSendAmt = (activeFx.lateReverbSend >= 0.0f) ? activeFx.lateReverbSend : activeFx.reverbSend;

    const float fltQ = std::clamp(activeFx.filterQ, 0.35f, 4.0f);
    const float baseLpCut = std::clamp(activeFx.lowpassHz, 180.0f, sampleRate * 0.45f);
    const float hpCut = std::clamp(activeFx.highpassHz, 20.0f, sampleRate * 0.40f);
    const float wallCut = std::clamp(activeFx.wallBassHz, 50.0f, std::min(450.0f, sampleRate * 0.25f));

    if (activeFx.enabled) {
        const bool srChanged = (std::abs(sampleRate - musicSceneDsp_.lastSampleRate) > 1.0f);
        if (!musicSceneDsp_.spatialReady || srChanged ||
            std::abs(baseLpCut - musicSceneDsp_.lastLowpassHz) > 2.0f ||
            std::abs(hpCut - musicSceneDsp_.lastHighpassHz) > 2.0f ||
            std::abs(fltQ - musicSceneDsp_.lastFilterQ) > 0.01f) {
            if (useLp) {
                const BiquadCoeffs cLp = makeLowpass(baseLpCut, fltQ, sampleRate);
                musicSceneDsp_.lpL.c = cLp;
                musicSceneDsp_.lpR.c = cLp;
                const BiquadCoeffs cLp2 = makeLowpass(baseLpCut, 0.707f, sampleRate);
                musicSceneDsp_.lp2L.c = cLp2;
                musicSceneDsp_.lp2R.c = cLp2;
                musicSceneDsp_.lastEffLowpassHz = baseLpCut;
            }
            if (useHp) {
                const BiquadCoeffs cHp = makeHighpass(hpCut, fltQ, sampleRate);
                musicSceneDsp_.hpL.c = cHp;
                musicSceneDsp_.hpR.c = cHp;
            }
            musicSceneDsp_.lastLowpassHz = baseLpCut;
            musicSceneDsp_.lastHighpassHz = hpCut;
            musicSceneDsp_.lastFilterQ = fltQ;
        }
        if (!musicSceneDsp_.spatialReady || srChanged ||
            std::abs(activeFx.bassBoostDb - musicSceneDsp_.lastBassBoostDb) > 0.05f) {
            if (useBassShelf) {
                const BiquadCoeffs cShelf = makeLowshelf(95.0f, activeFx.bassBoostDb, sampleRate);
                musicSceneDsp_.bassShelfL.c = cShelf;
                musicSceneDsp_.bassShelfR.c = cShelf;
            }
            musicSceneDsp_.lastBassBoostDb = activeFx.bassBoostDb;
        }
        if (!musicSceneDsp_.spatialReady || srChanged ||
            std::abs(activeFx.wallBassHz - musicSceneDsp_.lastWallBassHz) > 1.0f) {
            if (useWallBass) {
                // 4-pole (24 dB/oct) concrete/wall transmission lowpass with warm structural resonance
                musicSceneDsp_.wallLp1.c = makeLowpass(wallCut, 0.85f, sampleRate);
                musicSceneDsp_.wallLp2.c = makeLowpass(wallCut, 0.707f, sampleRate);
            }
            musicSceneDsp_.lastWallBassHz = activeFx.wallBassHz;
        }
        if (!musicSceneDsp_.spatialReady || srChanged ||
            std::abs(activeFx.azimuthDeg - musicSceneDsp_.lastAzimuthDeg) > 0.2f ||
            std::abs(activeFx.elevationDeg - musicSceneDsp_.lastElevationDeg) > 0.2f ||
            std::abs(activeFx.distanceM - musicSceneDsp_.lastDistanceM) > 0.05f) {
            constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
            const float azRad = activeFx.azimuthDeg * kDegToRad;
            const float elRad = activeFx.elevationDeg * kDegToRad;
            const float sinAz = std::sin(azRad);
            const float cosEl = std::cos(elRad);
            const float lat = std::clamp(sinAz * cosEl, -1.0f, 1.0f);
            const float dist = std::clamp(activeFx.distanceM, 0.8f, 40.0f);
            // Gentle distance curve so distant diegetic music stays audible and atmospheric
            const float distAtten = std::clamp(std::pow(2.5f / std::max(2.5f, dist), 0.48f), 0.34f, 1.0f);
            const float panAngle = (lat * 0.5f + 0.5f) * 1.57079632679f;
            musicSceneDsp_.spatial.gainL = std::cos(panAngle) * distAtten * 1.18f;
            musicSceneDsp_.spatial.gainR = std::sin(panAngle) * distAtten * 1.18f;
            musicSceneDsp_.spatial.distAtten = distAtten;
            // Structural wall bass attenuates much slower with distance and diffracts almost omnidirectionally
            const float wallDistAtten = std::clamp(std::pow(2.5f / std::max(2.5f, dist), 0.28f), 0.50f, 1.0f);
            const float wallPanAngle = (lat * 0.18f + 0.5f) * 1.57079632679f;
            musicSceneDsp_.wallGainL = std::cos(wallPanAngle) * wallDistAtten * 1.12f;
            musicSceneDsp_.wallGainR = std::sin(wallPanAngle) * wallDistAtten * 1.12f;

            const float itdSec = 0.00062f * std::abs(lat);
            musicSceneDsp_.spatial.itdDelaySamples = std::clamp(itdSec * sampleRate, 0.0f, static_cast<float>(kAmbItdBufferSize - 2));
            musicSceneDsp_.spatial.itdDelayRight = (lat < 0.0f);
            const float hsCut = std::clamp(14000.0f - std::abs(lat) * 10200.0f, 2200.0f, 14000.0f);
            const float hsOmega = kTwoPi * hsCut * dt;
            musicSceneDsp_.spatial.headShadowAlpha = std::clamp(hsOmega / (1.0f + hsOmega), 0.05f, 0.995f);
            const float airCut = std::clamp(18000.0f / (1.0f + std::max(0.0f, dist - 2.5f) * 0.14f), 1600.0f, 18000.0f);
            const float airOmega = kTwoPi * airCut * dt;
            musicSceneDsp_.spatial.airAlpha = std::clamp(airOmega / (1.0f + airOmega), 0.04f, 0.995f);
            musicSceneDsp_.spatial.elevTilt = std::clamp(std::sin(elRad) * 0.24f, -0.24f, 0.24f);
            musicSceneDsp_.lastAzimuthDeg = activeFx.azimuthDeg;
            musicSceneDsp_.lastElevationDeg = activeFx.elevationDeg;
            musicSceneDsp_.lastDistanceM = activeFx.distanceM;
            musicSceneDsp_.lastSampleRate = sampleRate;
            musicSceneDsp_.spatialReady = true;
        }
    }

    const float compAtkAlpha = std::min(1.0f, dt / 0.004f);
    const float compRelAlpha = std::min(1.0f, dt / 0.090f);
    const float ctrlDt = dt * 32.0f;

    uint32_t offset = 0;
    while (offset < frameCount) {
        const uint32_t chunk = std::min(kChunkFrames, frameCount - offset);
        const int byteCount = static_cast<int>(chunk * 2 * sizeof(int16_t));
        if (xmp_play_buffer(ctx, pcmBuf, byteCount, loopLimit) != 0) {
            if (loopLimit > 0) {
                musicPlaying_.store(false, std::memory_order_release);
                musicTrackEnded_.store(true, std::memory_order_release);
            }
            break;
        }
        for (uint32_t i = 0; i < chunk; ++i) {
            musicSmoothedGain_ += (targetGain - musicSmoothedGain_) * smoothAlpha;
            if (musicSceneDsp_.wetMix < targetFxMix) {
                musicSceneDsp_.wetMix = std::min(targetFxMix, musicSceneDsp_.wetMix + fxMixStep);
            } else if (musicSceneDsp_.wetMix > targetFxMix) {
                musicSceneDsp_.wetMix = std::max(targetFxMix, musicSceneDsp_.wetMix - fxMixStep);
            }

            const float dryL = static_cast<float>(pcmBuf[i * 2 + 0]) * kInvInt16 * musicSmoothedGain_;
            const float dryR = static_cast<float>(pcmBuf[i * 2 + 1]) * kInvInt16 * musicSmoothedGain_;
            float outL = dryL;
            float outR = dryR;

            if (musicSceneDsp_.wetMix > 0.0005f && musicSceneDsp_.spatialReady) {
                // Control-rate modulation update (every 32 samples): stochastic door/wind swells & transit ducking
                if ((musicSceneDsp_.ctrlCounter++ & 31u) == 0u) {
                    if (useSwell) {
                        auto rand01 = [&]() noexcept -> float {
                            return static_cast<float>(nextRng() & 0x00FFFFFFu) / 16777216.0f;
                        };
                        if (musicSceneDsp_.swellPhase == 0u) {
                            musicSceneDsp_.swellTimerSec -= ctrlDt;
                            if (musicSceneDsp_.swellTimerSec <= 0.0f) {
                                musicSceneDsp_.swellPhase = 1u;
                            }
                        } else if (musicSceneDsp_.swellPhase == 1u) {
                            musicSceneDsp_.swellEnv += ctrlDt / 0.38f;
                            if (musicSceneDsp_.swellEnv >= 1.0f) {
                                musicSceneDsp_.swellEnv = 1.0f;
                                musicSceneDsp_.swellHoldRemSec = activeFx.swellHoldSec * (0.60f + 0.85f * rand01());
                                musicSceneDsp_.swellPhase = 2u;
                            }
                        } else if (musicSceneDsp_.swellPhase == 2u) {
                            musicSceneDsp_.swellHoldRemSec -= ctrlDt;
                            if (musicSceneDsp_.swellHoldRemSec <= 0.0f) {
                                musicSceneDsp_.swellPhase = 3u;
                            }
                        } else {
                            musicSceneDsp_.swellEnv -= ctrlDt / 0.52f;
                            if (musicSceneDsp_.swellEnv <= 0.0f) {
                                musicSceneDsp_.swellEnv = 0.0f;
                                const float meanPeriod = 1.0f / std::max(0.002f, activeFx.swellRateHz);
                                musicSceneDsp_.swellTimerSec = meanPeriod * (0.55f + 0.95f * rand01());
                                musicSceneDsp_.swellPhase = 0u;
                            }
                        }
                        // Smooth log-frequency sweep between occluded lowpass and open doorway cutoff
                        const float openCut = std::clamp(activeFx.swellOpenHz, baseLpCut, sampleRate * 0.45f);
                        const float ratio = openCut / std::max(100.0f, baseLpCut);
                        const float effCut = baseLpCut * std::pow(ratio, musicSceneDsp_.swellEnv);
                        if (std::abs(effCut - musicSceneDsp_.lastEffLowpassHz) > 4.0f) {
                            const BiquadCoeffs cLp = makeLowpass(effCut, fltQ, sampleRate);
                            musicSceneDsp_.lpL.c = cLp;
                            musicSceneDsp_.lpR.c = cLp;
                            if (activeFx.steepLowpass) {
                                const BiquadCoeffs cLp2 = makeLowpass(effCut, 0.707f, sampleRate);
                                musicSceneDsp_.lp2L.c = cLp2;
                                musicSceneDsp_.lp2R.c = cLp2;
                            }
                            musicSceneDsp_.lastEffLowpassHz = effCut;
                        }
                    } else {
                        musicSceneDsp_.swellEnv = 0.0f;
                    }

                    if (useTransitDuck && transitGoboActive_.load(std::memory_order_relaxed)) {
                        const float cyclePhase = transitCyclePhase_.load(std::memory_order_relaxed);
                        const float passWindow = transitPassWindow_.load(std::memory_order_relaxed);
                        const float passCenter = passWindow * 0.5f;
                        float delta = cyclePhase - passCenter;
                        if (delta > 0.5f) delta -= 1.0f;
                        if (delta < -0.5f) delta += 1.0f;
                        const float halfSpan = std::max(0.05f, passWindow * 1.18f);
                        const float u = delta / halfSpan;
                        const float targetDuck = (std::abs(u) < 1.0f) ? ((1.0f - u * u) * (1.0f - u * u)) : 0.0f;
                        musicSceneDsp_.transitDuckEnv += (targetDuck - musicSceneDsp_.transitDuckEnv) * std::min(1.0f, ctrlDt * 14.0f);
                    } else {
                        musicSceneDsp_.transitDuckEnv *= 0.94f;
                    }
                }

                // 1. Source character (pre-wall PA compression/drive + low-shelf voicing)
                float srcL = dryL;
                float srcR = dryR;
                if (useDrive) {
                    auto softClip = [](float x) noexcept -> float {
                        const float c = std::clamp(x, -3.0f, 3.0f);
                        const float c2 = c * c;
                        return c * (27.0f + c2) / (27.0f + 9.0f * c2);
                    };
                    const float peak = std::max(std::abs(srcL), std::abs(srcR));
                    const float a = (peak > musicSceneDsp_.compEnv) ? compAtkAlpha : compRelAlpha;
                    musicSceneDsp_.compEnv += (peak - musicSceneDsp_.compEnv) * a;
                    const float compGain = (1.0f + activeFx.drive * 0.95f) / (1.0f + musicSceneDsp_.compEnv * activeFx.drive * 3.8f);
                    const float satDrive = 1.0f + activeFx.drive * 1.35f;
                    const float invSat = 1.0f / std::max(1.0f, satDrive * 0.78f);
                    srcL = softClip(srcL * compGain * satDrive) * invSat;
                    srcR = softClip(srcR * compGain * satDrive) * invSat;
                }
                if (useBassShelf) {
                    srcL = musicSceneDsp_.bassShelfL.process(srcL);
                    srcR = musicSceneDsp_.bassShelfR.process(srcR);
                }

                // 2A. Structural wall-bleed path (4-pole mono sub-bass transmission through walls/concrete)
                float wallL = 0.0f;
                float wallR = 0.0f;
                if (useWallBass) {
                    const float monoIn = 0.5f * (srcL + srcR);
                    const float wallSub = musicSceneDsp_.wallLp2.process(musicSceneDsp_.wallLp1.process(monoIn)) * activeFx.wallBassGain;
                    wallL = wallSub * musicSceneDsp_.wallGainL;
                    wallR = wallSub * musicSceneDsp_.wallGainR;
                }

                // 2B. Airborne / doorway spill path (Mid/Side narrowing + HP/LP occlusion + swell/duck)
                const float mid = 0.5f * (srcL + srcR);
                const float side = 0.5f * (srcL - srcR) * activeFx.stereoWidth;
                float fxL = mid + side;
                float fxR = mid - side;
                if (useHp) {
                    fxL = musicSceneDsp_.hpL.process(fxL);
                    fxR = musicSceneDsp_.hpR.process(fxR);
                }
                if (useLp) {
                    fxL = musicSceneDsp_.lpL.process(fxL);
                    fxR = musicSceneDsp_.lpR.process(fxR);
                    if (activeFx.steepLowpass) {
                        fxL = musicSceneDsp_.lp2L.process(fxL);
                        fxR = musicSceneDsp_.lp2R.process(fxR);
                    }
                }
                const float airMod = (1.0f + musicSceneDsp_.swellEnv * activeFx.swellGainBoost) *
                                     (1.0f - activeFx.transitDuck * musicSceneDsp_.transitDuckEnv);
                fxL *= airMod;
                fxR *= airMod;

                // 3. 3D binaural placement on airborne path (ITD + head-shadow LP + elevation + distance)
                auto& sp = musicSceneDsp_.spatial;
                const float mono = 0.5f * (fxL + fxR);
                const float sideFilt = 0.5f * (fxL - fxR);
                float s = mono;
                if (std::abs(sp.elevTilt) > 0.01f) {
                    s = mono + sp.elevTilt * (mono - sp.prevSample);
                }
                sp.prevSample = mono;
                if (sp.airAlpha < 0.995f) {
                    sp.airLp += sp.airAlpha * (s - sp.airLp);
                    s = sp.airLp;
                }
                sp.itdBuf[sp.itdWriteIdx] = s;
                float farSample = s;
                if (sp.itdDelaySamples > 0.05f) {
                    const uint8_t dInt = static_cast<uint8_t>(sp.itdDelaySamples);
                    const float frac = sp.itdDelaySamples - static_cast<float>(dInt);
                    const uint8_t idx0 = static_cast<uint8_t>((sp.itdWriteIdx + kAmbItdBufferSize - dInt) & (kAmbItdBufferSize - 1));
                    const uint8_t idx1 = static_cast<uint8_t>((idx0 + kAmbItdBufferSize - 1) & (kAmbItdBufferSize - 1));
                    farSample = sp.itdBuf[idx0] + frac * (sp.itdBuf[idx1] - sp.itdBuf[idx0]);
                }
                sp.itdWriteIdx = static_cast<uint8_t>((sp.itdWriteIdx + 1) & (kAmbItdBufferSize - 1));
                if (sp.headShadowAlpha < 0.995f) {
                    sp.headShadowLp += sp.headShadowAlpha * (farSample - sp.headShadowLp);
                    farSample = sp.headShadowLp;
                }
                const float airLocL = (sp.itdDelayRight ? (s * sp.gainL) : (farSample * sp.gainL)) + sideFilt * sp.distAtten;
                const float airLocR = (sp.itdDelayRight ? (farSample * sp.gainR) : (s * sp.gainR)) - sideFilt * sp.distAtten;

                const float locL = (airLocL + wallL) * activeFx.gainScale;
                const float locR = (airLocR + wallR) * activeFx.gainScale;
                const float wm = musicSceneDsp_.wetMix;

                // 4. Send to unified Shared Scene Space Bus (early reflections + FDN late tail)
                const uint32_t frameIdx = offset + i;
                if (hasSpaceBus && frameIdx < kSpaceChunkFrames) {
                    if (activeFx.reverbSend > 0.001f) {
                        const float erScale = activeFx.gainScale * activeFx.reverbSend * wm;
                        spaceEarlySendL_[frameIdx] += airLocL * erScale;
                        spaceEarlySendR_[frameIdx] += airLocR * erScale;
                    }
                    if (lateSendAmt > 0.001f) {
                        const float lateScale = activeFx.gainScale * lateSendAmt * wm;
                        spaceLateSendL_[frameIdx] += (airLocL + wallL * 0.35f) * lateScale;
                        spaceLateSendR_[frameIdx] += (airLocR + wallR * 0.35f) * lateScale;
                    }
                }

                outL = dryL * (1.0f - wm) + locL * wm;
                outR = dryR * (1.0f - wm) + locR * wm;
            }

            const uint32_t outIdx = (offset + i) * 2;
            outInterleavedStereo[outIdx + 0] = std::clamp(outInterleavedStereo[outIdx + 0] + outL, -0.96f, 0.96f);
            outInterleavedStereo[outIdx + 1] = std::clamp(outInterleavedStereo[outIdx + 1] + outR, -0.96f, 0.96f);
        }
        offset += chunk;
    }
}

} // namespace solengine

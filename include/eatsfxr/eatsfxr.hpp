#pragma once

/**
 * EatSfxr — Single-Header Zero-Dependency Retro Procedural Sound Synthesizer (C++20)
 *
 * Inspired by Tomas Pettersson's classic sfxr / jsfxr synthesis model.
 * Designed to be embedded directly in real-time game audio mixers (such as SolEngine's
 * AudioFoleyEngine) and shared 1:1 with the standalone EatSfxr studio app.
 *
 * Features:
 *   - 5 waveforms: Square (with PWM duty sweep), Sawtooth, Sine, White Noise, Triangle
 *   - ADSR envelope (attack, sustain, punch, decay)
 *   - Pitch slide + delta slide, arpeggio step, vibrato, repeat speed
 *   - Resonant 1-pole LP/HP filters + phaser delay line
 *   - Real-time sample-by-sample Voice AND offline renderPcm() for WAV export
 *   - Compact key=value serialization for EatScript / JSON embedding
 */

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace eatsfxr {

enum class WaveType : uint8_t {
    Square   = 0,
    Sawtooth = 1,
    Sine     = 2,
    Noise    = 3,
    Triangle = 4
};

enum class PresetCategory : uint8_t {
    PickupCoin = 0,
    LaserShoot = 1,
    Explosion  = 2,
    Powerup    = 3,
    HitHurt    = 4,
    Jump       = 5,
    BlipSelect = 6,
    Slash      = 7,
    Heal       = 8
};

struct Params {
    WaveType wave{WaveType::Square};

    // Envelope (0..1)
    float attack{0.0f};
    float sustain{0.18f};
    float punch{0.25f};
    float decay{0.28f};

    // Pitch
    float baseFreq{0.35f};       // 0..1
    float freqLimit{0.0f};       // 0..1
    float freqSlide{0.0f};       // -1..1
    float freqDeltaSlide{0.0f};  // -1..1

    // Square duty cycle
    float duty{0.5f};            // 0..1
    float dutySweep{0.0f};       // -1..1

    // Vibrato
    float vibratoDepth{0.0f};    // 0..1
    float vibratoSpeed{0.0f};    // 0..1

    // Arpeggio / pitch change
    float arpMod{0.0f};          // -1..1
    float arpSpeed{0.0f};        // 0..1

    // Repeat
    float repeatSpeed{0.0f};     // 0..1

    // Phaser
    float phaserOffset{0.0f};    // -1..1
    float phaserSweep{0.0f};     // -1..1

    // Filters
    float lpCutoff{1.0f};        // 0..1
    float lpSweep{0.0f};         // -1..1
    float lpResonance{0.0f};     // 0..1
    float hpCutoff{0.0f};        // 0..1
    float hpSweep{0.0f};         // -1..1

    // Output gain
    float volume{0.50f};         // 0..1
};

inline const char* waveTypeToString(WaveType w) noexcept {
    switch (w) {
        case WaveType::Square:   return "square";
        case WaveType::Sawtooth: return "saw";
        case WaveType::Sine:     return "sine";
        case WaveType::Noise:    return "noise";
        case WaveType::Triangle: return "triangle";
    }
    return "square";
}

inline WaveType waveTypeFromString(std::string_view s) noexcept {
    std::string lower(s);
    for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (lower == "saw" || lower == "sawtooth" || lower == "1") return WaveType::Sawtooth;
    if (lower == "sine" || lower == "sin" || lower == "2")     return WaveType::Sine;
    if (lower == "noise" || lower == "3")                      return WaveType::Noise;
    if (lower == "triangle" || lower == "tri" || lower == "4") return WaveType::Triangle;
    return WaveType::Square;
}

inline std::string toKeyValueString(const Params& p) {
    std::ostringstream oss;
    oss << "wave=" << waveTypeToString(p.wave)
        << ";attack=" << p.attack
        << ";sustain=" << p.sustain
        << ";punch=" << p.punch
        << ";decay=" << p.decay
        << ";freq=" << p.baseFreq
        << ";limit=" << p.freqLimit
        << ";slide=" << p.freqSlide
        << ";dslide=" << p.freqDeltaSlide
        << ";duty=" << p.duty
        << ";dsweep=" << p.dutySweep
        << ";vib=" << p.vibratoDepth
        << ";vspeed=" << p.vibratoSpeed
        << ";arp=" << p.arpMod
        << ";aspeed=" << p.arpSpeed
        << ";repeat=" << p.repeatSpeed
        << ";phaser=" << p.phaserOffset
        << ";psweep=" << p.phaserSweep
        << ";lpf=" << p.lpCutoff
        << ";lsweep=" << p.lpSweep
        << ";lres=" << p.lpResonance
        << ";hpf=" << p.hpCutoff
        << ";hsweep=" << p.hpSweep
        << ";vol=" << p.volume;
    return oss.str();
}

inline Params fromKeyValueString(std::string_view str) {
    Params p{};
    size_t pos = 0;
    while (pos < str.size()) {
        size_t semi = str.find(';', pos);
        if (semi == std::string_view::npos) semi = str.size();
        std::string_view token = str.substr(pos, semi - pos);
        size_t eq = token.find('=');
        if (eq != std::string_view::npos) {
            std::string key(token.substr(0, eq));
            std::string val(token.substr(eq + 1));
            for (char& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            const float fval = std::strtof(val.c_str(), nullptr);
            if (key == "wave" || key == "wave_type")        p.wave = waveTypeFromString(val);
            else if (key == "attack" || key == "env_attack") p.attack = std::clamp(fval, 0.0f, 1.0f);
            else if (key == "sustain" || key == "env_sustain") p.sustain = std::clamp(fval, 0.0f, 1.0f);
            else if (key == "punch" || key == "env_punch")  p.punch = std::clamp(fval, 0.0f, 1.0f);
            else if (key == "decay" || key == "env_decay")  p.decay = std::clamp(fval, 0.0f, 1.0f);
            else if (key == "freq" || key == "base_freq")   p.baseFreq = std::clamp(fval, 0.0f, 1.0f);
            else if (key == "limit" || key == "freq_limit") p.freqLimit = std::clamp(fval, 0.0f, 1.0f);
            else if (key == "slide" || key == "freq_slide") p.freqSlide = std::clamp(fval, -1.0f, 1.0f);
            else if (key == "dslide" || key == "freq_delta_slide") p.freqDeltaSlide = std::clamp(fval, -1.0f, 1.0f);
            else if (key == "duty")                         p.duty = std::clamp(fval, 0.0f, 1.0f);
            else if (key == "dsweep" || key == "duty_sweep") p.dutySweep = std::clamp(fval, -1.0f, 1.0f);
            else if (key == "vib" || key == "vib_depth")    p.vibratoDepth = std::clamp(fval, 0.0f, 1.0f);
            else if (key == "vspeed" || key == "vib_speed") p.vibratoSpeed = std::clamp(fval, 0.0f, 1.0f);
            else if (key == "arp" || key == "arp_mod")      p.arpMod = std::clamp(fval, -1.0f, 1.0f);
            else if (key == "aspeed" || key == "arp_speed") p.arpSpeed = std::clamp(fval, 0.0f, 1.0f);
            else if (key == "repeat" || key == "repeat_speed") p.repeatSpeed = std::clamp(fval, 0.0f, 1.0f);
            else if (key == "phaser" || key == "pha_offset") p.phaserOffset = std::clamp(fval, -1.0f, 1.0f);
            else if (key == "psweep" || key == "pha_sweep") p.phaserSweep = std::clamp(fval, -1.0f, 1.0f);
            else if (key == "lpf" || key == "lpf_freq")     p.lpCutoff = std::clamp(fval, 0.0f, 1.0f);
            else if (key == "lsweep" || key == "lpf_ramp")  p.lpSweep = std::clamp(fval, -1.0f, 1.0f);
            else if (key == "lres" || key == "lpf_resonance") p.lpResonance = std::clamp(fval, 0.0f, 1.0f);
            else if (key == "hpf" || key == "hpf_freq")     p.hpCutoff = std::clamp(fval, 0.0f, 1.0f);
            else if (key == "hsweep" || key == "hpf_ramp")  p.hpSweep = std::clamp(fval, -1.0f, 1.0f);
            else if (key == "vol" || key == "volume")       p.volume = std::clamp(fval, 0.0f, 1.0f);
        }
        pos = semi + 1;
    }
    return p;
}

class Voice {
public:
    void start(const Params& params, float sampleRate = 44100.0f,
               float pitchScale = 1.0f, float volumeScale = 1.0f, uint32_t seed = 0x5F3759DFu) noexcept {
        params_ = params;
        sampleRate_ = std::max(8000.0f, sampleRate);
        pitchScale_ = std::clamp(pitchScale, 0.25f, 4.0f);
        volumeScale_ = std::clamp(volumeScale, 0.0f, 2.0f);
        rng_ = (seed == 0u) ? 0x5F3759DFu : seed;
        active_ = true;

        resetWaveState(false);

        const float srScale = sampleRate_ / 44100.0f;
        envStage_ = 0;
        envTime_ = 0;
        envLen_[0] = static_cast<int>(params_.attack * params_.attack * 100000.0f * srScale);
        envLen_[1] = static_cast<int>(params_.sustain * params_.sustain * 100000.0f * srScale);
        envLen_[2] = static_cast<int>(params_.decay * params_.decay * 100000.0f * srScale);
        if (envLen_[0] + envLen_[1] + envLen_[2] < 64) {
            envLen_[2] = static_cast<int>(1200.0f * srScale);
        }

        fphase_ = std::pow(params_.phaserOffset, 2.0f) * 1020.0f;
        if (params_.phaserOffset < 0.0f) fphase_ = -fphase_;
        fdphase_ = std::pow(params_.phaserSweep, 2.0f) * 1.0f;
        if (params_.phaserSweep < 0.0f) fdphase_ = -fdphase_;
        iphase_ = std::abs(static_cast<int>(fphase_));
        ipp_ = 0;
        phaserBuf_.fill(0.0f);

        for (float& n : noiseBuf_) {
            n = nextRandSigned();
        }

        repTime_ = 0;
        repLimit_ = (params_.repeatSpeed == 0.0f)
            ? 0
            : static_cast<int>((std::pow(1.0f - params_.repeatSpeed, 2.0f) * 20000.0f + 32.0f) * srScale);

        fltp_ = 0.0f;
        fltdp_ = 0.0f;
        fltw_ = std::pow(params_.lpCutoff, 3.0f) * 0.1f;
        fltwD_ = 1.0f + params_.lpSweep * 0.0001f;
        fltdmp_ = 5.0f / (1.0f + std::pow(params_.lpResonance, 2.0f) * 20.0f) * (0.01f + fltw_);
        if (fltdmp_ > 0.8f) fltdmp_ = 0.8f;
        fltphp_ = 0.0f;
        flthp_ = std::pow(params_.hpCutoff, 2.0f) * 0.1f;
        flthpD_ = 1.0f + params_.hpSweep * 0.0003f;
    }

    [[nodiscard]] bool isActive() const noexcept { return active_; }

    float nextSample() noexcept {
        if (!active_) return 0.0f;

        if (repLimit_ != 0 && ++repTime_ >= repLimit_) {
            repTime_ = 0;
            resetWaveState(true);
        }

        if (arpLimit_ != 0 && ++arpTime_ >= arpLimit_) {
            arpLimit_ = 0;
            fperiod_ *= arpMod_;
        }

        fslide_ += fdslide_;
        fperiod_ *= fslide_;
        if (fperiod_ > fmaxperiod_) {
            fperiod_ = fmaxperiod_;
            if (params_.freqLimit > 0.0f) {
                active_ = false;
                return 0.0f;
            }
        }

        float rfperiod = static_cast<float>(fperiod_);
        if (vibAmp_ > 0.0f) {
            vibPhase_ += vibSpeed_;
            rfperiod = static_cast<float>(fperiod_) * (1.0f + std::sin(vibPhase_) * vibAmp_);
        }
        period_ = static_cast<int>(rfperiod);
        if (period_ < 8) period_ = 8;

        squareDuty_ = std::clamp(squareDuty_ + squareSlide_, 0.0f, 0.5f);

        // Envelope progression
        ++envTime_;
        while (envStage_ < 3 && envTime_ > envLen_[envStage_]) {
            envTime_ = 0;
            ++envStage_;
        }
        if (envStage_ >= 3) {
            active_ = false;
            return 0.0f;
        }

        float envVol = 0.0f;
        if (envStage_ == 0) {
            envVol = (envLen_[0] > 0) ? (static_cast<float>(envTime_) / static_cast<float>(envLen_[0])) : 1.0f;
        } else if (envStage_ == 1) {
            const float u = (envLen_[1] > 0) ? (static_cast<float>(envTime_) / static_cast<float>(envLen_[1])) : 1.0f;
            envVol = 1.0f + std::pow(1.0f - u, 1.0f) * 2.0f * params_.punch;
        } else {
            envVol = (envLen_[2] > 0) ? (1.0f - static_cast<float>(envTime_) / static_cast<float>(envLen_[2])) : 0.0f;
        }

        // Phaser step
        fphase_ += fdphase_;
        iphase_ = std::clamp(std::abs(static_cast<int>(fphase_)), 0, 1023);

        if (flthpD_ != 0.0f) {
            flthp_ = std::clamp(flthp_ * flthpD_, 0.00001f, 0.1f);
        }

        // 4x oversampling for smooth aliasing-free retro waveforms
        float ssample = 0.0f;
        constexpr int kOversample = 4;
        for (int si = 0; si < kOversample; ++si) {
            float sample = 0.0f;
            phase_ += 2;
            if (phase_ >= period_) {
                phase_ %= period_;
                if (params_.wave == WaveType::Noise) {
                    for (float& n : noiseBuf_) {
                        n = nextRandSigned();
                    }
                }
            }
            const float fp = static_cast<float>(phase_) / static_cast<float>(period_);
            switch (params_.wave) {
                case WaveType::Square:
                    sample = (fp < squareDuty_) ? 0.5f : -0.5f;
                    break;
                case WaveType::Sawtooth:
                    sample = 1.0f - fp * 2.0f;
                    break;
                case WaveType::Sine:
                    sample = std::sin(fp * 6.28318530718f);
                    break;
                case WaveType::Noise:
                    sample = noiseBuf_[static_cast<size_t>((phase_ * 32) / period_) & 31u];
                    break;
                case WaveType::Triangle:
                    sample = (fp < 0.25f) ? (fp * 4.0f)
                           : ((fp < 0.75f) ? (2.0f - fp * 4.0f)
                                           : (fp * 4.0f - 4.0f));
                    break;
            }

            // Resonant LP / HP filter
            const float pp = fltp_;
            fltw_ = std::clamp(fltw_ * fltwD_, 0.0f, 0.1f);
            if (params_.lpCutoff < 0.999f) {
                fltdp_ += (sample - fltp_) * fltw_;
                fltdp_ -= fltdp_ * fltdmp_;
            } else {
                fltp_ = sample;
                fltdp_ = 0.0f;
            }
            fltp_ += fltdp_;

            fltphp_ += fltp_ - pp;
            fltphp_ -= fltphp_ * flthp_;
            sample = fltphp_;

            // Phaser
            phaserBuf_[static_cast<size_t>(ipp_ & 1023)] = sample;
            sample += phaserBuf_[static_cast<size_t>((ipp_ - iphase_ + 1024) & 1023)];
            ipp_ = (ipp_ + 1) & 1023;

            ssample += sample * envVol;
        }

        ssample = (ssample / static_cast<float>(kOversample)) * params_.volume * volumeScale_ * 0.72f;
        return std::clamp(ssample, -1.0f, 1.0f);
    }

private:
    float nextRandSigned() noexcept {
        rng_ ^= rng_ << 13;
        rng_ ^= rng_ >> 17;
        rng_ ^= rng_ << 5;
        return (static_cast<float>(rng_ & 0xFFFFu) / 32767.5f) - 1.0f;
    }

    void resetWaveState(bool isRepeat) noexcept {
        const float srScale = sampleRate_ / 44100.0f;
        const float effFreq = std::clamp(params_.baseFreq, 0.02f, 1.0f);
        fperiod_ = (100.0 / (static_cast<double>(effFreq) * static_cast<double>(effFreq) + 0.001)) * static_cast<double>(srScale) / static_cast<double>(pitchScale_);
        period_ = std::max(8, static_cast<int>(fperiod_));
        fmaxperiod_ = (100.0 / (static_cast<double>(params_.freqLimit) * static_cast<double>(params_.freqLimit) + 0.001)) * static_cast<double>(srScale);
        fslide_ = 1.0 - std::pow(static_cast<double>(params_.freqSlide), 3.0) * 0.01 / static_cast<double>(srScale);
        fdslide_ = -std::pow(static_cast<double>(params_.freqDeltaSlide), 3.0) * 0.000001 / static_cast<double>(srScale);
        squareDuty_ = 0.5f - params_.duty * 0.5f;
        squareSlide_ = -params_.dutySweep * 0.00005f / srScale;
        if (params_.arpMod >= 0.0f) {
            arpMod_ = 1.0 - std::pow(static_cast<double>(params_.arpMod), 2.0) * 0.9;
        } else {
            arpMod_ = 1.0 + std::pow(static_cast<double>(params_.arpMod), 2.0) * 10.0;
        }
        arpTime_ = 0;
        arpLimit_ = (params_.arpSpeed >= 0.999f)
            ? 0
            : static_cast<int>((std::pow(1.0f - params_.arpSpeed, 2.0f) * 20000.0f + 32.0f) * srScale);
        if (!isRepeat) {
            phase_ = 0;
            vibPhase_ = 0.0f;
            vibSpeed_ = std::pow(params_.vibratoSpeed, 2.0f) * 0.01f / srScale;
            vibAmp_ = params_.vibratoDepth * 0.5f;
        }
    }

    Params params_{};
    float sampleRate_{44100.0f};
    float pitchScale_{1.0f};
    float volumeScale_{1.0f};
    uint32_t rng_{0x5F3759DFu};
    bool active_{false};

    int phase_{0};
    double fperiod_{100.0};
    double fmaxperiod_{100000.0};
    double fslide_{1.0};
    double fdslide_{0.0};
    int period_{100};
    float squareDuty_{0.5f};
    float squareSlide_{0.0f};

    int envStage_{0};
    int envTime_{0};
    int envLen_[3]{0, 0, 0};

    float vibPhase_{0.0f};
    float vibSpeed_{0.0f};
    float vibAmp_{0.0f};

    double arpMod_{1.0};
    int arpTime_{0};
    int arpLimit_{0};

    int repTime_{0};
    int repLimit_{0};

    float fltp_{0.0f};
    float fltdp_{0.0f};
    float fltw_{0.1f};
    float fltwD_{1.0f};
    float fltdmp_{0.0f};
    float fltphp_{0.0f};
    float flthp_{0.0f};
    float flthpD_{1.0f};

    float fphase_{0.0f};
    float fdphase_{0.0f};
    int iphase_{0};
    int ipp_{0};
    std::array<float, 1024> phaserBuf_{};
    std::array<float, 32> noiseBuf_{};
};

inline std::vector<float> renderPcm(const Params& params, float sampleRate = 44100.0f,
                                    float pitchScale = 1.0f, size_t maxSamples = 220500) {
    Voice v;
    v.start(params, sampleRate, pitchScale, 1.0f);
    std::vector<float> out;
    out.reserve(16384);
    while (v.isActive() && out.size() < maxSamples) {
        out.push_back(v.nextSample());
    }
    return out;
}

// --- Built-In Musical / Game Presets ---

inline Params presetStreak() noexcept {
    Params p{};
    p.wave = WaveType::Square;
    p.baseFreq = 0.48f;
    p.arpMod = 0.42f;
    p.arpSpeed = 0.62f;
    p.duty = 0.35f;
    p.attack = 0.0f;
    p.sustain = 0.08f;
    p.punch = 0.32f;
    p.decay = 0.24f;
    p.lpCutoff = 0.82f;
    p.volume = 0.42f;
    return p;
}

inline Params presetSlash() noexcept {
    Params p{};
    p.wave = WaveType::Noise;
    p.baseFreq = 0.62f;
    p.freqSlide = -0.45f;
    p.attack = 0.0f;
    p.sustain = 0.04f;
    p.punch = 0.35f;
    p.decay = 0.22f;
    p.hpCutoff = 0.22f;
    p.lpCutoff = 0.85f;
    p.lpSweep = -0.35f;
    p.volume = 0.55f;
    return p;
}

inline Params presetHurt() noexcept {
    Params p{};
    p.wave = WaveType::Sawtooth;
    p.baseFreq = 0.34f;
    p.freqSlide = -0.48f;
    p.attack = 0.0f;
    p.sustain = 0.06f;
    p.punch = 0.45f;
    p.decay = 0.26f;
    p.lpCutoff = 0.55f;
    p.lpSweep = -0.25f;
    p.volume = 0.58f;
    return p;
}

inline Params presetHeal() noexcept {
    Params p{};
    p.wave = WaveType::Triangle;
    p.baseFreq = 0.44f;
    p.freqSlide = 0.22f;
    p.arpMod = 0.35f;
    p.arpSpeed = 0.52f;
    p.vibratoDepth = 0.18f;
    p.vibratoSpeed = 0.42f;
    p.attack = 0.04f;
    p.sustain = 0.16f;
    p.punch = 0.15f;
    p.decay = 0.34f;
    p.lpCutoff = 0.88f;
    p.volume = 0.50f;
    return p;
}

inline Params presetEquip() noexcept {
    Params p{};
    p.wave = WaveType::Square;
    p.baseFreq = 0.38f;
    p.arpMod = 0.52f;
    p.arpSpeed = 0.68f;
    p.duty = 0.28f;
    p.attack = 0.0f;
    p.sustain = 0.09f;
    p.punch = 0.38f;
    p.decay = 0.22f;
    p.hpCutoff = 0.12f;
    p.lpCutoff = 0.78f;
    p.volume = 0.48f;
    return p;
}

inline Params presetFlee() noexcept {
    Params p{};
    p.wave = WaveType::Noise;
    p.baseFreq = 0.36f;
    p.freqSlide = 0.24f;
    p.attack = 0.05f;
    p.sustain = 0.12f;
    p.decay = 0.28f;
    p.lpCutoff = 0.45f;
    p.lpSweep = 0.25f;
    p.hpCutoff = 0.10f;
    p.volume = 0.46f;
    return p;
}

inline Params presetDefeat() noexcept {
    Params p{};
    p.wave = WaveType::Sawtooth;
    p.baseFreq = 0.30f;
    p.freqSlide = -0.26f;
    p.arpMod = -0.35f;
    p.arpSpeed = 0.36f;
    p.attack = 0.02f;
    p.sustain = 0.24f;
    p.punch = 0.20f;
    p.decay = 0.52f;
    p.lpCutoff = 0.48f;
    p.lpSweep = -0.22f;
    p.volume = 0.54f;
    return p;
}

} // namespace eatsfxr

#include "solengine/dynamic_light.hpp"
#include <algorithm>
#include <cmath>

namespace solengine {

namespace {

constexpr float kTwoPi = 6.2831853071795864769f;
constexpr float kDegToRad = 0.01745329251994329577f;

inline float smoothstep01(float x) noexcept {
    const float t = std::clamp(x, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline float hash1D(int n) noexcept {
    uint32_t x = static_cast<uint32_t>(n);
    x = (x << 13u) ^ x;
    return 1.0f - static_cast<float>((x * (x * x * 15731u + 789221u) + 1376312589u) & 0x7fffffffu) / 1073741824.0f;
}

inline float smoothNoise1D(float t) noexcept {
    const int i = static_cast<int>(std::floor(t));
    const float f = t - static_cast<float>(i);
    const float u = smoothstep01(f);
    return hash1D(i) * (1.0f - u) + hash1D(i + 1) * u;
}

inline std::array<float, 3> catmullRom(
    const std::array<float, 3>& p0,
    const std::array<float, 3>& p1,
    const std::array<float, 3>& p2,
    const std::array<float, 3>& p3,
    float t) noexcept {
    const float t2 = t * t;
    const float t3 = t2 * t;
    std::array<float, 3> out{};
    for (int k = 0; k < 3; ++k) {
        out[k] = 0.5f * (
            (2.0f * p1[k]) +
            (-p0[k] + p2[k]) * t +
            (2.0f * p0[k] - 5.0f * p1[k] + 4.0f * p2[k] - p3[k]) * t2 +
            (-p0[k] + 3.0f * p1[k] - 3.0f * p2[k] + p3[k]) * t3
        );
    }
    return out;
}

struct MotionEvalResult {
    float xRatio{0.0f};
    float yRatio{0.0f};
    float z{0.0f};
    float velX{0.0f};
    float velY{0.0f};
    bool isAbsolutePos{false};
    float sweepVisibility{1.0f};
};

MotionEvalResult evaluateLightMotion(
    const LightMotionConfig& m,
    float baseXRatio, float baseYRatio, float baseZ,
    float elapsedSec, float globalSpeedScale) noexcept {
    MotionEvalResult res{};
    res.xRatio = baseXRatio;
    res.yRatio = baseYRatio;
    res.z = baseZ;

    const float spd = std::max(0.0f, m.speed * globalSpeedScale);
    const float t = elapsedSec * spd;

    switch (m.type) {
        case LightMotionType::Static:
            break;

        case LightMotionType::LissajousSway: {
            const float wx = t * m.freqX * kTwoPi + m.phaseOffset;
            const float wy = t * m.freqY * kTwoPi + m.phaseOffset * 1.37f;
            const float wz = t * m.freqZ * kTwoPi + m.phaseOffset * 0.63f;
            const float gust = 1.0f - m.gustAmount * 0.5f + m.gustAmount * 0.5f * std::sin(wx * 0.37f + m.phaseOffset);
            const float dx = m.ampX * std::sin(wx) * gust;
            const float dy = m.ampY * std::sin(wy) * gust;
            const float dz = m.ampZ * std::sin(wz);
            res.xRatio = baseXRatio + dx;
            res.yRatio = baseYRatio + dy;
            res.z = std::max(60.0f, baseZ + dz);
            res.velX = m.ampX * std::cos(wx) * m.freqX;
            res.velY = m.ampY * std::cos(wy) * m.freqY;
            break;
        }

        case LightMotionType::Orbit: {
            const float ang = t * m.freqX * kTwoPi + m.phaseOffset;
            res.xRatio = baseXRatio + m.ampX * std::cos(ang);
            res.yRatio = baseYRatio + m.ampY * std::sin(ang);
            res.z = std::max(60.0f, baseZ + m.ampZ * std::sin(ang * 2.0f));
            res.velX = -m.ampX * std::sin(ang);
            res.velY = m.ampY * std::cos(ang);
            break;
        }

        case LightMotionType::LinearSweep: {
            const float dur = std::max(0.15f, m.sweepDuration);
            const float cool = std::max(0.0f, m.sweepCooldown);
            const float cycle = dur + cool;
            const float phaseSec = std::fmod(std::max(0.0f, t + m.phaseOffset * cycle), cycle);
            const int cycleIdx = static_cast<int>(std::floor((t + m.phaseOffset * cycle) / cycle));
            if (phaseSec > dur) {
                res.isAbsolutePos = true;
                res.xRatio = m.endX;
                res.yRatio = m.endY;
                res.z = baseZ;
                res.sweepVisibility = 0.0f;
            } else {
                float u = phaseSec / dur;
                const bool rev = m.pingPong && ((cycleIdx & 1) != 0);
                if (rev) u = 1.0f - u;
                // Gentle edge fade-in / fade-out so sweep enters & exits smoothly
                const float rawU = phaseSec / dur;
                const float fadeIn = smoothstep01(rawU / 0.12f);
                const float fadeOut = smoothstep01((1.0f - rawU) / 0.12f);
                res.sweepVisibility = fadeIn * fadeOut;
                res.isAbsolutePos = true;
                res.xRatio = m.startX + (m.endX - m.startX) * u;
                res.yRatio = m.startY + (m.endY - m.startY) * u;
                res.z = std::max(60.0f, baseZ + m.ampZ * std::sin(rawU * 3.14159265f));
                res.velX = (m.endX - m.startX) * (rev ? -1.0f : 1.0f);
                res.velY = (m.endY - m.startY) * (rev ? -1.0f : 1.0f);
            }
            break;
        }

        case LightMotionType::WaypointPath: {
            const size_t n = m.waypoints.size();
            if (n >= 2) {
                const float dur = std::max(0.25f, m.sweepDuration);
                float normT = std::fmod(std::max(0.0f, t / dur + m.phaseOffset), 1.0f);
                if (m.pingPong) {
                    const float twoT = std::fmod(std::max(0.0f, t / dur + m.phaseOffset), 2.0f);
                    normT = (twoT <= 1.0f) ? twoT : (2.0f - twoT);
                }
                const float segFloat = normT * static_cast<float>(n);
                const int idx = static_cast<int>(std::floor(segFloat)) % static_cast<int>(n);
                const float localT = segFloat - std::floor(segFloat);
                const auto wrap = [&](int k) -> const std::array<float, 3>& {
                    int w = k % static_cast<int>(n);
                    if (w < 0) w += static_cast<int>(n);
                    return m.waypoints[static_cast<size_t>(w)];
                };
                const auto p = catmullRom(wrap(idx - 1), wrap(idx), wrap(idx + 1), wrap(idx + 2), localT);
                const auto pAhead = catmullRom(wrap(idx - 1), wrap(idx), wrap(idx + 1), wrap(idx + 2), std::min(1.0f, localT + 0.02f));
                res.isAbsolutePos = true;
                res.xRatio = p[0];
                res.yRatio = p[1];
                res.z = std::max(60.0f, p[2] > 1.0f ? p[2] : baseZ);
                res.velX = pAhead[0] - p[0];
                res.velY = pAhead[1] - p[1];
            }
            break;
        }

        case LightMotionType::WanderNoise: {
            const float fx = std::max(0.05f, m.freqX);
            const float fy = std::max(0.05f, m.freqY);
            const float fz = std::max(0.05f, m.freqZ);
            const float nx = smoothNoise1D(t * fx + m.phaseOffset * 7.13f) * 0.65f
                           + smoothNoise1D(t * fx * 2.31f + 19.4f) * 0.35f;
            const float ny = smoothNoise1D(t * fy + m.phaseOffset * 13.7f + 41.2f) * 0.65f
                           + smoothNoise1D(t * fy * 2.17f + 83.1f) * 0.35f;
            const float nz = smoothNoise1D(t * fz + m.phaseOffset * 5.3f + 97.5f);
            res.xRatio = baseXRatio + m.ampX * nx;
            res.yRatio = baseYRatio + m.ampY * ny;
            res.z = std::max(60.0f, baseZ + m.ampZ * nz);
            break;
        }
    }
    return res;
}

struct ModulationEvalResult {
    float intensityMult{1.0f};
    std::array<float, 3> color{1.0f, 1.0f, 1.0f};
    bool hasColorOverride{false};
};

ModulationEvalResult evaluateLightModulation(
    const LightModulationConfig& mod,
    float elapsedSec,
    float dt,
    float& glitchDipTimer,
    float& glitchDipDepth,
    std::mt19937& rng) noexcept {
    ModulationEvalResult out{};
    const float period = std::max(0.08f, mod.period);
    const float phase = std::fmod(std::max(0.0f, elapsedSec / period + mod.phaseOffset), 1.0f);
    const float lo = mod.minIntensity;
    const float hi = mod.maxIntensity;

    switch (mod.type) {
        case LightModulationType::Steady:
            out.intensityMult = 1.0f;
            break;

        case LightModulationType::SinePulse: {
            const float s = 0.5f + 0.5f * std::sin(phase * kTwoPi);
            out.intensityMult = lo + (hi - lo) * s;
            break;
        }

        case LightModulationType::SquareBlink: {
            const float duty = std::clamp(mod.dutyCycle, 0.02f, 0.98f);
            const float slewNorm = std::clamp(mod.slewSec / period, 0.0f, 0.25f);
            float level = (phase < duty) ? 1.0f : 0.0f;
            if (slewNorm > 0.0005f) {
                const float rise = smoothstep01(phase / slewNorm);
                const float fall = 1.0f - smoothstep01((phase - duty) / slewNorm);
                if (phase < duty) {
                    level = rise;
                } else {
                    level = fall;
                }
            }
            out.intensityMult = lo + (hi - lo) * level;
            break;
        }

        case LightModulationType::PatternSequence: {
            if (!mod.pattern.empty()) {
                const size_t n = mod.pattern.size();
                const float pos = phase * static_cast<float>(n);
                const size_t idx = static_cast<size_t>(std::floor(pos)) % n;
                const size_t prevIdx = (idx + n - 1) % n;
                const float frac = pos - std::floor(pos);
                auto charToLevel = [](char c) noexcept -> float {
                    if (c <= '0') return 0.0f;
                    if (c == '1') return 1.0f;
                    if (c >= '2' && c <= '9') return static_cast<float>(c - '0') / 9.0f;
                    return 1.0f;
                };
                const float curVal = charToLevel(mod.pattern[idx]);
                const float prevVal = charToLevel(mod.pattern[prevIdx]);
                const float stepDur = period / static_cast<float>(n);
                const float slewFrac = std::clamp(mod.slewSec / std::max(0.01f, stepDur), 0.0f, 0.5f);
                const float blend = (slewFrac > 0.001f) ? smoothstep01(frac / slewFrac) : 1.0f;
                const float level = prevVal + (curVal - prevVal) * blend;
                out.intensityMult = lo + (hi - lo) * level;
            } else {
                out.intensityMult = hi;
            }
            break;
        }

        case LightModulationType::ColorCycle: {
            out.intensityMult = 0.5f * (lo + hi) + 0.5f * (hi - lo) * std::sin(phase * kTwoPi);
            if (!mod.colorPalette.empty()) {
                const size_t n = mod.colorPalette.size();
                const float pos = phase * static_cast<float>(n);
                const size_t idx = static_cast<size_t>(std::floor(pos)) % n;
                const size_t nextIdx = (idx + 1) % n;
                const float frac = mod.steppedColor ? 0.0f : smoothstep01(pos - std::floor(pos));
                for (int c = 0; c < 3; ++c) {
                    out.color[c] = mod.colorPalette[idx][c] * (1.0f - frac) + mod.colorPalette[nextIdx][c] * frac;
                }
                out.hasColorOverride = true;
            }
            break;
        }
    }

    // Optional composable electric glitch / neon voltage dip overlay
    if (mod.glitchAmount > 0.005f) {
        const float g = std::clamp(mod.glitchAmount, 0.0f, 1.0f);
        if (glitchDipTimer > 0.0f) {
            glitchDipTimer = std::max(0.0f, glitchDipTimer - dt);
            out.intensityMult *= (1.0f - glitchDipDepth);
        } else {
            std::uniform_real_distribution<float> roll(0.0f, 1.0f);
            // Expected ~0.35..1.8 dips/sec scaled by glitchAmount
            if (roll(rng) < (dt * (0.35f + 1.45f * g))) {
                glitchDipTimer = 0.04f + roll(rng) * 0.09f;
                glitchDipDepth = (0.28f + 0.55f * roll(rng)) * g;
            }
            const float buzz = (std::sin(elapsedSec * 53.0f) * 0.5f + std::cos(elapsedSec * 127.0f) * 0.5f) * 0.10f * g;
            out.intensityMult = std::max(0.0f, out.intensityMult * (1.0f + buzz));
        }
    }

    return out;
}

std::vector<AccentLightDef> buildCyberpunkNeonRig() {
    std::vector<AccentLightDef> rig;
    rig.reserve(4);

    // 1. Hot Pink Neon Sign (left edge): realistic buzzing neon tube with occasional misfire pattern
    {
        AccentLightDef l{};
        l.baseXRatio = -0.06f;
        l.baseYRatio = 0.34f;
        l.baseZ = 240.0f;
        l.radiusRatio = 0.72f;
        l.colorR = 1.00f; l.colorG = 0.14f; l.colorB = 0.58f;
        l.intensity = 1.15f;
        l.motion.type = LightMotionType::LissajousSway;
        l.motion.ampX = 0.015f;
        l.motion.ampY = 0.025f;
        l.motion.freqX = 0.22f;
        l.motion.freqY = 0.35f;
        l.modulation.type = LightModulationType::PatternSequence;
        l.modulation.period = 4.2f;
        l.modulation.minIntensity = 0.22f;
        l.modulation.maxIntensity = 1.05f;
        l.modulation.slewSec = 0.03f;
        l.modulation.pattern = "1111111101101111111110011111";
        l.modulation.glitchAmount = 0.32f;
        rig.push_back(std::move(l));
    }

    // 2. Vibrant Acid Green City Sign (top-right): smooth breathing pulse + gentle organic drift
    {
        AccentLightDef l{};
        l.baseXRatio = 1.04f;
        l.baseYRatio = 0.16f;
        l.baseZ = 260.0f;
        l.radiusRatio = 0.68f;
        l.colorR = 0.16f; l.colorG = 1.00f; l.colorB = 0.38f;
        l.intensity = 0.95f;
        l.motion.type = LightMotionType::WanderNoise;
        l.motion.ampX = 0.04f;
        l.motion.ampY = 0.05f;
        l.motion.freqX = 0.28f;
        l.motion.freqY = 0.22f;
        l.motion.phaseOffset = 1.4f;
        l.modulation.type = LightModulationType::SinePulse;
        l.modulation.period = 3.8f;
        l.modulation.minIntensity = 0.55f;
        l.modulation.maxIntensity = 1.05f;
        l.modulation.phaseOffset = 0.3f;
        rig.push_back(std::move(l));
    }

    // 3. Electric Yellow Street Beacon / Billboard (bottom-right): rhythmic soft-slew blink
    {
        AccentLightDef l{};
        l.baseXRatio = 0.96f;
        l.baseYRatio = 0.92f;
        l.baseZ = 230.0f;
        l.radiusRatio = 0.62f;
        l.colorR = 1.00f; l.colorG = 0.84f; l.colorB = 0.08f;
        l.intensity = 0.92f;
        l.modulation.type = LightModulationType::SquareBlink;
        l.modulation.period = 2.6f;
        l.modulation.dutyCycle = 0.56f;
        l.modulation.minIntensity = 0.18f;
        l.modulation.maxIntensity = 1.00f;
        l.modulation.slewSec = 0.08f;
        l.modulation.phaseOffset = 0.15f;
        rig.push_back(std::move(l));
    }

    // 4. Passing Overhead Hover-Car / Transit Light: elevated 3D soft-cone wash gliding across the table
    {
        AccentLightDef l{};
        l.baseXRatio = -0.35f;
        l.baseYRatio = 0.85f;
        l.baseZ = 420.0f;
        l.radiusRatio = 0.95f;
        l.colorR = 0.10f; l.colorG = 0.90f; l.colorB = 1.00f;
        l.intensity = 1.15f;
        l.isSpotlight = true;
        l.aimAlongMotion = true;
        l.spotInnerDeg = 28.0f;
        l.spotOuterDeg = 68.0f;
        l.motion.type = LightMotionType::LinearSweep;
        l.motion.startX = -0.35f;
        l.motion.startY = 0.85f;
        l.motion.endX = 1.35f;
        l.motion.endY = 0.15f;
        l.motion.ampZ = 45.0f;
        l.motion.sweepDuration = 3.8f;
        l.motion.sweepCooldown = 5.4f;
        l.motion.pingPong = true;
        l.modulation.type = LightModulationType::ColorCycle;
        l.modulation.period = 18.4f;
        l.modulation.minIntensity = 0.92f;
        l.modulation.maxIntensity = 1.08f;
        l.modulation.steppedColor = true;
        l.modulation.colorPalette = {
            {0.10f, 0.90f, 1.00f}, // Electric Cyan
            {1.00f, 0.42f, 0.12f}  // Warm Sodium Amber
        };
        rig.push_back(std::move(l));
    }

    return rig;
}

} // namespace

DynamicLightController::DynamicLightController(LightingPreset initialPreset) {
    setPreset(initialPreset);
}

void DynamicLightController::setPreset(LightingPreset preset) {
    preset_ = preset;
    switch (preset) {
        case LightingPreset::StudioSteady:
            sway_.enabled = false;
            sway_.amplitudeX = 0.0f;
            sway_.amplitudeY = 0.0f;
            sway_.speed = 0.0f;
            flicker_.mode = FlickerMode::None;
            flicker_.intensity = 0.0f;
            flicker_.dropoutChance = 0.0f;
            baseIntensity_ = 1.0f;
            colorR_ = 1.00f; colorG_ = 1.00f; colorB_ = 1.00f;
            ambientR_ = 0.38f; ambientG_ = 0.38f; ambientB_ = 0.38f;
            break;

        case LightingPreset::GentleChandelier:
            sway_.enabled = true;
            sway_.amplitudeX = 52.0f;
            sway_.amplitudeY = 20.0f;
            sway_.speed = 0.52f;
            sway_.phaseOffset = 0.38f;
            flicker_.mode = FlickerMode::GentleDraft;
            flicker_.intensity = 0.035f;
            flicker_.dropoutChance = 0.0f;
            baseIntensity_ = 1.05f;
            colorR_ = 1.06f; colorG_ = 1.00f; colorB_ = 0.92f;
            ambientR_ = 0.35f; ambientG_ = 0.35f; ambientB_ = 0.35f;
            break;

        case LightingPreset::Candlelight:
            sway_.enabled = true;
            sway_.amplitudeX = 36.0f;
            sway_.amplitudeY = 16.0f;
            sway_.speed = 0.72f;
            sway_.phaseOffset = 0.65f;
            flicker_.mode = FlickerMode::CandleGaslight;
            flicker_.intensity = 0.085f;
            flicker_.dropoutChance = 0.0f;
            baseIntensity_ = 0.98f;
            colorR_ = 1.18f; colorG_ = 0.94f; colorB_ = 0.74f;
            ambientR_ = 0.30f; ambientG_ = 0.27f; ambientB_ = 0.23f;
            break;

        case LightingPreset::HauntedManor:
            sway_.enabled = true;
            sway_.amplitudeX = 66.0f;
            sway_.amplitudeY = 26.0f;
            sway_.speed = 0.36f; // Heavy, ominous, slow pendulum
            sway_.phaseOffset = 0.45f;
            flicker_.mode = FlickerMode::EerieHorror;
            flicker_.intensity = 0.15f;
            flicker_.dropoutChance = 0.010f;
            flicker_.dropoutDip = 0.55f;
            flicker_.dropoutDuration = 0.18f;
            baseIntensity_ = 0.88f;
            colorR_ = 0.95f; colorG_ = 0.88f; colorB_ = 0.75f;
            ambientR_ = 0.24f; ambientG_ = 0.23f; ambientB_ = 0.25f;
            break;

        case LightingPreset::CyberpunkNeon:
            sway_.enabled = true;
            sway_.amplitudeX = 24.0f;
            sway_.amplitudeY = 12.0f;
            sway_.speed = 0.92f;
            sway_.phaseOffset = 0.20f;
            flicker_.mode = FlickerMode::CyberpunkGlitch;
            flicker_.intensity = 0.12f;
            flicker_.dropoutChance = 0.012f;
            flicker_.dropoutDip = 0.38f;
            flicker_.dropoutDuration = 0.09f;
            baseIntensity_ = 0.92f;
            colorR_ = 0.72f; colorG_ = 0.94f; colorB_ = 1.18f;
            ambientR_ = 0.20f; ambientG_ = 0.16f; ambientB_ = 0.28f;
            break;

        case LightingPreset::MorningWindow:
            sway_.enabled = false;
            sway_.amplitudeX = 0.0f;
            sway_.amplitudeY = 0.0f;
            sway_.speed = 0.0f;
            flicker_.mode = FlickerMode::None;
            flicker_.intensity = 0.0f;
            flicker_.dropoutChance = 0.0f;
            baseIntensity_ = 1.08f;
            colorR_ = 1.08f; colorG_ = 1.00f; colorB_ = 0.88f;
            ambientR_ = 0.42f; ambientG_ = 0.48f; ambientB_ = 0.58f;
            break;

        case LightingPreset::GoldenHour:
            baseIntensity_ = 1.12f;
            colorR_ = 1.18f; colorG_ = 0.93f; colorB_ = 0.68f;
            ambientR_ = 0.34f; ambientG_ = 0.36f; ambientB_ = 0.46f;
            break;

        case LightingPreset::Evening:
            baseIntensity_ = 1.02f;
            colorR_ = 1.16f; colorG_ = 0.90f; colorB_ = 0.66f;
            ambientR_ = 0.28f; ambientG_ = 0.26f; ambientB_ = 0.30f;
            break;

        case LightingPreset::DarkNight:
            baseIntensity_ = 0.86f;
            colorR_ = 0.78f; colorG_ = 0.88f; colorB_ = 1.12f;
            ambientR_ = 0.16f; ambientG_ = 0.18f; ambientB_ = 0.28f;
            break;
    }
    setWaver(waverLevel_);
    setWaverSpeed(waverSpeed_);
    setFlickerLevel(flickerLevel_);

    if (!customAccentRig_) {
        if (preset_ == LightingPreset::CyberpunkNeon) {
            setAccentLights(buildCyberpunkNeonRig());
        } else {
            clearAccentLights();
        }
    }
}

void DynamicLightController::setAccentLights(const std::vector<AccentLightDef>& lights) {
    accentLights_.clear();
    const size_t n = std::min(lights.size(), static_cast<size_t>(eatsbits::ui::kMaxAccentLights));
    accentLights_.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        accentLights_.push_back(lights[i]);
    }
    accentStates_.assign(accentLights_.size(), AccentRuntimeState{});
    // Initialize positions immediately so first frame before update() is valid
    for (size_t i = 0; i < accentLights_.size(); ++i) {
        accentStates_[i].xRatio = accentLights_[i].baseXRatio;
        accentStates_[i].yRatio = accentLights_[i].baseYRatio;
        accentStates_[i].z = accentLights_[i].baseZ;
        accentStates_[i].dirX = accentLights_[i].spotDirX;
        accentStates_[i].dirY = accentLights_[i].spotDirY;
        accentStates_[i].r = accentLights_[i].colorR;
        accentStates_[i].g = accentLights_[i].colorG;
        accentStates_[i].b = accentLights_[i].colorB;
        accentStates_[i].intensity = accentLights_[i].enabled ? accentLights_[i].intensity : 0.0f;
    }
}

void DynamicLightController::clearAccentLights() noexcept {
    accentLights_.clear();
    accentStates_.clear();
}

void DynamicLightController::setCustomAccentRig(const std::vector<AccentLightDef>& lights) {
    customAccentRig_ = true;
    setAccentLights(lights);
}

void DynamicLightController::clearCustomAccentRig() {
    customAccentRig_ = false;
    if (preset_ == LightingPreset::CyberpunkNeon) {
        setAccentLights(buildCyberpunkNeonRig());
    } else {
        clearAccentLights();
    }
}

void DynamicLightController::setWaver(float waver) noexcept {
    waverLevel_ = std::clamp(waver, 0.0f, 1.0f);
    if (motionMode_ == 0) {
        if (waverLevel_ <= 0.005f) {
            sway_.enabled = false;
            sway_.amplitudeX = 0.0f;
            sway_.amplitudeY = 0.0f;
            sway_.speed = 0.0f;
        } else {
            sway_.enabled = true;
            sway_.amplitudeX = 200.0f * waverLevel_;
            sway_.amplitudeY = 34.0f * waverLevel_;
            sway_.speed = 0.05f + 0.40f * waverSpeed_;
            sway_.phaseOffset = 0.42f;
        }
    } else {
        sway_.enabled = false;
        setMotionMode(motionMode_);
    }
}

void DynamicLightController::setWaverSpeed(float speed) noexcept {
    waverSpeed_ = std::clamp(speed, 0.0f, 1.0f);
    if (motionMode_ == 0) {
        if (waverLevel_ > 0.005f) {
            sway_.speed = 0.05f + 0.40f * waverSpeed_;
        }
    } else {
        setMotionMode(motionMode_);
    }
}

void DynamicLightController::setFlickerLevel(float flicker) noexcept {
    flickerLevel_ = std::clamp(flicker, 0.0f, 1.0f);
    setModulationMode(modulationMode_);
}

std::array<float, 3> DynamicLightController::getColorPresetRgb(uint8_t preset) noexcept {
    switch (preset) {
        case 1:  return {1.18f, 0.96f, 0.72f}; // Warm Tungsten
        case 2:  return {1.24f, 0.80f, 0.44f}; // Candle Amber
        case 3:  return {0.72f, 0.88f, 1.22f}; // Cool Moonlight
        case 4:  return {1.30f, 0.30f, 0.82f}; // Hot Pink
        case 5:  return {0.26f, 1.12f, 1.30f}; // Cyber Cyan
        case 6:  return {0.38f, 1.26f, 0.48f}; // Acid Green
        case 7:  return {1.28f, 1.12f, 0.24f}; // Electric Yellow
        case 8:  return {1.28f, 0.30f, 0.34f}; // Crimson
        case 9:  return {0.84f, 0.44f, 1.30f}; // Electric Violet
        case 10: return {1.00f, 1.00f, 1.00f}; // Pure White
        default: return {1.00f, 1.00f, 1.00f};
    }
}

void DynamicLightController::setColorPreset(uint8_t preset) noexcept {
    colorPreset_ = (preset <= 10) ? preset : 0;
}

void DynamicLightController::setMotionMode(uint8_t mode) noexcept {
    motionMode_ = (mode <= 3) ? mode : 0;
    if (scriptKeyMotionActive_) return;

    if (motionMode_ == 0) {
        keyMotion_ = LightMotionConfig{};
        if (waverLevel_ <= 0.005f) {
            sway_.enabled = false;
            sway_.amplitudeX = 0.0f;
            sway_.amplitudeY = 0.0f;
            sway_.speed = 0.0f;
        } else {
            sway_.enabled = true;
            sway_.amplitudeX = 200.0f * waverLevel_;
            sway_.amplitudeY = 34.0f * waverLevel_;
            sway_.speed = 0.05f + 0.40f * waverSpeed_;
            sway_.phaseOffset = 0.42f;
        }
        return;
    }

    sway_.enabled = false;
    LightMotionConfig m{};
    if (waverLevel_ <= 0.005f) {
        keyMotion_ = m;
        return;
    }

    const float spd = 0.06f + 0.36f * waverSpeed_;
    if (motionMode_ == 1) {
        // Orbit around base anchor
        m.type = LightMotionType::Orbit;
        m.ampX = 0.28f * waverLevel_;
        m.ampY = 0.20f * waverLevel_;
        m.ampZ = 35.0f * waverLevel_;
        m.freqX = spd;
        m.speed = 1.0f;
    } else if (motionMode_ == 2) {
        // Organic non-repeating wander
        m.type = LightMotionType::WanderNoise;
        m.ampX = 0.34f * waverLevel_;
        m.ampY = 0.26f * waverLevel_;
        m.ampZ = 55.0f * waverLevel_;
        m.freqX = spd * 1.4f;
        m.freqY = spd * 1.15f;
        m.freqZ = spd * 0.8f;
        m.speed = 1.0f;
    } else {
        // Overhead diagonal sweep across the table (ping-pong, continuous so table stays lit)
        m.type = LightMotionType::LinearSweep;
        const float spanX = 0.45f * waverLevel_;
        const float spanY = 0.28f * waverLevel_;
        m.startX = baseXRatio_ - spanX;
        m.startY = baseYRatio_ + spanY;
        m.endX = baseXRatio_ + spanX;
        m.endY = baseYRatio_ - spanY;
        m.ampZ = 40.0f * waverLevel_;
        m.sweepDuration = std::max(0.9f, 5.2f - 4.0f * waverSpeed_);
        m.sweepCooldown = 0.0f;
        m.pingPong = true;
        m.speed = 1.0f;
    }
    keyMotion_ = m;
}

void DynamicLightController::setModulationMode(uint8_t mode) noexcept {
    modulationMode_ = (mode <= 3) ? mode : 0;
    if (scriptKeyModActive_) return;

    keyModulation_ = LightModulationConfig{};
    if (flickerLevel_ <= 0.005f) {
        flicker_.mode = FlickerMode::None;
        flicker_.intensity = 0.0f;
        flicker_.dropoutChance = 0.0f;
        return;
    }

    if (modulationMode_ == 0) {
        // Classic Flicker
        if (flickerLevel_ <= 0.38f) {
            flicker_.mode = FlickerMode::GentleDraft;
            flicker_.intensity = 0.12f * flickerLevel_;
            flicker_.dropoutChance = 0.0f;
        } else {
            flicker_.mode = FlickerMode::CandleGaslight;
            flicker_.intensity = 0.04f + 0.16f * flickerLevel_;
            flicker_.dropoutChance = (flickerLevel_ > 0.75f) ? ((flickerLevel_ - 0.75f) * 0.025f) : 0.0f;
        }
    } else if (modulationMode_ == 1) {
        // Smooth Breathing Pulse
        flicker_.mode = FlickerMode::None;
        flicker_.intensity = 0.0f;
        flicker_.dropoutChance = 0.0f;
        keyModulation_.type = LightModulationType::SinePulse;
        keyModulation_.period = std::max(0.65f, 4.0f - 2.7f * flickerLevel_);
        keyModulation_.minIntensity = std::max(0.25f, 1.0f - 0.68f * flickerLevel_);
        keyModulation_.maxIntensity = 1.0f + 0.12f * flickerLevel_;
    } else if (modulationMode_ == 2) {
        // Rhythmic Neon / Beacon Blink
        flicker_.mode = FlickerMode::None;
        flicker_.intensity = 0.0f;
        flicker_.dropoutChance = 0.0f;
        keyModulation_.type = LightModulationType::SquareBlink;
        keyModulation_.period = std::max(0.45f, 2.6f - 1.75f * flickerLevel_);
        keyModulation_.dutyCycle = 0.56f;
        keyModulation_.slewSec = 0.05f;
        keyModulation_.minIntensity = std::max(0.18f, 1.0f - 0.80f * flickerLevel_);
        keyModulation_.maxIntensity = 1.08f;
    } else {
        // Neon Glitch (electric buzz + voltage dropouts)
        flicker_.mode = FlickerMode::CyberpunkGlitch;
        flicker_.intensity = 0.06f + 0.18f * flickerLevel_;
        flicker_.dropoutChance = 0.004f + 0.022f * flickerLevel_;
        flicker_.dropoutDip = 0.22f + 0.42f * flickerLevel_;
        flicker_.dropoutDuration = 0.07f + 0.05f * flickerLevel_;
    }
}

void DynamicLightController::getPresetPosition(LightAngle angle, float& outXRatio, float& outYRatio, float& outElevation) noexcept {
    switch (angle) {
        case LightAngle::Overhead:
            outXRatio = 0.50f;
            outYRatio = 0.28f;
            outElevation = 550.0f;
            break;
        case LightAngle::TopLeft:
            outXRatio = -0.10f;
            outYRatio = -0.15f;
            outElevation = 360.0f;
            break;
        case LightAngle::TopRight:
            outXRatio = 1.10f;
            outYRatio = -0.15f;
            outElevation = 360.0f;
            break;
        case LightAngle::LowLeft:
            outXRatio = -0.25f;
            outYRatio = 0.16f;
            outElevation = 280.0f;
            break;
        case LightAngle::Custom:
        default:
            outXRatio = 0.50f;
            outYRatio = 0.28f;
            outElevation = 400.0f;
            break;
    }
}

void DynamicLightController::setAngle(LightAngle angle) noexcept {
    angle_ = angle;
    if (angle != LightAngle::Custom) {
        getPresetPosition(angle, baseXRatio_, baseYRatio_, baseZ_);
    }
}

void DynamicLightController::cyclePreset() {
    uint8_t next = (static_cast<uint8_t>(preset_) + 1) % 9;
    setPreset(static_cast<LightingPreset>(next));
}

const char* DynamicLightController::getPresetName() const noexcept {
    switch (preset_) {
        case LightingPreset::StudioSteady:     return "LIGHT: STUDIO STEADY";
        case LightingPreset::GentleChandelier: return "LIGHT: GENTLE CHANDELIER";
        case LightingPreset::Candlelight:      return "LIGHT: CANDLELIGHT";
        case LightingPreset::HauntedManor:     return "LIGHT: HAUNTED MANOR";
        case LightingPreset::CyberpunkNeon:    return "LIGHT: CYBERPUNK NEON";
        case LightingPreset::MorningWindow:    return "LIGHT: MORNING WINDOW";
        case LightingPreset::GoldenHour:       return "LIGHT: GOLDEN HOUR";
        case LightingPreset::Evening:          return "LIGHT: EVENING";
        case LightingPreset::DarkNight:        return "LIGHT: DARK NIGHT";
        default: return "LIGHT";
    }
}

void DynamicLightController::applyThemeDefault(TableThemeId theme) {
    if (preset_ == LightingPreset::StudioSteady) {
        return; // Respect user preference: keep animated lighting disabled
    }
    switch (theme) {
        case TableThemeId::SunkenSanctum:
        case TableThemeId::PixelDungeon:
            setPreset(LightingPreset::HauntedManor);
            break;
        case TableThemeId::PerilousShores:
        case TableThemeId::PebbledCowhide:
        case TableThemeId::LeatherNubuck:
        case TableThemeId::ShaderArcaneParchment:
        case TableThemeId::ShaderVelvetNoir:
            setPreset(LightingPreset::Candlelight);
            break;
        case TableThemeId::PixelWater:
        case TableThemeId::ShaderCosmicNebula:
        case TableThemeId::ShaderSynthwaveSunset:
            setPreset(LightingPreset::CyberpunkNeon);
            break;
        case TableThemeId::PastelTan:
        case TableThemeId::EmeraldLawn:
        case TableThemeId::HopsackTweed:
        case TableThemeId::DenimChambray:
        case TableThemeId::StripedJersey:
        case TableThemeId::PaintedWood:
        case TableThemeId::ShaderCarraraMarble:
        case TableThemeId::ShaderWateredSilk:
        case TableThemeId::ShaderPoolCaustics:
        case TableThemeId::ShaderTopographic:
        default:
            setPreset(LightingPreset::GentleChandelier);
            break;
    }
}

void DynamicLightController::update(float dt) {
    if (dt <= 0.0f) return;
    dt = std::min(dt, 0.1f); // Protect against large lag spikes
    elapsedTime_ += dt;

    // 1. Evaluate Eased Pendular Sway (phase-integrated to avoid jumps when speed changes)
    if (sway_.enabled && sway_.speed > 0.0001f) {
        swayPhase_ += dt * sway_.speed * 6.2831853f;
        // Gentle slow-breathing envelope gives natural turnaround linger and non-mechanical gusts
        const float envelope = 0.72f + 0.28f * std::sin(swayPhase_ * 0.37f + sway_.phaseOffset);
        const float xNorm = std::sin(swayPhase_) * envelope;
        currentSwayOffsetX_ = sway_.amplitudeX * xNorm;
        // Pendulum arc lifts Y slightly at horizontal extremes + subtle orthogonal drift
        const float arcLift = -0.35f * sway_.amplitudeY * (xNorm * xNorm);
        currentSwayOffsetY_ = arcLift + sway_.amplitudeY * 0.65f * std::sin(swayPhase_ * 1.6180339f + sway_.phaseOffset);
    } else {
        currentSwayOffsetX_ = 0.0f;
        currentSwayOffsetY_ = 0.0f;
    }

    // 2. Evaluate Atmospheric Flicker & Brown-Out Dropouts
    float fMod = 1.0f;
    std::uniform_real_distribution<float> dist(-1.0f, 1.0f);

    if (flicker_.mode == FlickerMode::GentleDraft) {
        fMod = 1.0f + std::sin(elapsedTime_ * 1.8f) * (flicker_.intensity * 0.55f)
                    + std::cos(elapsedTime_ * 3.4f) * (flicker_.intensity * 0.35f);
    } else if (flicker_.mode == FlickerMode::CandleGaslight) {
        float microJitter = dist(rng_) * 0.45f;
        float flamePulse = std::sin(elapsedTime_ * 8.5f) * 0.35f + std::sin(elapsedTime_ * 19.3f) * 0.25f;
        fMod = 1.0f + (flamePulse + microJitter) * flicker_.intensity;
    } else if (flicker_.mode == FlickerMode::EerieHorror) {
        if (dropoutActive_ > 0.0f) {
            dropoutActive_ -= dt;
            float dipPhase = std::sin((dropoutActive_ / flicker_.dropoutDuration) * 3.14159265f);
            fMod = 1.0f - (flicker_.dropoutDip * dipPhase);
            // Sudden startled twitch in light position during brownout
            currentSwayOffsetX_ += (dist(rng_) * 16.0f) * dipPhase;
            currentSwayOffsetY_ += (dist(rng_) * 10.0f) * dipPhase;
        } else {
            dropoutTimer_ += dt;
            if (dropoutTimer_ >= 0.08f) {
                dropoutTimer_ = 0.0f;
                std::uniform_real_distribution<float> roll(0.0f, 1.0f);
                if (roll(rng_) < flicker_.dropoutChance) {
                    dropoutActive_ = flicker_.dropoutDuration;
                }
            }
            float jitter = dist(rng_) * 0.55f + std::sin(elapsedTime_ * 6.2f) * 0.45f;
            fMod = 1.0f + jitter * flicker_.intensity;
        }
    } else if (flicker_.mode == FlickerMode::CyberpunkGlitch) {
        if (dropoutActive_ > 0.0f) {
            dropoutActive_ -= dt;
            fMod = 1.0f - flicker_.dropoutDip;
        } else {
            std::uniform_real_distribution<float> roll(0.0f, 1.0f);
            if (roll(rng_) < flicker_.dropoutChance) {
                dropoutActive_ = flicker_.dropoutDuration;
            }
            float fastNoise = std::sin(elapsedTime_ * 48.0f) * 0.5f + std::cos(elapsedTime_ * 115.0f) * 0.5f;
            fMod = 1.0f + fastNoise * flicker_.intensity;
        }
    }

    currentFlickerMod_ = std::clamp(fMod, 0.20f, 1.80f);

    // 3. Evaluate Optional Rich Key-Light Motion & Modulation Overrides
    if (keyMotion_.type != LightMotionType::Static) {
        const auto km = evaluateLightMotion(keyMotion_, baseXRatio_, baseYRatio_, baseZ_, elapsedTime_, motionSpeedScale_);
        keyMotionOffsetXRatio_ = km.xRatio - baseXRatio_;
        keyMotionOffsetYRatio_ = km.yRatio - baseYRatio_;
        keyMotionOffsetZ_ = km.z - baseZ_;
    } else {
        keyMotionOffsetXRatio_ = 0.0f;
        keyMotionOffsetYRatio_ = 0.0f;
        keyMotionOffsetZ_ = 0.0f;
    }
    if (keyModulation_.type != LightModulationType::Steady || keyModulation_.glitchAmount > 0.005f) {
        float dummyTimer = dropoutActive_;
        float dummyDepth = flicker_.dropoutDip;
        const auto kmod = evaluateLightModulation(keyModulation_, elapsedTime_, dt, dummyTimer, dummyDepth, rng_);
        keyModIntensity_ = kmod.intensityMult;
        keyModHasColor_ = kmod.hasColorOverride;
        keyModColor_ = kmod.color;
    } else {
        keyModIntensity_ = 1.0f;
        keyModHasColor_ = false;
    }

    // 4. Evaluate Composable Multi-Source Colored Accent Lights
    if (accentStates_.size() != accentLights_.size()) {
        accentStates_.resize(accentLights_.size());
    }
    for (size_t i = 0; i < accentLights_.size(); ++i) {
        const auto& def = accentLights_[i];
        auto& st = accentStates_[i];
        if (!def.enabled || !accentLightsEnabled_) {
            st.intensity = 0.0f;
            continue;
        }
        const auto mRes = evaluateLightMotion(def.motion, def.baseXRatio, def.baseYRatio, def.baseZ, elapsedTime_, motionSpeedScale_);
        st.xRatio = mRes.xRatio;
        st.yRatio = mRes.yRatio;
        st.z = mRes.z;

        if (def.isSpotlight) {
            float dx = def.spotDirX;
            float dy = def.spotDirY;
            if (def.aimAlongMotion) {
                const float vLen = std::hypot(mRes.velX, mRes.velY);
                if (vLen > 0.0001f) {
                    dx = mRes.velX / vLen;
                    dy = mRes.velY / vLen;
                }
            } else {
                const float dLen = std::hypot(dx, dy);
                if (dLen > 0.0001f) {
                    dx /= dLen;
                    dy /= dLen;
                } else {
                    dx = 0.0f;
                    dy = 1.0f;
                }
            }
            st.dirX = dx;
            st.dirY = dy;
        }

        const auto modRes = evaluateLightModulation(
            def.modulation, elapsedTime_, dt, st.glitchDipTimer, st.glitchDipDepth, rng_);
        st.r = modRes.hasColorOverride ? modRes.color[0] : def.colorR;
        st.g = modRes.hasColorOverride ? modRes.color[1] : def.colorG;
        st.b = modRes.hasColorOverride ? modRes.color[2] : def.colorB;
        st.intensity = std::max(0.0f, def.intensity * modRes.intensityMult * mRes.sweepVisibility * accentIntensityScale_);
    }
}

eatsbits::ui::LightSource2D DynamicLightController::getEffectiveLight(float viewportW, float viewportH) const noexcept {
    float cx = viewportW * (baseXRatio_ + keyMotionOffsetXRatio_) + currentSwayOffsetX_;
    float cy = viewportH * (baseYRatio_ + keyMotionOffsetYRatio_) + currentSwayOffsetY_;
    float cz = std::max(60.0f, baseZ_ + keyMotionOffsetZ_);
    float effIntensity = baseIntensity_ * currentFlickerMod_ * keyModIntensity_;
    return eatsbits::ui::LightSource2D{cx, cy, cz, effIntensity};
}

uint32_t DynamicLightController::getEffectiveAccentLights(
    float viewportW, float viewportH,
    std::array<eatsbits::ui::AccentLight2D, eatsbits::ui::kMaxAccentLights>& outLights) const noexcept {
    if (!accentLightsEnabled_ || accentLights_.empty()) {
        return 0u;
    }
    const float refDim = std::max(300.0f, std::max(viewportW, viewportH));
    uint32_t count = 0u;
    const size_t n = std::min(accentLights_.size(), accentStates_.size());
    for (size_t i = 0; i < n && count < eatsbits::ui::kMaxAccentLights; ++i) {
        const auto& def = accentLights_[i];
        const auto& st = accentStates_[i];
        if (!def.enabled || st.intensity <= 0.002f) {
            continue;
        }
        eatsbits::ui::AccentLight2D gpu{};
        gpu.x = viewportW * st.xRatio;
        gpu.y = viewportH * st.yRatio;
        gpu.z = std::max(60.0f, st.z);
        gpu.radius = std::max(40.0f, refDim * std::max(0.05f, def.radiusRatio));
        gpu.r = st.r;
        gpu.g = st.g;
        gpu.b = st.b;
        gpu.intensity = st.intensity;
        if (def.isSpotlight) {
            const float innerDeg = std::clamp(def.spotInnerDeg, 1.0f, 85.0f);
            const float outerDeg = std::clamp(std::max(def.spotOuterDeg, innerDeg + 1.0f), 2.0f, 89.0f);
            gpu.spotDirX = st.dirX;
            gpu.spotDirY = st.dirY;
            gpu.spotCosInner = std::cos(innerDeg * kDegToRad);
            gpu.spotCosOuter = std::cos(outerDeg * kDegToRad);
        } else {
            gpu.spotDirX = 0.0f;
            gpu.spotDirY = 1.0f;
            gpu.spotCosInner = 0.0f;
            gpu.spotCosOuter = 0.0f;
        }
        outLights[count++] = gpu;
    }
    return count;
}

eatsbits::ui::LightSource2D DynamicLightController::getSteadyLight(float viewportW, float viewportH) const noexcept {
    return eatsbits::ui::LightSource2D{viewportW * baseXRatio_, viewportH * baseYRatio_, baseZ_, baseIntensity_};
}

std::array<float, 4> DynamicLightController::getLightColor() const noexcept {
    float r = colorR_;
    float g = colorG_;
    float b = colorB_;
    if (keyModHasColor_) {
        r = keyModColor_[0];
        g = keyModColor_[1];
        b = keyModColor_[2];
    } else if (colorPreset_ > 0) {
        const auto gel = getColorPresetRgb(colorPreset_);
        r = gel[0];
        g = gel[1];
        b = gel[2];
    }
    return {r, g, b, baseIntensity_ * currentFlickerMod_ * keyModIntensity_};
}

std::array<float, 4> DynamicLightController::getAmbientColor() const noexcept {
    return {ambientR_, ambientG_, ambientB_, 1.0f};
}

} // namespace solengine


#if defined(EATS_ENABLE_WEBGL2) && defined(__EMSCRIPTEN__)

#include "eatsbits/ui/batch_renderer_2d.hpp"

#include <GLES3/gl3.h>
#include <emscripten/html5.h>
#include <emscripten/html5_webgl.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace eatsbits::ui {

namespace {

constexpr uint32_t kFontAtlasSize = 1024u;
constexpr uint32_t kRgbaAtlasSize = 4096u;
constexpr uint32_t kBgTexSize = 2048u;
constexpr uint32_t kAtmoSize = 512u;
constexpr uint32_t kAtmoMips = 6u;

GLuint compileShader(GLenum type, const char* src, const char* debugName) {
    GLuint shader = glCreateShader(type);
    if (!shader) return 0;
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);
    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok != GL_TRUE) {
        GLint logLen = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLen);
        std::string log(static_cast<size_t>(std::max(1, logLen)), '\0');
        glGetShaderInfoLog(shader, logLen, nullptr, log.data());
        std::cerr << "[WebGL2] Shader compile failed (" << debugName << "):\n" << log << std::endl;
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

GLuint linkProgram(const char* vsSrc, const char* fsSrc, const char* debugName) {
    GLuint vs = compileShader(GL_VERTEX_SHADER, vsSrc, debugName);
    if (!vs) return 0;
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fsSrc, debugName);
    if (!fs) {
        glDeleteShader(vs);
        return 0;
    }
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = GL_FALSE;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (ok != GL_TRUE) {
        GLint logLen = 0;
        glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &logLen);
        std::string log(static_cast<size_t>(std::max(1, logLen)), '\0');
        glGetProgramInfoLog(prog, logLen, nullptr, log.data());
        std::cerr << "[WebGL2] Program link failed (" << debugName << "):\n" << log << std::endl;
        glDeleteProgram(prog);
        return 0;
    }
    return prog;
}

// ============================================================================
// GLSL ES 3.00 Shaders (Ported 1:1 from WebGPU WGSL shaders)
// ============================================================================

const char* kMainVertexShader = R"GLSL(#version 300 es
precision highp float;
precision highp int;

layout(std140) uniform Uniforms {
    vec2 uViewport;
    float uGamma;
    float uTime;
    vec3 uLightPos;
    float uLightIntensity;
    vec4 uLightColor;
    vec4 uAmbientLight;
    vec4 uSceneAtmosphere;
    vec4 uSteadyLight;
    vec4 uCameraTransform;
    vec4 uCloudParams;
    vec4 uAccentMeta;
    vec4 uAccentPosRadius[6];
    vec4 uAccentColorPower[6];
    vec4 uAccentSpotParams[6];
};

layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUV;
layout(location = 2) in uint aColor;
layout(location = 3) in uint aMode;
layout(location = 4) in vec2 aPad;
layout(location = 5) in vec2 aLocalUV;

out vec2 vUV;
out vec4 vColor;
flat out uint vMode;
out vec2 vLocalPos;
flat out vec2 vHalfSize;
flat out float vRadius;
out vec2 vLocalUV;
out vec2 vWorldPos;

void main() {
    uint c = aColor;
    float r = float(c & 255u) / 255.0;
    float g = float((c >> 8u) & 255u) / 255.0;
    float b = float((c >> 16u) & 255u) / 255.0;
    float a = float((c >> 24u) & 255u) / 255.0;
    vColor = vec4(r, g, b, a);
    vUV = aUV;
    vMode = aMode;
    vLocalPos = aPad;
    vHalfSize = abs(aPad);
    vRadius = aUV.x;
    vLocalUV = aLocalUV;
    vWorldPos = aPos;

    vec2 vp = max(uViewport, vec2(1.0));
    float ndcX = (aPos.x / vp.x) * 2.0 - 1.0;
    float ndcY = 1.0 - (aPos.y / vp.y) * 2.0;
    gl_Position = vec4(ndcX, ndcY, 0.0, 1.0);
}
)GLSL";

const char* kMainFragmentShader = R"GLSL(#version 300 es
precision highp float;
precision highp int;

layout(std140) uniform Uniforms {
    vec2 uViewport;
    float uGamma;
    float uTime;
    vec3 uLightPos;
    float uLightIntensity;
    vec4 uLightColor;
    vec4 uAmbientLight;
    vec4 uSceneAtmosphere;
    vec4 uSteadyLight;
    vec4 uCameraTransform;
    vec4 uCloudParams;
    vec4 uAccentMeta;
    vec4 uAccentPosRadius[6];
    vec4 uAccentColorPower[6];
    vec4 uAccentSpotParams[6];
};

uniform sampler2D uFontTexture;
uniform sampler2D uRgbaTexture;
uniform sampler2D uBgTexture;
uniform sampler2D uCloudTexture;

in vec2 vUV;
in vec4 vColor;
flat in uint vMode;
in vec2 vLocalPos;
flat in vec2 vHalfSize;
flat in float vRadius;
in vec2 vLocalUV;
in vec2 vWorldPos;

out vec4 fragColor;

float evalShadowSdf(vec2 pos, vec2 baseHalf, float baseRad, float rawRad) {
    if (rawRad <= 0.05) {
        vec2 q = abs(pos) - baseHalf;
        float outsideDist = mix(max(q.x, q.y), length(max(q, vec2(0.0))), 0.30);
        return (q.x > 0.0 || q.y > 0.0) ? outsideDist : max(q.x, q.y);
    }
    vec2 q = abs(pos) - baseHalf + vec2(baseRad);
    return length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - baseRad;
}

vec2 toBoardSpace(vec2 screenPos) {
    if (uCameraTransform.w < 0.5) {
        return screenPos;
    }
    vec2 viewCenter = uViewport * 0.5;
    return uCameraTransform.yz + (screenPos - viewCenter) * uCameraTransform.x;
}

vec2 projectGoboUVBoard(vec2 boardPos, float zOffset) {
    vec2 vp = max(uViewport, vec2(1.0));
    vec2 toLight = uSteadyLight.xy - boardPos;
    float lDist = max(length(toLight), 1.0);
    vec2 rayDir = toLight / lDist;
    float slope = lDist / max(uSteadyLight.z, 120.0);
    return (boardPos + rayDir * (zOffset * slope)) / vp;
}

vec3 rainHash3(vec3 p) {
    vec3 q = fract(p * vec3(0.1031, 0.1030, 0.0973));
    q += dot(q, q.yxz + vec3(33.33));
    return fract((q.xxy + q.yxx) * q.zyx);
}

float evalCloudMaskAtProj(vec2 proj) {
    float cloudOpacity = clamp(uCloudParams.x, 0.0, 1.0);
    if (cloudOpacity <= 0.005) {
        return 1.0;
    }
    // Sky-scale overhead cloud swaths drifting along a single prevailing wind (no counter-scrolling smoke)
    float t = uTime * 0.0055;
    vec2 wind = vec2(0.88, 0.34);
    vec2 uvMain = proj * vec2(0.24, 0.19) + wind * t;
    vec2 uvBillow = proj * vec2(0.46, 0.39) + vec2(0.37, 0.61) + wind * (t * 1.24) + vec2(-0.16, 0.20) * (t * 0.15);
    // Hardware mip-LOD blur yields wide, soft 1km-altitude sun penumbrae at zero extra GPU cost
    float cMain = textureLod(uCloudTexture, uvMain, 3.4).r;
    float cBillow = textureLod(uCloudTexture, uvBillow, 2.6).r;
    float cloudDensity = cMain * 0.72 + cBillow * 0.28;
    // Slider scales both coverage (scattered cumulus -> broad overcast) and shadow depth
    float thresh = mix(0.60, 0.40, cloudOpacity);
    float cloudShadow = smoothstep(thresh - 0.17, thresh + 0.17, cloudDensity);
    return 1.0 - cloudShadow * mix(0.38, 0.88, cloudOpacity);
}

float goboHash11(float p) {
    return fract(sin(p * 127.1 + 311.7) * 43758.5453);
}

vec2 goboRainRunner(vec2 uv, float aspect, float cols, float rows, float speed, float t, float soft) {
    float gx = uv.x * cols * aspect;
    float colId = floor(gx);
    float h1 = goboHash11(colId * 13.7 + cols);
    float h2 = goboHash11(colId * 29.3 + cols * 2.1);
    float h3 = goboHash11(colId * 47.9 + rows * 3.3);
    float spd = speed * (0.55 + 0.85 * h1);
    float rawT = t * spd + h2 * 23.0;
    float slip = floor(rawT) + smoothstep(0.30, 0.92, fract(rawT));
    float yScroll = uv.y * rows - slip * 0.48 + h3 * 11.0;
    float rowId = floor(yScroll);
    float fy = fract(yScroll);
    float dropActive = (goboHash11(colId * 17.3 + rowId * 53.1 + cols * 3.7) >= 0.44) ? 1.0 : 0.0;
    float jitterX = (goboHash11(colId * 31.7 + rowId * 19.1) - 0.5) * 0.34;
    float wiggle = sin(uv.y * 26.0 + h1 * 6.2831853 + rowId * 2.3) * 0.11
                 + sin(uv.y * 57.0 + h2 * 6.2831853) * 0.045;
    float fx = fract(gx) - 0.5 - jitterX + wiggle;
    float sizeVar = 0.75 + 0.55 * goboHash11(colId * 41.3 + rowId * 11.7);
    float cellRatio = (cols * aspect) / max(rows, 0.5);
    float dyHead = (fy - 0.78) * cellRatio;
    float dHead = length(vec2(fx, dyHead * 0.74));
    float rainSoft = clamp(0.32 + soft * 0.68, 0.32, 1.0);
    float rDrop = (0.16 + 0.09 * rainSoft) * sizeVar;
    float pen = mix(0.14, 0.36, rainSoft);
    float outerM = 1.0 - smoothstep(max(0.001, rDrop - pen * 0.55), rDrop + pen, dHead);
    float innerH = smoothstep(rDrop * 0.15, rDrop * 0.92, dHead);
    float headRing = outerM * mix(0.28, 0.85, innerH);
    float dCaustic = length(vec2(fx, dyHead - rDrop * 0.24)) / max(rDrop * mix(0.85, 1.45, rainSoft), 0.02);
    float headCaustic = exp(-dCaustic * dCaustic * 2.2) * mix(0.82, 0.32, rainSoft);
    float wakeEnv = smoothstep(0.12, 0.72, fy) * (1.0 - smoothstep(0.73, 0.82, fy));
    float wakeCell = fract(fy * 6.5 + h3 * 7.0) - 0.5;
    float wakeD = length(vec2(fx * 2.0, wakeCell * 0.88));
    float wakeRing = (1.0 - smoothstep(0.05, 0.24 + pen * 0.65, wakeD)) * wakeEnv * 0.40;
    float wakeCaustic = exp(-wakeD * wakeD * mix(28.0, 10.0, rainSoft)) * wakeEnv * mix(0.38, 0.16, rainSoft);
    return vec2(max(headRing, wakeRing), max(headCaustic, wakeCaustic)) * dropActive;
}

vec2 goboStaticMicroDrops(vec2 uv, float aspect, float scale, float t, float soft) {
    vec2 p = vec2(uv.x * scale * aspect, uv.y * scale);
    vec2 id = floor(p);
    vec2 f = fract(p);
    float h1 = goboHash11(id.x * 19.3 + id.y * 47.1 + scale);
    float h2 = goboHash11(id.x * 37.7 + id.y * 13.9 + scale * 1.7);
    float h3 = goboHash11(id.x * 61.1 + id.y * 29.3);
    float isDrop = (h1 >= 0.50) ? 1.0 : 0.0;
    vec2 center = vec2(0.22 + 0.56 * h2, 0.22 + 0.56 * h3);
    vec2 dVec = f - center;
    float d = length(dVec);
    float life = 0.55 + 0.45 * sin(t * (0.14 + 0.22 * h1) + h2 * 6.2831853);
    float rainSoft = clamp(0.36 + soft * 0.64, 0.36, 1.0);
    float r = (0.11 + 0.14 * h3) * mix(0.85, 1.30, rainSoft) * mix(0.75, 1.0, life);
    float pen = mix(0.16, 0.40, rainSoft);
    float ring = (1.0 - smoothstep(max(0.001, r - pen * 0.5), r + pen, d)) * mix(0.35, 0.80, smoothstep(r * 0.15, r * 0.90, d));
    float dC = length(dVec - vec2(0.0, r * 0.18)) / max(r * mix(0.95, 1.55, rainSoft), 0.02);
    float caustic = exp(-dC * dC * 2.4) * mix(0.68, 0.22, rainSoft);
    float defocusFade = mix(0.85, 0.38, soft);
    return vec2(ring, caustic) * isDrop * life * defocusFade;
}

float goboRainGlassMod(vec2 uv, float aspect, float t, float soft) {
    vec2 r1 = goboRainRunner(uv, aspect, 30.0, 5.2, 0.62, t, soft);
    vec2 r2 = goboRainRunner(uv + vec2(0.37, 0.19), aspect, 48.0, 8.2, 0.44, t, soft);
    vec2 m1 = goboStaticMicroDrops(uv + vec2(0.13, 0.29), aspect, 44.0, t, soft);
    float shadow = clamp(max(r1.x, max(r2.x * 0.72, m1.x * 0.52)), 0.0, 1.0);
    float caustic = clamp(max(r1.y, max(r2.y * 0.68, m1.y * 0.48)), 0.0, 1.0);
    return clamp(1.0 - shadow * mix(0.38, 0.18, soft) + caustic * mix(0.30, 0.12, soft), 0.55, 1.32);
}

float evalGoboMaskBoard(vec2 boardPos, float zOffset, bool includeClouds) {
    float goboType = uSceneAtmosphere.x;
    float cloudOpacity = clamp(uCloudParams.x, 0.0, 1.0);
    if (goboType < 0.5 && (!includeClouds || cloudOpacity <= 0.005)) {
        return 1.0;
    }
    vec2 baseProj = projectGoboUVBoard(boardPos, zOffset);
    float refAspect = 16.0 / 9.0;
    float winAspect = uViewport.x / max(uViewport.y, 1.0);
    float fitScale = max(1.0, refAspect / max(winAspect, 0.01));
    vec2 gp = baseProj - vec2(0.5);
    vec2 iso = vec2(gp.x * winAspect * fitScale, gp.y * fitScale);
    vec2 proj = vec2(iso.x / refAspect, iso.y) + vec2(0.5);
    float aspect = refAspect;
    float soft = clamp(uSceneAtmosphere.y, 0.05, 1.0);

    float goboMask = 1.0;
    if (goboType >= 0.5 && goboType < 1.5) {
        // 1: Window Frame & Mullions
        float c = cos(0.46);
        float s = sin(0.46);
        vec2 p = proj - vec2(0.5);
        vec2 rp = vec2(p.x * c - p.y * s, p.x * s + p.y * c) + vec2(0.5);
        float pen = mix(0.014, 0.09, soft);
        float barX = abs(fract(rp.x * 2.15 + 0.12) - 0.5);
        float barY = abs(fract(rp.y * 1.65 + 0.20) - 0.5);
        float mx = smoothstep(0.065 - pen, 0.065 + pen, barX);
        float my = smoothstep(0.055 - pen, 0.055 + pen, barY);
        float frameDist = max(abs(rp.x - 0.5) * 1.15, abs(rp.y - 0.5) * 1.35);
        float outer = 1.0 - smoothstep(0.46 - pen * 1.5, 0.56 + pen * 1.5, frameDist);
        goboMask = clamp(mx * my * outer, 0.0, 1.0);
    } else if (goboType >= 1.5 && goboType < 2.5) {
        // 2: Venetian Blinds
        float pen = mix(0.025, 0.16, soft);
        vec2 p = proj - vec2(0.5);
        float slatCoord = dot(p, vec2(0.42, 0.91)) * 8.5;
        float slat = abs(fract(slatCoord) - 0.5);
        goboMask = smoothstep(0.18 - pen, 0.18 + pen, slat);
    } else if (goboType >= 13.5 && goboType < 14.5) {
        // 14: Neon Atelier Window
        float t = uTime;
        float pen = mix(0.008, 0.055, soft);
        float cA = cos(0.14);
        float sA = sin(0.14);
        vec2 p0 = proj - vec2(0.50);
        vec2 rp = vec2(p0.x * cA - p0.y * sA, p0.x * sA + p0.y * cA);
        vec2 ap = vec2(rp.x * aspect, rp.y);

        float halfW = 0.44 * aspect;
        float archSpringY = -0.10;
        float inRect = (1.0 - smoothstep(halfW - pen, halfW + pen, abs(ap.x)))
                     * (1.0 - smoothstep(0.46 - pen, 0.46 + pen, ap.y));
        float archDist = length(vec2(ap.x, min(ap.y - archSpringY, 0.0))) - halfW;
        float inArch = 1.0 - smoothstep(-pen, pen * 1.4, archDist);
        float winOpen = clamp(min(inRect, inArch), 0.0, 1.0);

        float mulV1 = smoothstep(max(0.002, 0.015 - pen * 0.5), 0.015 + pen, abs(abs(ap.x) - halfW * 0.36));
        float mulH1 = smoothstep(max(0.002, 0.017 - pen * 0.5), 0.017 + pen, abs(ap.y - archSpringY));
        float mulH2 = smoothstep(max(0.002, 0.013 - pen * 0.5), 0.013 + pen, abs(ap.y - 0.18));
        float frameIron = mulV1 * mulH1 * mulH2;

        vec2 stP = vec2(ap.x * 3.8 + sin(ap.y * 5.0 - t * 0.9) * 0.35, ap.y * 2.6 + t * 0.28);
        float steamRaw = (0.5 + 0.5 * sin(stP.x * 2.1 + stP.y * 1.4)) * (0.5 + 0.5 * cos(stP.x * 3.4 - stP.y * 2.3 + t * 0.5));
        float steamOcc = smoothstep(0.32, 0.86, steamRaw) * smoothstep(-0.12, 0.38, ap.y) * 0.34;

        float carPos = fract((ap.x + t * 0.26) * 0.34) - 0.5;
        float carBody = (1.0 - smoothstep(0.08, 0.14 + pen * 2.0, abs(carPos))) * smoothstep(0.05, 0.14, ap.y) * (1.0 - smoothstep(0.24, 0.36, ap.y));
        float pedPos = fract((ap.x - t * 0.09) * 0.95) - 0.5;
        float pedSil = (1.0 - smoothstep(0.04, 0.09 + pen * 2.0, abs(pedPos))) * smoothstep(0.20, 0.30, ap.y) * 0.55;
        float streetOcc = clamp(max(carBody * 0.52, pedSil), 0.0, 0.62);

        float rainMod = goboRainGlassMod(rp + vec2(0.5), aspect, t, soft);
        goboMask = clamp(mix(0.24, 1.0, winOpen) * mix(0.22, 1.0, frameIron) * rainMod * (1.0 - steamOcc) * (1.0 - streetOcc), 0.0, 1.38);
    } else if (goboType >= 14.5) {
        // 15: Transit Gantry
        float t = uTime;
        float pen = mix(0.008, 0.052, soft);
        float cG = cos(-0.24);
        float sG = sin(-0.24);
        vec2 p0 = proj - vec2(0.50);
        vec2 rp = vec2(p0.x * cG - p0.y * sG, p0.x * sG + p0.y * cG);

        float bandY = abs(rp.y);
        float chordTop = smoothstep(max(0.002, 0.024 - pen * 0.5), 0.024 + pen, abs(bandY - 0.24));
        float chordBot = smoothstep(max(0.002, 0.018 - pen * 0.5), 0.018 + pen, abs(bandY - 0.05));
        float inTruss = smoothstep(0.04, 0.06, bandY) * (1.0 - smoothstep(0.23, 0.25, bandY));
        float tx = fract(rp.x * 4.2) - 0.5;
        float ty = (bandY - 0.145) / 0.19;
        float diag1 = smoothstep(max(0.002, 0.042 - pen), 0.042 + pen * 1.5, abs(tx - ty));
        float diag2 = smoothstep(max(0.002, 0.042 - pen), 0.042 + pen * 1.5, abs(tx + ty));
        float trussX = mix(1.0, min(diag1, diag2), inTruss);

        float pipe1 = smoothstep(max(0.002, 0.014 - pen * 0.5), 0.014 + pen, abs(rp.y + 0.34));
        float pipe2 = smoothstep(max(0.002, 0.011 - pen * 0.5), 0.011 + pen, abs(rp.y + 0.38));
        vec2 valveP = vec2((rp.x - 0.22) * aspect, rp.y + 0.36);
        float vR = length(valveP);
        float vRim = smoothstep(max(0.002, 0.010 - pen * 0.4), 0.010 + pen, abs(vR - 0.058));
        float vSpoke = mix(smoothstep(max(0.002, 0.008 - pen * 0.4), 0.008 + pen, abs(sin(atan(valveP.y, valveP.x) * 2.0)) * max(vR, 0.001)), 1.0, smoothstep(0.055, 0.065, vR));
        float pipesMask = pipe1 * pipe2 * vRim * vSpoke;

        float canopyRib = mix(0.84, 1.0, smoothstep(0.012, 0.032 + pen, abs(fract(rp.x * 6.5) - 0.5)));
        float trainCycle = fract(t / 28.0);
        float passWindow = 0.08;
        float trainOcc = 0.0;
        if (trainCycle < passWindow) {
            float passU = trainCycle / passWindow;
            float trainHeadX = mix(-1.25, 2.35, passU);
            float relX = rp.x - trainHeadX;
            float inTrainLen = step(-1.15, relX) * step(relX, 0.0);
            float inTrackY = 1.0 - smoothstep(0.11, 0.15 + pen * 1.6, abs(rp.y - 0.02));
            float carSeg = fract(-relX * 3.4);
            float couplerGap = smoothstep(0.02, 0.10, carSeg) * (1.0 - smoothstep(0.90, 0.98, carSeg));
            float winSlotX = smoothstep(0.12, 0.22, carSeg) * (1.0 - smoothstep(0.78, 0.88, carSeg));
            float winSlotY = 1.0 - smoothstep(0.026, 0.044 + pen, abs(rp.y - 0.02));
            trainOcc = inTrainLen * inTrackY * couplerGap * (1.0 - winSlotX * winSlotY * 0.74) * 0.78;
        }

        float ventMask = 1.0 - smoothstep(0.10, 0.52, abs(rp.x + 0.34));
        float stWave = (0.5 + 0.5 * sin(rp.x * 11.0 + rp.y * 7.0 + t * 1.3)) * (0.5 + 0.5 * cos(rp.x * 6.5 - rp.y * 9.5 - t * 0.9));
        float steamOcc = ventMask * smoothstep(0.28, 0.85, stWave) * 0.36;

        goboMask = clamp(mix(0.20, 1.0, chordTop * chordBot * trussX * pipesMask) * canopyRib * (1.0 - trainOcc) * (1.0 - steamOcc), 0.0, 1.0);
    } else if (goboType >= 2.5) {
        // 3: Animated Tree Canopy (2-layer swaying branches & dappled foliage)
        float t = uTime;
        float gust = 0.62 + 0.38 * sin(t * 0.52 + sin(t * 0.23) * 1.4);

        vec2 sway1 = vec2(
            sin(t * 0.66) * 0.015 + sin(t * 1.48) * 0.0042,
            cos(t * 0.49) * 0.010 + sin(t * 1.19) * 0.0032
        ) * gust;
        vec2 flex1 = vec2(
            sin(proj.y * 7.2 + t * 1.80),
            cos(proj.x * 6.5 + t * 1.58)
        ) * (0.0030 * gust);
        vec2 uv1 = proj * vec2(1.12, 0.90) + sway1 + flex1;

        float c2 = cos(0.58);
        float s2 = sin(0.58);
        vec2 rp2 = vec2(proj.x * c2 - proj.y * s2, proj.x * s2 + proj.y * c2);
        vec2 sway2 = vec2(
            sin(t * 0.91 + 1.7) * 0.011 + sin(t * 2.28 + 0.6) * 0.0038,
            cos(t * 0.74 + 2.4) * 0.0085 + cos(t * 1.98) * 0.0028
        ) * gust;
        vec2 flex2 = vec2(
            cos(proj.x * 10.8 - t * 2.55),
            sin(proj.y * 10.2 + t * 2.25)
        ) * (0.0026 * gust);
        vec2 uv2 = rp2 * vec2(1.36, 1.16) + vec2(0.37, 0.61) + sway2 + flex2;

        float softT = clamp((soft - 0.05) / 0.95, 0.0, 1.0);
        float lodUpper = mix(1.55, 4.55, softT);
        float lodLower = mix(1.30, 4.25, softT);
        float lodFine  = mix(1.20, 4.00, softT);

        float upperOcc = textureLod(uCloudTexture, uv1, lodUpper).g;
        float lowerOcc = textureLod(uCloudTexture, uv2, lodLower).b;
        float fineOcc  = textureLod(uCloudTexture, uv2 * 1.48 - sway1 * 0.45, lodFine).a;

        float occ = clamp(max(upperOcc, lowerOcc * 0.88) + fineOcc * 0.22, 0.0, 1.0);
        float thresh = mix(0.42, 0.34, softT);
        float pen = mix(0.18, 0.42, softT);
        goboMask = 1.0 - smoothstep(thresh - pen, thresh + pen, occ);
    }

    if (includeClouds && cloudOpacity > 0.005) {
        goboMask *= evalCloudMaskAtProj(baseProj);
    }
    return goboMask;
}

float evalGoboMask(vec2 worldPos, float zOffset, bool includeClouds) {
    return evalGoboMaskBoard(toBoardSpace(worldPos), zOffset, includeClouds);
}

void main() {
    vec4 col = vColor;
    vec2 cardMicroNorm = vec2(0.0);
    float cardMicroAA = 1.0;
    uint baseMode = vMode & 15u;
    bool isSceneLit = (vMode & 16u) != 0u;

    if (baseMode == 1u || baseMode == 4u) {
        float alpha = textureLod(uFontTexture, vUV, 0.0).r;
        col = vec4(vColor.rgb, vColor.a * alpha);
    } else if (baseMode == 2u) {
        float outset = vUV.y;
        bool hasShadowVec = abs(vLocalUV.x) < 9000.0;
        float finalAlpha = 0.0;
        float contactFactor = 0.0;
        if (outset > 0.5) {
            vec2 baseHalf = max(vec2(0.0), vHalfSize - vec2(outset));
            float baseRad = min(vRadius, min(baseHalf.x, baseHalf.y));
            float sdf = evalShadowSdf(vLocalPos, baseHalf, baseRad, vRadius);
            float effOutset = outset;
            if (hasShadowVec) {
                float casterSdf = evalShadowSdf(vLocalPos + vLocalUV, baseHalf, baseRad, vRadius);
                contactFactor = 1.0 - smoothstep(0.0, max(5.0, outset * 1.6), max(0.0, casterSdf));
                effOutset = mix(outset, min(outset, 2.2), contactFactor * 0.72);
            }
            float innerSoft = effOutset * 0.35;
            float invSpan = 1.0 / (effOutset + innerSoft);
            float t = clamp((effOutset - sdf) * invSpan, 0.0, 1.0);
            float alpha = t * t * (3.0 - 2.0 * t);
            finalAlpha = vColor.a * alpha * (1.0 + contactFactor * 0.16);
        } else if (outset < -0.001) {
            float lw = -outset;
            vec2 effHalf = max(vec2(0.0), vHalfSize - vec2(1.0));
            float effRad = min(vRadius, min(effHalf.x, effHalf.y));
            vec2 q = abs(vLocalPos) - effHalf + vec2(effRad);
            float dist = length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - effRad;
            float aa = max(0.5, length(fwidth(vLocalPos)) * 0.5);
            float outerA = 1.0 - smoothstep(-aa, aa, dist);
            float innerA = smoothstep(-lw - aa, -lw + aa, dist);
            finalAlpha = vColor.a * outerA * innerA;
        } else {
            float skirt = (outset > 0.1) ? 1.0 : 0.0;
            vec2 effHalf = max(vec2(0.0), vHalfSize - vec2(skirt));
            float effRad = min(vRadius, min(effHalf.x, effHalf.y));
            vec2 q = abs(vLocalPos) - effHalf + vec2(effRad);
            float dist = length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - effRad;
            float aa = max(0.5, length(fwidth(vLocalPos)) * 0.5);
            finalAlpha = vColor.a * (1.0 - smoothstep(-aa, aa, dist));
        }
        vec3 shadowRgb = vColor.rgb;
        if (isSceneLit && outset > 0.5) {
            float gobo = evalGoboMask(vWorldPos, 0.0, true);
            float contactKeep = (hasShadowVec ? 0.48 : 0.25) * contactFactor;
            float dirScale = mix(0.28, 1.0, gobo);
            finalAlpha = clamp(finalAlpha * mix(dirScale, 1.0, contactKeep), 0.0, 0.92);
            shadowRgb = clamp(uAmbientLight.rgb * 0.18, vec3(0.0), vec3(0.16));
        }
        if (finalAlpha <= 0.001) {
            discard;
        }
        col = vec4(shadowRgb, finalAlpha);
    } else if (baseMode == 3u) {
        vec2 uvDeriv = fwidth(vLocalUV);
        vec2 sampleUV = vUV;
        float distortAmt = vLocalPos.x;
        if (distortAmt > 0.0001) {
            vec2 p = vUV * 120.0;
            float sVal = sin(p.x * 2.1 + p.y * 3.7) * cos(p.x * 1.3 - p.y * 2.9);
            float scratchBand = abs(sin(p.x * 0.4 + p.y * 0.9 + sVal * 1.2));
            if (scratchBand < 0.16) {
                float dFade = (0.16 - scratchBand) * distortAmt;
                vec2 gradDir = vec2(cos(p.y * 4.0), sin(p.x * 4.0));
                sampleUV += gradDir * dFade;
            }
        }
        vec4 tex = textureLod(uRgbaTexture, sampleUV, 0.0);
        col = tex * vColor;

        // Analytical subpixel-AA rounded card silhouette (matches WebGPU path)
        if ((vMode & 32u) != 0u) {
            float ru = float((vMode >> 8u) & 255u) / 510.0;
            float aspect = max(0.25, float((vMode >> 16u) & 255u) / 64.0);
            vec2 p = (vLocalUV - vec2(0.5)) * vec2(1.0, aspect);
            vec2 halfExt = vec2(0.5, 0.5 * aspect);
            vec2 q = abs(p) - halfExt + vec2(ru);
            float sdf = length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - ru;
            float aa = max(1e-5, length(uvDeriv * vec2(1.0, aspect)) * 0.70710678);
            float edgeAlpha = 1.0 - smoothstep(-aa * 0.65, aa * 0.65, sdf);
            if (edgeAlpha <= 0.002) {
                discard;
            }
            col.a *= edgeAlpha;
        }

        // Procedural GPU Card Stock & Wear Conditioning
        float cond = vLocalPos.y;
        if (cond > 0.05) {
            float stockIdx = floor(cond / 10.0);
            float wearLvl = cond - stockIdx * 10.0;

            if (stockIdx >= 0.9 && stockIdx < 1.9) {
                vec2 lUV = vLocalUV * vec2(515.0, 721.0);
                float fw = max(uvDeriv.x * 515.0, uvDeriv.y * 721.0);
                float aa = smoothstep(3.0, 0.75, fw);
                float sx = sin(lUV.x);
                float cx = cos(lUV.x);
                float sy = sin(lUV.y);
                float cy = cos(lUV.y);
                float linen = (sx * sy) * 0.015 * aa;
                col.rgb *= (1.0 + linen);
                cardMicroNorm = vec2(cx * sy * 0.36 + cx * 0.05, sx * cy * 0.36 + cy * 0.05) * aa;
                cardMicroAA = aa;
            } else if (stockIdx >= 1.9 && stockIdx < 2.9) {
                float ly = vLocalUV.y * 420.0;
                float lx = vLocalUV.x * 28.0;
                float aa = smoothstep(3.0, 0.75, uvDeriv.y * 420.0);
                float laid = (sin(ly) * 0.015 * aa) + (sin(lx) * 0.008);
                col.rgb *= (1.0 + laid);
                cardMicroNorm = vec2(cos(lx) * 0.05, cos(ly) * 0.16 * aa);
                cardMicroAA = aa;
            } else if (stockIdx >= 2.9 && stockIdx < 3.9) {
                vec2 tSeed = floor(vLocalUV * vec2(360.0, 504.0));
                float hX = fract(sin(dot(tSeed, vec2(12.9898, 78.233))) * 43758.5453) - 0.5;
                float hY = fract(sin(dot(tSeed, vec2(39.346, 11.135))) * 43758.5453) - 0.5;
                float aa = smoothstep(2.4, 0.6, max(uvDeriv.x * 360.0, uvDeriv.y * 504.0));
                col.rgb *= (1.0 + hX * 0.028 * aa);
                cardMicroNorm = vec2(hX, hY) * (0.14 * aa);
                cardMicroAA = aa;
            } else if (stockIdx >= 3.9 && stockIdx < 4.9) {
                float satinGrad = 1.0 - length(vLocalUV - vec2(0.5)) * 0.7;
                col.rgb *= (0.99 + 0.02 * satinGrad);
                vec2 pUV = vLocalUV * vec2(220.0, 308.0);
                cardMicroNorm = vec2(cos(pUV.x), sin(pUV.y)) * 0.025;
            } else if (stockIdx >= 5.9 && stockIdx < 6.9) {
                float fPhase = vLocalUV.x * 460.0 + vLocalUV.y * 90.0;
                float aa = smoothstep(3.0, 0.75, uvDeriv.x * 460.0);
                float brush = sin(fPhase) * 0.012 * aa;
                col.rgb *= (1.0 + brush);
                cardMicroNorm = vec2(cos(fPhase) * 0.14, cos(fPhase) * 0.03) * aa;
                cardMicroAA = aa;
            } else if (stockIdx >= 6.9 && stockIdx < 7.9) {
                vec2 fGrid = floor(vLocalUV * vec2(420.0, 588.0));
                vec2 pGrid = floor(vLocalUV * vec2(210.0, 294.0));
                float hX = fract(sin(dot(fGrid, vec2(12.9898, 78.233))) * 43758.5453) - 0.5;
                float hY = fract(sin(dot(fGrid, vec2(39.346, 11.135))) * 43758.5453) - 0.5;
                float pX = fract(sin(dot(pGrid, vec2(93.989, 67.345))) * 24634.6345) - 0.5;
                float aa = smoothstep(2.6, 0.65, max(uvDeriv.x * 420.0, uvDeriv.y * 588.0));
                float spark = (hX * abs(hX) * 0.22 + pX * 0.08) * aa;
                col.rgb *= (1.0 + spark);
                cardMicroNorm = vec2(hX + pX * 0.35, hY - pX * 0.35) * (0.46 * aa);
                cardMicroAA = aa;
            } else if (stockIdx >= 7.9 && stockIdx < 8.9) {
                vec2 bGrid = floor(vLocalUV * vec2(560.0, 784.0));
                float hX = fract(sin(dot(bGrid, vec2(12.9898, 78.233))) * 43758.5453) - 0.5;
                float hY = fract(sin(dot(bGrid, vec2(39.346, 11.135))) * 43758.5453) - 0.5;
                float aa = smoothstep(2.8, 0.70, max(uvDeriv.x * 560.0, uvDeriv.y * 784.0));
                float bLum = max(dot(col.rgb, vec3(0.299, 0.587, 0.114)), max(col.r, max(col.g, col.b)) * 0.78);
                float darkMask = 1.0 - smoothstep(0.18, 0.42, bLum);
                float speck = max(0.0, hX) * max(0.0, hX) * 0.085 * aa * darkMask;
                col.rgb += vec3(speck * 0.94, speck * 0.97, speck * 1.04);
                cardMicroNorm = vec2(hX, hY) * (0.36 * aa);
                cardMicroAA = aa;
            }

            if (wearLvl >= 0.8) {
                float dCenter = length((vLocalUV - vec2(0.5)) * vec2(1.0, 1.4));
                float vigStrength = (wearLvl >= 1.8) ? 0.24 : 0.12;
                float vignette = pow(clamp(dCenter, 0.0, 1.0), 2.2) * vigStrength;
                vec3 sepiaTint = vec3(1.0 - vignette * 0.35, 1.0 - vignette * 0.58, 1.0 - vignette * 0.88);
                col.rgb *= sepiaTint;
            }

            if (wearLvl >= 1.8) {
                float creaseDist = abs(vLocalUV.y - 0.44 - (vLocalUV.x - 0.5) * 0.18);
                if (creaseDist < 0.009) {
                    float fold = (1.0 - creaseDist / 0.009) * 0.05;
                    col.rgb *= (1.0 + fold);
                }
            }
        }
    } else if (baseMode == 6u) {
        vec4 tex = textureLod(uBgTexture, vUV, 0.0);
        col = tex * vColor;
    } else if (baseMode == 8u) {
        float depth = clamp(vUV.x, 0.0, 1.0);
        bool isSnow = (vUV.y >= 0.5);
        float d = length(vLocalPos);
        if (isSnow && depth < 0.75) {
            float ang = atan(vLocalPos.y, vLocalPos.x);
            float spin = (vUV.y - 1.0) * 6.2831853;
            float crystalMod = 1.0 + 0.13 * (1.0 - depth / 0.75) * cos(6.0 * (ang + spin));
            d = d / crystalMod;
        }
        float innerEdge = isSnow ? mix(0.32, 0.04, depth) : mix(0.42, 0.02, depth);
        float speck = smoothstep(1.0, innerEdge, d);
        if (speck <= 0.001) {
            discard;
        }
        float goboZ = mix(4.0, 96.0, depth);
        float goboHere = evalGoboMask(vWorldPos, goboZ, true);
        float lit = isSnow ? mix(0.46, 1.0, smoothstep(0.18, 0.82, goboHere))
                           : smoothstep(0.32, 0.78, goboHere);
        float a = speck * lit * vColor.a;
        if (a <= 0.001) {
            discard;
        }
        vec3 snowTint = isSnow ? mix(vColor.rgb * vec3(0.86, 0.91, 1.0), vColor.rgb, lit) : vColor.rgb;
        col = vec4(snowTint, a);
    } else if (baseMode == 9u) {
        float rainLevel = clamp(uSceneAtmosphere.z, 0.0, 1.0);
        if (rainLevel <= 0.004) {
            discard;
        }
        float rainDensity = rainLevel * (0.04 + 0.18 * rainLevel);
        vec2 vpSafe = max(uViewport, vec2(1.0));
        vec2 boardPos = toBoardSpace(vWorldPos);
        float invZoom = (uCameraTransform.w >= 0.5) ? uCameraTransform.x : 1.0;
        vec2 vanish = vpSafe * vec2(0.52, 0.44);
        vec2 rel = boardPos - vanish;
        float r = length(rel);
        float fadeOuter = max(240.0, min(vpSafe.x, vpSafe.y) * 0.48);
        float cFadeLin = smoothstep(52.0, fadeOuter, r);
        float centerFade = cFadeLin * cFadeLin;
        if (centerFade <= 0.002) {
            discard;
        }
        float ang = atan(rel.y, rel.x);
        float angNorm = ang * 0.15915494 + 0.5;
        float logR = log(max(r, 24.0));
        float tRain = uTime;

        float cardW = (uCloudParams.y > 8.0) ? uCloudParams.y : 96.0;
        float cardScale = clamp(cardW / 96.0, 0.35, 3.0);
        float streakSum = 0.0;
        for (int li = 0; li < 3; ++li) {
            float lf = float(li);
            float angCells = (li == 0) ? 40.0 : ((li == 1) ? 66.0 : 96.0);
            float radFreq = (li == 0) ? 3.4 : ((li == 1) ? 5.0 : 7.0);
            float fallSpeed = (li == 0) ? 14.5 : ((li == 1) ? 11.2 : 8.2);
            float baseHalfW = ((li == 0) ? 1.45 : ((li == 1) ? 1.00 : 0.70)) * cardScale;
            float layerOpacity = (li == 0) ? 0.46 : ((li == 1) ? 0.74 : 0.92);
            float layerDensity = (li == 0) ? 0.46 : ((li == 1) ? 0.66 : 0.86);

            float u = angNorm * angCells + lf * 17.31;
            float v = logR * radFreq + tRain * fallSpeed + lf * 9.73;
            float iu = floor(u);
            float iv = floor(v);
            float fu = fract(u);
            float fv = fract(v);

            vec3 h = rainHash3(vec3(iu, iv, lf * 13.7 + 1.0));
            if (h.z < rainDensity * layerDensity) {
                float hx = 0.18 + 0.64 * h.x;
                float halfWidthPx = max(0.65, baseHalfW * (0.70 + 0.60 * h.y) * max(1.0, invZoom * 0.85));
                float cellWidthPx = (6.2831853 * max(r, 24.0)) / angCells;
                float distPx = abs(fu - hx) * cellWidthPx;
                float wMask = smoothstep(halfWidthPx, halfWidthPx * 0.12, distPx);

                float streakLen = 0.16 + 0.24 * h.y;
                float headPos = 0.08 + 0.18 * h.x;
                float headMask = smoothstep(headPos - 0.04, headPos + 0.02, fv);
                float tailProg = clamp((fv - headPos) / max(streakLen, 0.04), 0.0, 1.0);
                float tailMask = (fv > headPos + streakLen) ? 0.0 : ((1.0 - tailProg) * (1.0 - tailProg));
                float headGlint = 0.75 + 0.65 * (1.0 - tailProg);
                streakSum += wMask * headMask * tailMask * headGlint * layerOpacity;
            }
        }

        if (streakSum <= 0.002) {
            discard;
        }
        vec2 dxyL = boardPos - uLightPos.xy;
        float refRL = max(300.0, max(vpSafe.x, vpSafe.y) * 0.62);
        float lFall = 1.0 / (1.0 + 1.15 * dot(dxyL, dxyL) / (refRL * refRL));
        float goboRain = evalGoboMaskBoard(boardPos, 48.0, true);
        float lightVis = mix(0.40, 1.0, clamp(lFall * mix(0.35, 1.0, goboRain), 0.0, 1.0));
        vec3 rainRgb = mix(vec3(0.78, 0.87, 0.97), uLightColor.rgb, 0.42);
        float visScale = mix(0.11, 0.30, sqrt(rainLevel)) * smoothstep(0.0, 0.04, rainLevel);
        float alpha = clamp(streakSum * centerFade * lightVis * visScale, 0.0, 0.38);
        if (alpha <= 0.002) {
            discard;
        }
        col = vec4(rainRgb, alpha);
    }

    if (isSceneLit && !(baseMode == 2u && vUV.y > 0.5)) {
        float darkness = uAmbientLight.w;
        float strength = uLightColor.w * uLightIntensity;
        vec2 litBoardPos = toBoardSpace(vWorldPos);
        vec2 dxy = litBoardPos - uLightPos.xy;
        float refR = max(300.0, max(uViewport.x, uViewport.y) * 0.62);
        float r2 = dot(dxy, dxy) / (refR * refR);
        float falloff = 1.0 / (1.0 + 1.25 * r2);
        float goboOnly = evalGoboMaskBoard(litBoardPos, (baseMode == 3u) ? 8.0 : 0.0, false);
        float cloudSun = evalCloudMaskAtProj(projectGoboUVBoard(litBoardPos, 0.0));
        float cloudShade = 1.0 - cloudSun;
        float gobo = goboOnly * cloudSun;
        float effFalloff = falloff * mix(0.18, 1.0, gobo);
        float baseAmb = 1.0 - darkness;
        float lightPool = (darkness * strength + (strength - 1.0) * 0.24) * effFalloff;
        float cloudDim = mix(1.0, mix(0.60, 0.90, clamp(darkness * 1.35, 0.0, 1.0)), cloudShade);
        float rawGain = clamp((baseAmb + lightPool) * cloudDim, 0.06, 1.45);
        float gain = rawGain;
        vec3 specHighlight = vec3(0.0);
        int accentCount = int(clamp(uAccentMeta.x + 0.5, 0.0, 6.0));
        vec3 accentDiffuse = vec3(0.0);
        vec3 accentSpec = vec3(0.0);

        if (baseMode == 3u) {
            gain = mix(1.0, rawGain, 0.65);

            float uCenter = vLocalUV.x - 0.5;
            float vCenter = vLocalUV.y - 0.5;
            float cond = vLocalPos.y;
            float stockIdx = floor(cond / 10.0);
            float wearVal = cond - stockIdx * 10.0;
            bool isPlastic = (stockIdx >= 4.9 && stockIdx < 5.9);
            bool isFoil = (stockIdx >= 5.9 && stockIdx < 6.9);
            bool isFrostedGold = (stockIdx >= 6.9 && stockIdx < 7.9);
            bool isObsidianPVC = (stockIdx >= 7.9 && stockIdx < 8.9);
            float baseCamber = (wearVal >= 0.5)
                ? ((wearVal >= 1.5) ? ((wearVal >= 2.5) ? 1.30 : 0.80) : 0.35)
                : 0.05;
            float camberScale = (isPlastic || isFrostedGold || isObsidianPVC) ? (baseCamber * 0.55) : baseCamber;

            float bL = smoothstep(0.018, 0.0, vLocalUV.x);
            float bR = smoothstep(0.982, 1.0, vLocalUV.x);
            float bT = smoothstep(0.013, 0.0, vLocalUV.y);
            float bB = smoothstep(0.987, 1.0, vLocalUV.y);
            bool isCoated = (stockIdx >= 0.9 && stockIdx < 1.9) || isPlastic || isFoil || isFrostedGold || isObsidianPVC;
            float bevelAmp = isCoated ? 0.22 : 0.09;

            float normX = -uCenter * (0.22 * camberScale) + cardMicroNorm.x + (bR - bL) * bevelAmp;
            float normY = -vCenter * (0.12 * camberScale) + cardMicroNorm.y + (bB - bT) * bevelAmp;
            vec3 cardNorm = normalize(vec3(normX, normY, 1.0));

            vec2 vpSafe = max(uViewport, vec2(1.0));
            float viewZ = max(900.0, max(vpSafe.x, vpSafe.y) * 1.15);
            vec3 viewDir = normalize(vec3((vpSafe * 0.5 - vWorldPos) * 0.42, viewZ));
            vec3 toLight = vec3(uLightPos.xy - vWorldPos, max(140.0, uLightPos.z));
            vec3 lightDir = normalize(toLight);
            vec3 halfDir = normalize(lightDir + viewDir);
            float nDotL = max(0.0, dot(cardNorm, lightDir));
            float nDotH = max(0.0, dot(cardNorm, halfDir));
            float nDotV = max(0.001, dot(cardNorm, viewDir));

            float omV = 1.0 - nDotV;
            float omV2 = omV * omV;
            float fresnel = 0.045 + 0.955 * omV2 * omV2 * omV;

            float wearRough = clamp(wearVal * 0.32, 0.0, 0.85);
            float wearGloss = 1.0 - wearRough * 0.48;

            float specPower = mix(48.0, 24.0, wearRough);
            float satinPower = 12.0;
            float satinMix = 0.20;
            float specScale = 0.18;
            float softboxScale = 0.036;
            float reliefShade = 0.07 * camberScale;
            vec3 specTint = uLightColor.rgb;

            if (stockIdx >= 0.9 && stockIdx < 1.9) {
                specPower = mix(115.0, 42.0, wearRough) * mix(0.55, 1.0, cardMicroAA);
                satinPower = 16.0;
                satinMix = 0.28;
                specScale = 0.46;
                softboxScale = 0.072;
                reliefShade = 0.09 + 0.06 * camberScale;
            } else if (stockIdx >= 1.9 && stockIdx < 2.9) {
                specPower = mix(24.0, 14.0, wearRough);
                satinPower = 8.0;
                satinMix = 0.35;
                specScale = 0.11;
                softboxScale = 0.018;
                reliefShade = 0.14 + 0.06 * camberScale;
            } else if (stockIdx >= 2.9 && stockIdx < 3.9) {
                specPower = mix(14.0, 9.0, wearRough);
                satinPower = 6.0;
                satinMix = 0.40;
                specScale = 0.06;
                softboxScale = 0.010;
                reliefShade = 0.15 + 0.06 * camberScale;
            } else if (stockIdx >= 3.9 && stockIdx < 4.9) {
                specPower = mix(72.0, 34.0, wearRough);
                satinPower = 14.0;
                satinMix = 0.24;
                specScale = 0.28;
                softboxScale = 0.055;
                reliefShade = 0.06 * camberScale;
            } else if (isPlastic) {
                specPower = mix(160.0, 70.0, wearRough);
                satinPower = 20.0;
                satinMix = 0.22;
                specScale = 0.56;
                softboxScale = 0.105;
                reliefShade = 0.05 * camberScale;
            } else if (isFoil) {
                float colLum = dot(col.rgb, vec3(0.299, 0.587, 0.114));
                float colMax = max(col.r, max(col.g, col.b));
                float colMin = min(col.r, min(col.g, col.b));
                float chroma = colMax - colMin;
                float warmOrder = smoothstep(0.02, 0.14, col.r - col.b) * smoothstep(-0.02, 0.08, col.g - col.b);
                float goldMask = clamp(smoothstep(0.08, 0.28, chroma) * warmOrder * smoothstep(0.18, 0.42, colLum), 0.0, 1.0);
                float paperSheen = mix(0.24, 0.62, smoothstep(0.16, 0.72, colLum));
                float foilWeight = mix(paperSheen, 1.22, goldMask);

                specPower = mix(115.0, 148.0, goldMask) * mix(1.0, 0.44, wearRough) * mix(0.65, 1.0, cardMicroAA);
                satinPower = 14.0;
                satinMix = mix(0.32, 0.52, goldMask);
                specScale = 0.72 * foilWeight;
                softboxScale = 0.125 * mix(0.45, 1.15, goldMask);
                reliefShade = 0.11 + 0.06 * camberScale;
                vec3 goldTint = vec3(1.0, 0.88, 0.62);
                vec3 cardMetal = mix(goldTint, max(col.rgb * 1.35, goldTint * 0.65), mix(0.35, 0.55, goldMask));
                specTint = uLightColor.rgb * cardMetal;
            } else if (isFrostedGold) {
                float colLum = dot(col.rgb, vec3(0.299, 0.587, 0.114));
                float overprintGlint = clamp(mix(0.32, 1.0, smoothstep(0.16, 0.52, colLum)) + fresnel * 0.65, 0.0, 1.15);
                specPower = mix(96.0, 42.0, wearRough) * mix(0.58, 1.0, cardMicroAA);
                satinPower = 11.0;
                satinMix = 0.56;
                specScale = 0.96 * overprintGlint;
                softboxScale = 0.092 * overprintGlint;
                reliefShade = 0.16 + 0.06 * camberScale;
                vec3 bullionGold = vec3(1.0, 0.90, 0.54);
                vec3 cardMetal = mix(bullionGold, max(col.rgb * 1.42, bullionGold * 0.72), 0.45);
                specTint = uLightColor.rgb * cardMetal;
            } else if (isObsidianPVC) {
                float colLum = dot(col.rgb, vec3(0.299, 0.587, 0.114));
                float colPeak = max(colLum, max(col.r, max(col.g, col.b)) * 0.78);
                float foilPip = smoothstep(0.24, 0.56, colPeak);
                specPower = mix(38.0, 138.0, foilPip) * mix(1.0, 0.50, wearRough) * mix(0.65, 1.0, cardMicroAA);
                satinPower = mix(8.5, 14.0, foilPip);
                satinMix = mix(0.65, 0.42, foilPip);
                specScale = mix(0.42, 0.90, foilPip);
                softboxScale = mix(0.048, 0.112, foilPip);
                reliefShade = 0.14 + 0.06 * camberScale;
                vec3 pvcSilver = vec3(0.86, 0.90, 0.96);
                vec3 pipMetal = max(col.rgb * 1.38, vec3(0.78));
                specTint = uLightColor.rgb * mix(pvcSilver, pipMetal, foilPip);
            }

            float specCrisp = pow(nDotH, specPower);
            float specSatin = pow(nDotH, satinPower) * satinMix;

            vec2 vuv = vWorldPos / vpSafe;
            vec2 luv = uLightPos.xy / vpSafe;
            float sbDist = length((vuv - mix(vec2(0.5, 0.35), luv, 0.65)) * vec2(0.85, 1.45));
            float softbox = exp(-sbDist * sbDist * 4.2) * softboxScale;

            float fresnelBoost = isFrostedGold ? 2.65 : (isFoil ? 2.4 : (isObsidianPVC ? 2.25 : 1.7));
            float specIntensity = ((specCrisp * (0.85 + fresnel * fresnelBoost) + specSatin) * specScale + softbox)
                                * wearGloss * strength * falloff;
            specHighlight = specTint * specIntensity;

            gain *= mix(1.0 - reliefShade, 1.0 + reliefShade, nDotL);

            if (accentCount > 0) {
                vec3 safeLightRGB = max(uLightColor.rgb, vec3(0.08));
                vec3 cardSpecBase = clamp(specTint / safeLightRGB, vec3(0.25), vec3(1.45));
                for (int ai = 0; ai < 6; ++ai) {
                    if (ai >= accentCount) break;
                    vec4 aPosR = uAccentPosRadius[ai];
                    vec4 aColP = uAccentColorPower[ai];
                    if (aPosR.w > 0.0 && aColP.w > 0.001) {
                        vec2 dxyA = litBoardPos - aPosR.xy;
                        float d2 = dot(dxyA, dxyA) * aPosR.w;
                        float att = (1.0 / (1.0 + 1.45 * d2)) * smoothstep(3.8, 0.20, d2);
                        vec4 aSpot = uAccentSpotParams[ai];
                        if (aSpot.w > 0.001) {
                            vec3 rayFromL = normalize(vec3(dxyA, -max(80.0, aPosR.z)));
                            vec3 spotAim3D = normalize(vec3(aSpot.xy * 0.65, -1.0));
                            float cone = smoothstep(aSpot.z, aSpot.w, dot(rayFromL, spotAim3D));
                            att *= cone * cone;
                        }
                        float aPow = aColP.w * att;
                        if (aPow > 0.002) {
                            vec3 lDirA = normalize(vec3(aPosR.xy - vWorldPos, max(80.0, aPosR.z)));
                            vec3 hDirA = normalize(lDirA + viewDir);
                            float nDotLA = max(0.0, dot(cardNorm, lDirA));
                            float nDotHA = max(0.0, dot(cardNorm, hDirA));
                            accentDiffuse += aColP.rgb * (aPow * (0.38 + 0.62 * nDotLA) * 0.36);
                            float sCrispA = pow(nDotHA, specPower);
                            float sSatinA = pow(nDotHA, satinPower) * satinMix;
                            float sIntA = (sCrispA * (0.85 + fresnel * fresnelBoost) + sSatinA) * specScale * wearGloss * aPow * 0.90;
                            accentSpec += (aColP.rgb * cardSpecBase) * sIntA;
                        }
                    }
                }
            }
        } else if (baseMode == 6u) {
            float lacquerLevel = vLocalPos.x;
            vec3 tableAccentNorm = vec3(0.0, 0.0, 1.0);
            float tableAccentSpecPow = 28.0;
            float tableAccentSpecScale = 0.06;
            if (lacquerLevel > 0.001) {
                vec3 toLight = vec3(uLightPos.xy - vWorldPos, max(120.0, uLightPos.z));
                vec3 lightDir = normalize(toLight);
                vec3 viewDir = vec3(0.0, 0.0, 1.0);
                vec3 halfDir = normalize(lightDir + viewDir);

                if (vLocalPos.y <= 0.05) {
                    float nDotH = max(0.0, halfDir.z);
                    float luma = dot(col.rgb, vec3(0.299, 0.587, 0.114));
                    float specPower = mix(96.0, 220.0, luma);
                    float specCrisp = pow(nDotH, specPower);
                    float specHalo = pow(nDotH, 14.0) * 0.18;
                    float fresnel = 0.05 + 0.95 * pow(1.0 - nDotH, 5.0);

                    vec2 vpSafe = max(uViewport, vec2(1.0));
                    vec2 vuv = vWorldPos / vpSafe;
                    vec2 luv = uLightPos.xy / vpSafe;
                    float sbDist = length((vuv - mix(vec2(0.5, 0.35), luv, 0.65)) * vec2(0.85, 1.55));
                    float softbox = exp(-sbDist * sbDist * 3.8) * mix(0.065, 0.125, luma);

                    float stoneSheen = (specCrisp * (0.95 + fresnel * 1.8) + specHalo) * 0.42 * strength * falloff * lacquerLevel
                                     + softbox * strength * lacquerLevel;
                    specHighlight = uLightColor.rgb * stoneSheen;
                    tableAccentSpecPow = 140.0;
                    tableAccentSpecScale = 0.42 * lacquerLevel;
                } else {
                    vec2 stepUV = vec2(1.0 / 2048.0, 1.0 / 2048.0);
                    vec3 sR = textureLod(uBgTexture, vUV + vec2(stepUV.x, 0.0), 0.0).rgb;
                    vec3 sL = textureLod(uBgTexture, vUV - vec2(stepUV.x, 0.0), 0.0).rgb;
                    vec3 sD = textureLod(uBgTexture, vUV + vec2(0.0, stepUV.y), 0.0).rgb;
                    vec3 sU = textureLod(uBgTexture, vUV - vec2(0.0, stepUV.y), 0.0).rgb;

                    vec3 lumaW = vec3(0.299, 0.587, 0.114);
                    float hR = dot(sR, lumaW);
                    float hL = dot(sL, lumaW);
                    float hD = dot(sD, lumaW);
                    float hU = dot(sU, lumaW);

                    float dX = hR - hL;
                    float dY = hD - hU;
                    float bumpStrength = vLocalPos.y;
                    vec3 bgNormal = normalize(vec3(-dX * bumpStrength, -dY * bumpStrength, 1.0));
                    tableAccentNorm = bgNormal;
                    tableAccentSpecPow = 36.0;
                    tableAccentSpecScale = 0.28 * lacquerLevel;

                    float nDotL = max(0.0, dot(bgNormal, lightDir));
                    float nDotH = max(0.0, dot(bgNormal, halfDir));

                    float specGloss = pow(nDotH, 36.0);
                    float specSatin = pow(nDotH, 10.0);
                    float lacquerSheen = (specGloss * 0.70 + specSatin * 0.30) * 0.25 * strength * falloff * lacquerLevel;
                    specHighlight = uLightColor.rgb * lacquerSheen;

                    gain *= mix(1.0, mix(0.90, 1.12, nDotL), clamp(lacquerLevel, 0.0, 1.0));
                }
            }
            float rainLevel = clamp(uSceneAtmosphere.z, 0.0, 1.0);
            if (rainLevel > 0.004) {
                float wetDensity = rainLevel * (0.16 + 0.84 * rainLevel);
                vec3 toLightW = vec3(uLightPos.xy - litBoardPos, max(120.0, uLightPos.z));
                vec3 lightDirW = normalize(toLightW);
                vec3 halfDirW = normalize(lightDirW + vec3(0.0, 0.0, 1.0));

                float absorbentW = 1.0 - smoothstep(0.15, 0.45, lacquerLevel);
                float glossFilmW = smoothstep(0.55, 0.85, lacquerLevel);
                float beadW = clamp(1.0 - absorbentW * 0.85 - glossFilmW * 0.45, 0.0, 1.0);
                float colLumaW = dot(col.rgb, vec3(0.299, 0.587, 0.114));

                float globalDamp = rainLevel * rainLevel;
                col.rgb *= (1.0 - globalDamp * mix(0.08, 0.13, absorbentW));
                float baseWetSheen = pow(max(0.0, halfDirW.z), 30.0) * 0.10 * globalDamp * (0.35 + 0.65 * glossFilmW) * strength * falloff;
                specHighlight += uLightColor.rgb * baseWetSheen;

                float dampSpot = 0.0;
                vec2 beadGrad = vec2(0.0);
                float beadMask = 0.0;
                float beadRimDark = 0.0;
                vec2 rippleGrad = vec2(0.0);
                float splashGlint = 0.0;
                float tRip = uTime;
                float cardW = (uCloudParams.y > 8.0) ? uCloudParams.y : 96.0;
                float cardScale = clamp(cardW / 96.0, 0.35, 3.0);

                for (int sc = 0; sc < 2; ++sc) {
                    float cellSz = ((sc == 1) ? 0.50 : 0.92) * cardW;
                    float speedR = (sc == 1) ? 0.32 : 0.21;
                    vec2 baseCell = floor(litBoardPos / cellSz);
                    float scOff = float(sc) * 31.7;

                    for (int oy = -1; oy <= 1; ++oy) {
                        for (int ox = -1; ox <= 1; ++ox) {
                            vec2 cid = baseCell + vec2(float(ox), float(oy));
                            vec3 h0 = rainHash3(vec3(cid, scOff + 1.0));
                            float cellSpeed = speedR * (0.55 + 1.20 * h0.x);
                            float cyc = tRip * cellSpeed + h0.z * 13.71;
                            float cycIdx = floor(cyc);
                            float age = fract(cyc);
                            vec3 h1 = rainHash3(vec3(cid + vec2(cycIdx * 1.37, cycIdx * 2.19), scOff + 5.0));
                            if (h1.z < wetDensity) {
                                vec3 h2 = rainHash3(vec3(cid * 1.73 + vec2(cycIdx * 2.41, cycIdx * 0.89), scOff + 19.0));
                                float sizeBias = h2.x * h2.x;
                                vec2 dropPos = (cid + vec2(0.16) + h1.xy * 0.68) * cellSz;
                                vec2 diff = litBoardPos - dropPos;
                                float dist = length(diff);
                                if (dist < cellSz * 0.48) {
                                    float splashDur = 0.032 + 0.028 * sizeBias;
                                    if (age < splashDur) {
                                        float sT = age / splashDur;
                                        float invCore = 0.36 / max(cardScale * cardScale * (0.55 + 0.90 * sizeBias), 0.15);
                                        float corePop = exp(-dist * dist * invCore) * (1.0 - sT);
                                        float crownR = sT * (3.8 + 5.2 * sizeBias) * cardScale;
                                        float crownRing = exp(-(dist - crownR) * (dist - crownR) * (0.60 / max(cardScale * cardScale, 0.2))) * (1.0 - sT) * (0.30 + 0.35 * sizeBias);
                                        splashGlint += (corePop + crownRing) * (0.55 + 0.65 * sizeBias);
                                    }
                                    if (absorbentW > 0.02) {
                                        float angD = atan(diff.y, diff.x);
                                        float organicWarp = 1.0 + 0.15 * sin(angD * 3.0 + h2.y * 6.283) + 0.08 * cos(angD * 5.0 - h2.z * 6.283);
                                        float maxSpotR = (0.026 + 0.095 * sizeBias) * cardW * (0.76 + 0.34 * colLumaW) * organicWarp;
                                        float spotR = maxSpotR * mix(0.42, 1.0, smoothstep(0.0, 0.09 + 0.06 * sizeBias, age));
                                        float dryStart = 0.22 + 0.32 * sizeBias;
                                        float dryFade = smoothstep(0.0, 0.02, age) * (1.0 - smoothstep(dryStart, 1.0, age));
                                        float spotDepth = 0.58 + 0.52 * sizeBias;
                                        float spot = (1.0 - smoothstep(spotR * 0.30, spotR, dist)) * dryFade * spotDepth;
                                        dampSpot = max(dampSpot, spot);
                                    }
                                    if (beadW > 0.02) {
                                        float beadDry = 0.30 + 0.35 * sizeBias;
                                        float beadFade = smoothstep(0.0, 0.03, age) * (1.0 - smoothstep(beadDry, 1.0, age));
                                        float beadR = (0.016 + 0.044 * sizeBias) * cardW * mix(1.0, 0.62, age);
                                        if (dist < beadR && beadFade > 0.005) {
                                            float uB = dist / max(beadR, 0.4);
                                            float dome = sqrt(max(0.0, 1.0 - uB * uB));
                                            vec2 dirB = diff / max(dist, 0.25);
                                            beadGrad += dirB * (uB / max(dome, 0.22)) * beadFade;
                                            beadMask = max(beadMask, smoothstep(1.0, 0.70, uB) * beadFade);
                                            beadRimDark = max(beadRimDark, smoothstep(0.55, 0.96, uB) * (1.0 - smoothstep(0.96, 1.02, uB)) * beadFade);
                                        }
                                    }
                                    float ripDur = 0.18 + 0.16 * h2.z;
                                    if (glossFilmW > 0.02 && age < ripDur) {
                                        float rAge = age / ripDur;
                                        float maxR = cellSz * (0.20 + 0.22 * sizeBias);
                                        float rad = rAge * maxR;
                                        float dRing = dist - rad;
                                        float ringEnv = exp(-dRing * dRing * (0.16 / max(cardScale * cardScale, 0.25)));
                                        float fade = smoothstep(0.0, 0.08, rAge) * (1.0 - rAge) * (1.0 - rAge);
                                        float wave = sin(dRing * (0.90 / max(cardScale, 0.45))) * ringEnv * fade;
                                        rippleGrad += (diff / max(dist, 0.5)) * wave * (0.65 + 0.55 * sizeBias);
                                    }
                                }
                            }
                        }
                    }
                }

                if (dampSpot > 0.001) {
                    col.rgb *= (1.0 - dampSpot * 0.24 * absorbentW);
                }
                if (beadMask > 0.001) {
                    vec3 beadNorm = normalize(vec3(-beadGrad.x * 0.85, -beadGrad.y * 0.85, 1.0));
                    float nDotHB = max(0.0, dot(beadNorm, halfDirW));
                    float beadSpec = (pow(nDotHB, 92.0) * 0.78 + pow(nDotHB, 18.0) * 0.14) * beadMask * beadW;
                    col.rgb *= (1.0 - beadRimDark * 0.18 * beadW);
                    vec3 beadTint = mix(vec3(0.88, 0.93, 1.0), uLightColor.rgb, 0.55);
                    specHighlight += beadTint * beadSpec * (0.45 + 0.55 * falloff) * strength;
                }
                float ripMag = length(rippleGrad);
                if (ripMag > 0.001 || splashGlint > 0.001) {
                    vec3 wetNorm = normalize(vec3(-rippleGrad.x * 1.15, -rippleGrad.y * 1.15, 1.0));
                    float nDotHW = max(0.0, dot(wetNorm, halfDirW));
                    float ripSpec = (pow(nDotHW, 72.0) * 0.52 + pow(nDotHW, 18.0) * 0.14) * clamp(ripMag * 1.3, 0.0, 1.0) * glossFilmW;
                    float ripRim = clamp(ripMag * 0.14, 0.0, 0.18) * glossFilmW;
                    float impactPop = splashGlint * mix(0.16, 0.26, 1.0 - absorbentW * 0.5);
                    vec3 wetTint = mix(vec3(0.84, 0.91, 1.0), uLightColor.rgb, 0.55);
                    specHighlight += wetTint * (ripSpec + ripRim + impactPop) * (0.45 + 0.55 * falloff) * strength;
                    tableAccentNorm = normalize(mix(tableAccentNorm, wetNorm, clamp(ripMag * 1.4, 0.0, 0.85)));
                    tableAccentSpecPow = max(tableAccentSpecPow, 72.0);
                    tableAccentSpecScale = max(tableAccentSpecScale, 0.42 * (0.35 + 0.65 * glossFilmW + 0.45 * beadW));
                }
            }
            if (accentCount > 0) {
                vec3 viewDirT = vec3(0.0, 0.0, 1.0);
                for (int ai = 0; ai < 6; ++ai) {
                    if (ai >= accentCount) break;
                    vec4 aPosR = uAccentPosRadius[ai];
                    vec4 aColP = uAccentColorPower[ai];
                    if (aPosR.w > 0.0 && aColP.w > 0.001) {
                        vec2 dxyA = litBoardPos - aPosR.xy;
                        float d2 = dot(dxyA, dxyA) * aPosR.w;
                        float att = (1.0 / (1.0 + 1.35 * d2)) * smoothstep(3.8, 0.20, d2);
                        vec4 aSpot = uAccentSpotParams[ai];
                        if (aSpot.w > 0.001) {
                            vec3 rayFromL = normalize(vec3(dxyA, -max(80.0, aPosR.z)));
                            vec3 spotAim3D = normalize(vec3(aSpot.xy * 0.65, -1.0));
                            float cone = smoothstep(aSpot.z, aSpot.w, dot(rayFromL, spotAim3D));
                            att *= cone * cone;
                        }
                        float aPow = aColP.w * att;
                        if (aPow > 0.002) {
                            vec3 lDirA = normalize(vec3(aPosR.xy - litBoardPos, max(80.0, aPosR.z)));
                            vec3 hDirA = normalize(lDirA + viewDirT);
                            float nDotLA = max(0.0, dot(tableAccentNorm, lDirA));
                            float nDotHA = max(0.0, dot(tableAccentNorm, hDirA));
                            accentDiffuse += aColP.rgb * (aPow * (0.42 + 0.58 * nDotLA) * 0.62);
                            float sA = (pow(nDotHA, tableAccentSpecPow) * 0.72 + pow(nDotHA, 12.0) * 0.28) * tableAccentSpecScale * aPow;
                            accentSpec += aColP.rgb * sA;
                        }
                    }
                }
            }
        }

        vec3 ambTint = mix(vec3(1.0), uAmbientLight.rgb * 2.1, clamp(darkness * 0.65 * (1.0 - effFalloff), 0.0, 0.65));
        vec3 cloudCoolTint = mix(vec3(1.0), vec3(0.90, 0.95, 1.04), cloudShade * 0.65);
        float lChroma = max(uLightColor.r, max(uLightColor.g, uLightColor.b))
                      - min(uLightColor.r, min(uLightColor.g, uLightColor.b));
        float tintWeight = mix(0.45, 0.72, smoothstep(0.18, 0.75, lChroma));
        vec3 tint = mix(ambTint, uLightColor.rgb, clamp(effFalloff * tintWeight * strength, 0.0, 1.0)) * cloudCoolTint;
        if (accentCount > 0) {
            vec3 baseLit = col.rgb * gain * tint + specHighlight * gobo;
            float accentGoboDiff = mix(0.16, 1.0, gobo);
            vec3 neonLit = col.rgb * (accentDiffuse * accentGoboDiff) + accentSpec * gobo;
            vec3 combined = baseLit + neonLit;
            vec3 excess = max(combined - vec3(0.85), vec3(0.0));
            vec3 mapped = combined / (vec3(1.0) + excess * 0.62);
            col = vec4(clamp(mapped, vec3(0.0), vec3(1.0)), col.a);
        } else {
            col = vec4(clamp(col.rgb * gain * tint + specHighlight * gobo, vec3(0.0), vec3(1.0)), col.a);
        }
    }

    if (uGamma > 1.05) {
        fragColor = vec4(pow(col.rgb, vec3(uGamma)), col.a);
    } else {
        fragColor = col;
    }
}
)GLSL";

const char* kFullscreenVertexShader = R"GLSL(#version 300 es
precision highp float;
out vec2 vUV;
void main() {
    float x = float((gl_VertexID << 1) & 2) * 2.0 - 1.0;
    float y = float(gl_VertexID & 2) * 2.0 - 1.0;
    gl_Position = vec4(x, y, 0.0, 1.0);
    vUV = vec2(x * 0.5 + 0.5, y * 0.5 + 0.5);
}
)GLSL";

const char* kShadowCompositeFragmentShader = R"GLSL(#version 300 es
precision highp float;
uniform sampler2D uShadowTex;
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec4 s = texture(uShadowTex, vUV);
    if (s.a <= 0.001) {
        discard;
    }
    fragColor = s;
}
)GLSL";

const char* kPassthroughFragmentShader = R"GLSL(#version 300 es
precision highp float;
uniform sampler2D uSceneTex;
in vec2 vUV;
out vec4 fragColor;
void main() {
    fragColor = texture(uSceneTex, vUV);
}
)GLSL";

const char* kSharpBilinearFragmentShader = R"GLSL(#version 300 es
precision highp float;
uniform sampler2D uSceneTex;
uniform vec2 uTexSize;
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec2 texSize = max(uTexSize, vec2(1.0));
    vec2 pixel = vUV * texSize;
    vec2 seam = floor(pixel + vec2(0.5));
    vec2 dudv = max(fwidth(pixel), vec2(0.0001));
    vec2 snapped = seam + clamp((pixel - seam) / dudv, vec2(-0.5), vec2(0.5));
    fragColor = texture(uSceneTex, snapped / texSize);
}
)GLSL";

const char* kBlurFragmentShader = R"GLSL(#version 300 es
precision highp float;
uniform sampler2D uSrcTex;
uniform vec2 uDirection;
uniform float uDimFactor;
in vec2 vUV;
out vec4 fragColor;
void main() {
    // 9-tap separable Gaussian blur
    vec4 acc = texture(uSrcTex, vUV) * 0.2270270270;
    acc += texture(uSrcTex, vUV + uDirection * 1.3846153846) * 0.3162162162;
    acc += texture(uSrcTex, vUV - uDirection * 1.3846153846) * 0.3162162162;
    acc += texture(uSrcTex, vUV + uDirection * 3.2307692308) * 0.0702702703;
    acc += texture(uSrcTex, vUV - uDirection * 3.2307692308) * 0.0702702703;
    fragColor = vec4(acc.rgb * uDimFactor, 1.0);
}
)GLSL";

// Top-left UV origin vertex shader matching WGSL PostFX convention (vUV.y = 0 at top, 1 at bottom)
const char* kPostFxVertexShader = R"GLSL(#version 300 es
precision highp float;
out vec2 vUV;
void main() {
    float x = float((gl_VertexID << 1) & 2) * 2.0 - 1.0;
    float y = float(gl_VertexID & 2) * 2.0 - 1.0;
    gl_Position = vec4(x, y, 0.0, 1.0);
    vUV = vec2(x * 0.5 + 0.5, 0.5 - y * 0.5);
}
)GLSL";

const char* kPostFxFragmentPreamble = R"GLSL(#version 300 es
precision highp float;
precision highp int;

layout(std140) uniform PostFxUniforms {
    float u0;
    float u1;
    float u2;
    float u3;
    float intensity;
    float param1;
    float param2;
    float time;
    float width;
    float height;
    float texel_x;
    float texel_y;
} ufx;

uniform sampler2D uSceneTex;

in vec2 vUV;
out vec4 fragColor;

bool es_bool(float x) {
    return x != 0.0;
}

float es_mod(float a, float b) {
    if (b == 0.0) { return 0.0; }
    return a - b * floor(a / b);
}

float hypot(float x, float y) {
    return length(vec2(x, y));
}

float atan2(float y, float x) {
    return atan(y, x);
}

float es_hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.x, p.y, p.x) * 0.1031);
    p3 = p3 + dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float noise2d(float x, float y) {
    vec2 i = floor(vec2(x, y));
    vec2 f = fract(vec2(x, y));
    vec2 u = f * f * (3.0 - 2.0 * f);
    float a = es_hash12(i + vec2(0.0, 0.0));
    float b = es_hash12(i + vec2(1.0, 0.0));
    float c = es_hash12(i + vec2(0.0, 1.0));
    float d = es_hash12(i + vec2(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

float fbm(float x_in, float y_in, float octaves_in) {
    float val = 0.0;
    float amp = 0.5;
    float x = x_in;
    float y = y_in;
    int octs = clamp(int(octaves_in), 1, 8);
    for (int i = 0; i < 8; i = i + 1) {
        if (i >= octs) { break; }
        val = val + amp * noise2d(x, y);
        x = x * 2.03 + 1.7;
        y = y * 2.03 + 9.2;
        amp = amp * 0.5;
    }
    return val;
}

vec4 sample_scene(vec2 uv) {
    vec2 c = clamp(uv, vec2(0.0), vec2(1.0));
    return textureLod(uSceneTex, vec2(c.x, 1.0 - c.y), 0.0);
}

float sample_r(float u, float v) {
    return sample_scene(vec2(u, v)).r;
}

float sample_g(float u, float v) {
    return sample_scene(vec2(u, v)).g;
}

float sample_b(float u, float v) {
    return sample_scene(vec2(u, v)).b;
}

float sample_lum(float u, float v) {
    vec3 c = sample_scene(vec2(u, v)).rgb;
    return dot(c, vec3(0.299, 0.587, 0.114));
}

float bayer4x4(float px, float py) {
    int ix = int(es_mod(floor(px), 4.0));
    int iy = int(es_mod(floor(py), 4.0));
    int idx = iy * 4 + ix;
    float m[16] = float[16](
         0.0,  8.0,  2.0, 10.0,
        12.0,  4.0, 14.0,  6.0,
         3.0, 11.0,  1.0,  9.0,
        15.0,  7.0, 13.0,  5.0
    );
    return (m[idx] + 0.5) / 16.0;
}
)GLSL";

// Lightweight WGSL -> GLSL ES 3.00 translator for SolEngine PostFX shaders
// (handles both built-in filters and Eatscript-transpiled PostFX WGSL).
std::string trimCopy(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    size_t e = s.size();
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

void replaceAllStr(std::string& s, const std::string& from, const std::string& to) {
    if (from.empty()) return;
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
}

void replaceWholeWord(std::string& s, const std::string& from, const std::string& to) {
    if (from.empty()) return;
    auto isId = [](char c) {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
    };
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        const bool leftOk = (pos == 0) || !isId(s[pos - 1]);
        const bool rightOk = (pos + from.size() >= s.size()) || !isId(s[pos + from.size()]);
        if (leftOk && rightOk) {
            s.replace(pos, from.size(), to);
            pos += to.size();
        } else {
            pos += from.size();
        }
    }
}

std::string mapWgslType(const std::string& t) {
    std::string r = trimCopy(t);
    if (r == "f32") return "float";
    if (r == "i32") return "int";
    if (r == "u32") return "uint";
    if (r == "bool") return "bool";
    if (r == "vec2<f32>") return "vec2";
    if (r == "vec3<f32>") return "vec3";
    if (r == "vec4<f32>") return "vec4";
    return r;
}

// Rewrites WGSL select(falseVal, trueVal, cond) -> ((cond) ? (trueVal) : (falseVal))
std::string rewriteWgslSelect(const std::string& src) {
    std::string out = src;
    auto isId = [](char c) {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
    };
    size_t searchPos = 0;
    while (true) {
        size_t pos = out.find("select(", searchPos);
        if (pos == std::string::npos) break;
        if (pos > 0 && isId(out[pos - 1])) {
            searchPos = pos + 7;
            continue;
        }
        size_t startArgs = pos + 7;
        int depth = 1;
        size_t i = startArgs;
        std::vector<size_t> commas;
        while (i < out.size() && depth > 0) {
            if (out[i] == '(') ++depth;
            else if (out[i] == ')') {
                --depth;
                if (depth == 0) break;
            } else if (out[i] == ',' && depth == 1) {
                commas.push_back(i);
            }
            ++i;
        }
        if (depth != 0 || commas.size() != 2) {
            searchPos = pos + 7;
            continue;
        }
        std::string a0 = rewriteWgslSelect(trimCopy(out.substr(startArgs, commas[0] - startArgs)));
        std::string a1 = rewriteWgslSelect(trimCopy(out.substr(commas[0] + 1, commas[1] - commas[0] - 1)));
        std::string cond = rewriteWgslSelect(trimCopy(out.substr(commas[1] + 1, i - commas[1] - 1)));
        std::string repl = "((" + cond + ") ? (" + a1 + ") : (" + a0 + "))";
        out.replace(pos, (i + 1) - pos, repl);
        searchPos = pos + repl.size();
    }
    return out;
}

std::string inferGlslType(const std::string& rhs, const std::unordered_map<std::string, std::string>& varTypes) {
    std::string r = trimCopy(rhs);
    if (r.find("vec2[") == 0) {
        size_t rb = r.find(']');
        if (rb != std::string::npos) return r.substr(0, rb + 1);
    }
    if (r.find("vec4(") == 0 || r.find("sample_scene(") == 0) {
        if (r.find(".rgb") != std::string::npos) return "vec3";
        if (r.find(".xy") != std::string::npos) return "vec2";
        if (r.find(".r") != std::string::npos || r.find(".g") != std::string::npos ||
            r.find(".b") != std::string::npos || r.find(".a") != std::string::npos) {
            return "float";
        }
        return "vec4";
    }
    if (r.find("vec3(") != std::string::npos || r.find(".rgb") != std::string::npos ||
        r.find("crt_tex(") == 0 || r.find("crt_hsl2rgb(") == 0 || r.find("crt_rgb_distort(") == 0 ||
        r.find("K.xyz") != std::string::npos || r.find("K.www") != std::string::npos) {
        if (r.find("dot(") == 0 || r.find("length(") == 0) return "float";
        return "vec3";
    }
    if (r.find("vec2(") != std::string::npos || r.find("vUV") != std::string::npos) {
        if (r.find("dot(") == 0 || r.find("length(") == 0 || r.find("vUV.x") != std::string::npos ||
            r.find("vUV.y") != std::string::npos || r.find("crt_rnd(") != std::string::npos ||
            r.find("real_rnd(") != std::string::npos) {
            return "float";
        }
        return "vec2";
    }
    if (r.find("||") != std::string::npos || r.find("&&") != std::string::npos) {
        if (r.find('?') == std::string::npos) return "bool";
    }
    // Check if RHS starts with or directly references a known vector variable
    auto isId = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; };
    size_t tokEnd = 0;
    while (tokEnd < r.size() && isId(r[tokEnd])) ++tokEnd;
    if (tokEnd > 0) {
        std::string head = r.substr(0, tokEnd);
        auto it = varTypes.find(head);
        if (it != varTypes.end()) {
            // If indexed with scalar swizzle (.x/.y/.z/.w/.r/.g/.b/.a), result is float
            if (tokEnd + 1 < r.size() && r[tokEnd] == '.') {
                size_t swEnd = tokEnd + 1;
                while (swEnd < r.size() && isId(r[swEnd])) ++swEnd;
                size_t swLen = swEnd - (tokEnd + 1);
                if (swLen == 1) return "float";
                if (swLen == 2) return "vec2";
                if (swLen == 3) return "vec3";
                if (swLen == 4) return "vec4";
            }
            return it->second;
        }
    }
    // Check parenthesized expression starting with known vector var, e.g. "(uv - ...)"
    if (!r.empty() && r[0] == '(') {
        size_t p = 1;
        while (p < r.size() && std::isspace(static_cast<unsigned char>(r[p]))) ++p;
        size_t pe = p;
        while (pe < r.size() && isId(r[pe])) ++pe;
        if (pe > p) {
            auto it = varTypes.find(r.substr(p, pe - p));
            if (it != varTypes.end()) return it->second;
        }
    }
    return "float";
}

std::string translatePostFxWgslToGlsl(const std::string& wgslSource) {
    // 1. Strip the shared PostFX preamble (everything through bayer4x4)
    size_t bodyStart = 0;
    size_t bayerPos = wgslSource.find("fn bayer4x4(");
    if (bayerPos != std::string::npos) {
        size_t closeBrace = wgslSource.find('}', bayerPos);
        if (closeBrace != std::string::npos) {
            bodyStart = closeBrace + 1;
        }
    } else {
        size_t fragPos = wgslSource.find("@fragment");
        if (fragPos != std::string::npos) bodyStart = fragPos;
    }

    std::string body = wgslSource.substr(bodyStart);

    // 2. Normalize WGSL syntax constructs to GLSL ES 3.00
    replaceAllStr(body, "in.uv", "vUV");
    replaceAllStr(body, "array<vec2<f32>, 12>", "vec2[12]");
    replaceAllStr(body, "vec2<f32>", "vec2");
    replaceAllStr(body, "vec3<f32>", "vec3");
    replaceAllStr(body, "vec4<f32>", "vec4");
    replaceWholeWord(body, "f32", "float");
    replaceWholeWord(body, "i32", "int");
    replaceWholeWord(body, "u32", "uint");
    body = rewriteWgslSelect(body);

    // Avoid GLSL built-in function name collision for local variable `step` (used in realism filter)
    if (body.find("let step =") != std::string::npos || body.find("var step =") != std::string::npos) {
        replaceAllStr(body, "let step =", "let pf_step =");
        replaceAllStr(body, "var step =", "var pf_step =");
        replaceAllStr(body, "step.x", "pf_step.x");
        replaceAllStr(body, "step.y", "pf_step.y");
    }

    // 3. Process line-by-line to convert function signatures, let/var declarations, for loops, and fs_main returns
    std::istringstream iss(body);
    std::ostringstream out;
    out << kPostFxFragmentPreamble << "\n";

    std::unordered_map<std::string, std::string> varTypes;
    bool inFsMain = false;
    int braceDepth = 0;
    std::string line;

    while (std::getline(iss, line)) {
        std::string trimmed = trimCopy(line);
        if (trimmed == "@fragment") {
            continue;
        }

        // Function signature: fn name(args) -> retType {
        if (trimmed.rfind("fn ", 0) == 0) {
            varTypes.clear();
            if (trimmed.find("fn fs_main(") != std::string::npos) {
                inFsMain = true;
                braceDepth = 1;
                out << "void main() {\n";
                continue;
            }
            size_t lp = trimmed.find('(');
            size_t rp = trimmed.find(')', lp);
            size_t arrow = trimmed.find("->", rp);
            size_t lb = trimmed.find('{', arrow);
            if (lp != std::string::npos && rp != std::string::npos && arrow != std::string::npos && lb != std::string::npos) {
                std::string fnName = trimCopy(trimmed.substr(3, lp - 3));
                std::string rawParams = trimCopy(trimmed.substr(lp + 1, rp - lp - 1));
                std::string retType = mapWgslType(trimmed.substr(arrow + 2, lb - (arrow + 2)));

                std::ostringstream glslParams;
                if (!rawParams.empty()) {
                    std::istringstream pss(rawParams);
                    std::string param;
                    bool first = true;
                    while (std::getline(pss, param, ',')) {
                        size_t colon = param.find(':');
                        if (colon != std::string::npos) {
                            std::string pName = trimCopy(param.substr(0, colon));
                            std::string pType = mapWgslType(param.substr(colon + 1));
                            varTypes[pName] = pType;
                            if (!first) glslParams << ", ";
                            glslParams << pType << " " << pName;
                            first = false;
                        }
                    }
                }
                inFsMain = false;
                braceDepth = 1;
                out << retType << " " << fnName << "(" << glslParams.str() << ") {\n";
                continue;
            }
        }

        // Track brace depth
        for (char c : trimmed) {
            if (c == '{') ++braceDepth;
            else if (c == '}') --braceDepth;
        }
        if (inFsMain && braceDepth <= 0) {
            inFsMain = false;
        }

        // Convert for (var i: int = ...; ...) -> for (int i = ...; ...)
        if (trimmed.rfind("for (", 0) == 0 && trimmed.find("var ") != std::string::npos) {
            size_t vPos = line.find("var ");
            size_t colon = line.find(':', vPos);
            size_t eq = line.find('=', colon);
            if (vPos != std::string::npos && colon != std::string::npos && eq != std::string::npos) {
                std::string vName = trimCopy(line.substr(vPos + 4, colon - (vPos + 4)));
                std::string vType = mapWgslType(line.substr(colon + 1, eq - (colon + 1)));
                varTypes[vName] = vType;
                line.replace(vPos, eq - vPos, vType + " " + vName + " ");
            }
            out << line << "\n";
            continue;
        }

        // Convert `_ = expr;` -> `expr;`
        if (trimmed.rfind("_ = ", 0) == 0) {
            size_t pos = line.find("_ = ");
            if (pos != std::string::npos) line.erase(pos, 4);
            out << line << "\n";
            continue;
        }

        // Convert `return expr;` inside fs_main -> `fragColor = expr; return;`
        if (inFsMain && trimmed.rfind("return ", 0) == 0) {
            size_t pos = line.find("return ");
            size_t semi = line.rfind(';');
            if (pos != std::string::npos && semi != std::string::npos && semi > pos + 7) {
                std::string indentStr = line.substr(0, pos);
                std::string retExpr = trimCopy(line.substr(pos + 7, semi - (pos + 7)));
                out << indentStr << "fragColor = " << retExpr << "; return;\n";
                continue;
            }
        }

        // Convert `let` / `var` declarations
        if (trimmed.rfind("let ", 0) == 0 || trimmed.rfind("var ", 0) == 0) {
            size_t kwPos = line.find(trimmed.rfind("let ", 0) == 0 ? "let " : "var ");
            std::string indentStr = line.substr(0, kwPos);
            size_t eqPos = line.find('=', kwPos + 4);
            if (eqPos != std::string::npos) {
                std::string lhs = trimCopy(line.substr(kwPos + 4, eqPos - (kwPos + 4)));
                std::string rhs = trimCopy(line.substr(eqPos + 1));
                std::string vName, vType;
                size_t colon = lhs.find(':');
                if (colon != std::string::npos) {
                    vName = trimCopy(lhs.substr(0, colon));
                    vType = mapWgslType(lhs.substr(colon + 1));
                } else {
                    vName = lhs;
                    vType = inferGlslType(rhs, varTypes);
                }
                varTypes[vName] = vType;
                // Handle GLSL array declaration syntax: `vec2 offsets[12] = vec2[12](...`
                if (vType.find('[') != std::string::npos) {
                    size_t lb = vType.find('[');
                    std::string elemType = vType.substr(0, lb);
                    std::string arrSpec = vType.substr(lb);
                    out << indentStr << elemType << " " << vName << arrSpec << " = " << rhs << "\n";
                } else {
                    out << indentStr << vType << " " << vName << " = " << rhs << "\n";
                }
                continue;
            }
        }

        out << line << "\n";
    }

    return out.str();
}

// ============================================================================
// WebGL2 Batch Render Backend
// ============================================================================

class WebGLBatchBackend final : public IBatchRenderBackend {
public:
    ~WebGLBatchBackend() override {
        shutdown();
    }

    bool initialize(void* /*windowHandle*/, uint32_t width, uint32_t height) override {
        width_ = std::max(1u, width);
        height_ = std::max(1u, height);

        EmscriptenWebGLContextAttributes attrs;
        emscripten_webgl_init_context_attributes(&attrs);
        attrs.majorVersion = 2;
        attrs.minorVersion = 0;
        attrs.alpha = EM_FALSE;
        attrs.depth = EM_FALSE;
        attrs.stencil = EM_FALSE;
        attrs.antialias = EM_TRUE;
        attrs.preserveDrawingBuffer = EM_FALSE;
        attrs.powerPreference = EM_WEBGL_POWER_PREFERENCE_HIGH_PERFORMANCE;
        attrs.enableExtensionsByDefault = EM_TRUE;

        ctx_ = emscripten_webgl_create_context("#canvas", &attrs);
        if (ctx_ <= 0) {
            std::cerr << "[WebGL2] Failed to create WebGL2 context on #canvas (err=" << ctx_ << ")" << std::endl;
            ctx_ = 0;
            return false;
        }
        if (emscripten_webgl_make_context_current(ctx_) != EMSCRIPTEN_RESULT_SUCCESS) {
            std::cerr << "[WebGL2] Failed to make WebGL2 context current." << std::endl;
            emscripten_webgl_destroy_context(ctx_);
            ctx_ = 0;
            return false;
        }

        GLint maxTex = 0;
        GLint maxSamples = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTex);
        glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
        maxSamples_ = static_cast<uint32_t>(std::max(0, maxSamples));
        lowCapabilityHardware_ = (maxSamples_ < 4 || maxTex < 4096);

        const char* rendererStr = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        const char* versionStr = reinterpret_cast<const char*>(glGetString(GL_VERSION));
        std::cout << "[WebGL2] Initialized: " << (versionStr ? versionStr : "WebGL2")
                  << " | Renderer: " << (rendererStr ? rendererStr : "unknown")
                  << " | MaxTex=" << maxTex << " MaxSamples=" << maxSamples_ << std::endl;

        if (!initPrograms()) {
            shutdown();
            return false;
        }
        initBuffers();
        initTextures();

        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        applyCurrentBlendMode();

        ensureSceneFbo();
        return true;
    }

    void shutdown() override {
        if (ctx_ <= 0) return;
        emscripten_webgl_make_context_current(ctx_);

        releaseSceneFbo();
        releaseShadowFbo();
        releaseBlurFbo();

        if (fontTex_) { glDeleteTextures(1, &fontTex_); fontTex_ = 0; }
        if (rgbaTex_) { glDeleteTextures(1, &rgbaTex_); rgbaTex_ = 0; }
        if (bgTex_) { glDeleteTextures(1, &bgTex_); bgTex_ = 0; }
        if (cloudTex_) { glDeleteTextures(1, &cloudTex_); cloudTex_ = 0; }

        if (vbo_) { glDeleteBuffers(1, &vbo_); vbo_ = 0; }
        if (ubo_) { glDeleteBuffers(1, &ubo_); ubo_ = 0; }
        if (postFxUbo_) { glDeleteBuffers(1, &postFxUbo_); postFxUbo_ = 0; }
        if (vao_) { glDeleteVertexArrays(1, &vao_); vao_ = 0; }
        if (emptyVao_) { glDeleteVertexArrays(1, &emptyVao_); emptyVao_ = 0; }

        if (mainProg_) { glDeleteProgram(mainProg_); mainProg_ = 0; }
        if (shadowCompProg_) { glDeleteProgram(shadowCompProg_); shadowCompProg_ = 0; }
        if (passthroughProg_) { glDeleteProgram(passthroughProg_); passthroughProg_ = 0; }
        if (sharpBilinearProg_) { glDeleteProgram(sharpBilinearProg_); sharpBilinearProg_ = 0; }
        if (blurProg_) { glDeleteProgram(blurProg_); blurProg_ = 0; }
        if (postFxProg_) { glDeleteProgram(postFxProg_); postFxProg_ = 0; }
        cachedPostFxWgsl_.clear();

        emscripten_webgl_destroy_context(ctx_);
        ctx_ = 0;
    }

    void resize(uint32_t width, uint32_t height) override {
        if (width == 0 || height == 0) return;
        if (width == width_ && height == height_) return;
        width_ = width;
        height_ = height;
        if (ctx_ > 0) {
            emscripten_webgl_make_context_current(ctx_);
            ensureSceneFbo();
            releaseShadowFbo();
            releaseBlurFbo();
        }
    }

    void beginPass(float width, float height) override {
        if (ctx_ <= 0) return;
        emscripten_webgl_make_context_current(ctx_);

        const uint32_t w = std::max(1u, static_cast<uint32_t>(std::round(width)));
        const uint32_t h = std::max(1u, static_cast<uint32_t>(std::round(height)));
        if (w != width_ || h != height_) {
            width_ = w;
            height_ = h;
        }

        ensureSceneFbo();
        inShadowLayer_ = false;
        shadowLayerHasDraws_ = false;
        postFxAppliedThisFrame_ = false;
        uniformsDirty_ = true;
        blendMode_ = BlendMode::Normal;
        hasScissor_ = false;
        vboOffset_ = 0;
        if (vbo_ && vboCapacity_ > 0) {
            glBindBuffer(GL_ARRAY_BUFFER, vbo_);
            glBufferData(GL_ARRAY_BUFFER, vboCapacity_, nullptr, GL_STREAM_DRAW);
        }

        bindActiveSceneFbo();
        glViewport(0, 0, static_cast<GLsizei>(sceneW_), static_cast<GLsizei>(sceneH_));
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0.08f, 0.09f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        applyCurrentBlendMode();
    }

    void updateFontTexture(int x, int y, int w, int h, const unsigned char* data, int atlasW, int atlasH) override {
        if (ctx_ <= 0 || !fontTex_ || !data || w <= 0 || h <= 0 || atlasW <= 0 || atlasH <= 0) return;
        emscripten_webgl_make_context_current(ctx_);

        glBindTexture(GL_TEXTURE_2D, fontTex_);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, atlasW);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, x);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, y);
        glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, w, h, GL_RED, GL_UNSIGNED_BYTE, data);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    }

    void updateRgbaTexture(int x, int y, int w, int h, const uint8_t* data, int atlasW, int atlasH) override {
        if (ctx_ <= 0 || !rgbaTex_ || !data || w <= 0 || h <= 0 || atlasW <= 0 || atlasH <= 0) return;
        emscripten_webgl_make_context_current(ctx_);

        glBindTexture(GL_TEXTURE_2D, rgbaTex_);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, atlasW);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
        glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, data);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    }

    void renderBatch(const std::vector<Vertex2D>& vertices) override {
        if (ctx_ <= 0 || vertices.empty() || !mainProg_) return;
        emscripten_webgl_make_context_current(ctx_);

        if (uniformsDirty_) {
            uploadUniforms();
        }

        const GLsizeiptr byteSize = static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex2D));
        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        if (vboOffset_ + byteSize > vboCapacity_) {
            if (byteSize > vboCapacity_) {
                vboCapacity_ = std::max<GLsizeiptr>(byteSize, std::max<GLsizeiptr>(524288, vboCapacity_ * 2));
            }
            // Orphan buffer storage once per frame (or on overflow) instead of every draw call
            glBufferData(GL_ARRAY_BUFFER, vboCapacity_, nullptr, GL_STREAM_DRAW);
            vboOffset_ = 0;
        }
        glBufferSubData(GL_ARRAY_BUFFER, vboOffset_, byteSize, vertices.data());
        const GLint firstVertex = static_cast<GLint>(vboOffset_ / static_cast<GLsizeiptr>(sizeof(Vertex2D)));
        vboOffset_ += byteSize;

        glUseProgram(mainProg_);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, fontTex_);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, rgbaTex_);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, bgTex_);
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, cloudTex_);

        if (inShadowLayer_) {
            shadowLayerHasDraws_ = true;
        }

        applyScissorForCurrentTarget();
        glDrawArrays(GL_TRIANGLES, firstVertex, static_cast<GLsizei>(vertices.size()));
    }

    void renderRgbaRegion(float x, float y, float w, float h, const uint8_t* rgba, int imgW, int imgH,
                          float u0, float v0, float u1, float v1, float opacity) override {
        if (ctx_ <= 0 || !bgTex_ || !rgba || imgW <= 0 || imgH <= 0 || w <= 0.0f || h <= 0.0f) return;
        emscripten_webgl_make_context_current(ctx_);

        const uint32_t uploadW = static_cast<uint32_t>(std::min<int>(imgW, static_cast<int>(kBgTexSize)));
        const uint32_t uploadH = static_cast<uint32_t>(std::min<int>(imgH, static_cast<int>(kBgTexSize)));

        if (rgba != lastBgRgba_ || uploadW != lastBgUploadW_ || uploadH != lastBgUploadH_) {
            lastBgRgba_ = rgba;
            lastBgUploadW_ = uploadW;
            lastBgUploadH_ = uploadH;

            glBindTexture(GL_TEXTURE_2D, bgTex_);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glPixelStorei(GL_UNPACK_ROW_LENGTH, imgW);
            glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
            glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, static_cast<GLsizei>(uploadW), static_cast<GLsizei>(uploadH),
                            GL_RGBA, GL_UNSIGNED_BYTE, rgba);
            glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        }

        const float maxU = static_cast<float>(uploadW) / static_cast<float>(kBgTexSize);
        const float maxV = static_cast<float>(uploadH) / static_cast<float>(kBgTexSize);
        const uint8_t aByte = static_cast<uint8_t>(std::clamp(opacity * 255.0f, 0.0f, 255.0f));
        const uint32_t col = (static_cast<uint32_t>(aByte) << 24) | 0x00FFFFFFu;

        const float qU0 = u0 * maxU;
        const float qV0 = v0 * maxV;
        const float qU1 = u1 * maxU;
        const float qV1 = v1 * maxV;
        const uint32_t vMode = VertexMode::BgTexture | 16u;

        if (scratchQuad_.size() != 6) {
            scratchQuad_.resize(6);
        }
        scratchQuad_[0] = { x,     y,     qU0, qV0, col, vMode, {tableLacquer_, tableBump_}, {0.0f, 0.0f} };
        scratchQuad_[1] = { x + w, y,     qU1, qV0, col, vMode, {tableLacquer_, tableBump_}, {1.0f, 0.0f} };
        scratchQuad_[2] = { x + w, y + h, qU1, qV1, col, vMode, {tableLacquer_, tableBump_}, {1.0f, 1.0f} };
        scratchQuad_[3] = { x,     y,     qU0, qV0, col, vMode, {tableLacquer_, tableBump_}, {0.0f, 0.0f} };
        scratchQuad_[4] = { x + w, y + h, qU1, qV1, col, vMode, {tableLacquer_, tableBump_}, {1.0f, 1.0f} };
        scratchQuad_[5] = { x,     y + h, qU0, qV1, col, vMode, {tableLacquer_, tableBump_}, {0.0f, 1.0f} };

        renderBatch(scratchQuad_);
    }

    void renderRgba(float x, float y, float w, float h, const uint8_t* rgba, int imgW, int imgH, float opacity) override {
        renderRgbaRegion(x, y, w, h, rgba, imgW, imgH, 0.0f, 0.0f, 1.0f, 1.0f, opacity);
    }

    void endPass() override {
        if (ctx_ <= 0) return;
        emscripten_webgl_make_context_current(ctx_);

        if (inShadowLayer_) {
            endShadowLayer();
        }

        // If PostFX was requested but not yet applied before HUD, apply it now
        if (postFxActive_ && postFxProg_ != 0 && !postFxAppliedThisFrame_) {
            applyPostFxPass();
        }

        if (postFxAppliedThisFrame_) {
            // Scene + PostFX + HUD have already been rendered onto framebuffer 0
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glDisable(GL_SCISSOR_TEST);
            glEnable(GL_BLEND);
            applyCurrentBlendMode();
            return;
        }

        // Resolve MSAA scene FBO into sceneTex_ if active
        resolveSceneMsaaToTexture();

        // Present sceneTex_ to default WebGL canvas framebuffer (0)
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_BLEND);
        glViewport(0, 0, static_cast<GLsizei>(width_), static_cast<GLsizei>(height_));

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneTex_);

        if (pixelArtMode_ && sharpBilinearProg_) {
            glUseProgram(sharpBilinearProg_);
            glUniform2f(sharpTexSizeLoc_, static_cast<float>(sceneW_), static_cast<float>(sceneH_));
        } else {
            glUseProgram(passthroughProg_);
        }

        glBindVertexArray(emptyVao_);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        glEnable(GL_BLEND);
        applyCurrentBlendMode();
    }

    RenderBackendType getBackendType() const noexcept override {
        return RenderBackendType::WebGL2;
    }

    uint32_t getFramebufferWidth() const noexcept override { return width_; }
    uint32_t getFramebufferHeight() const noexcept override { return height_; }

    void setAntiAliasingMode(int mode) override {
        antiAliasingMode_ = mode;
        const uint32_t desired = (mode <= 1 || maxSamples_ < 2) ? 1u : std::min<uint32_t>(4u, maxSamples_);
        if (desired != sampleCount_) {
            sampleCount_ = desired;
            if (ctx_ > 0) {
                emscripten_webgl_make_context_current(ctx_);
                releaseSceneFbo();
                ensureSceneFbo();
            }
        }
    }

    void setBlendMode(BlendMode mode) override {
        blendMode_ = mode;
        if (ctx_ > 0 && !inShadowLayer_) {
            emscripten_webgl_make_context_current(ctx_);
            applyCurrentBlendMode();
        }
    }

    void beginShadowLayer() override {
        if (ctx_ <= 0 || inShadowLayer_) return;
        emscripten_webgl_make_context_current(ctx_);
        ensureShadowFbo(sceneW_, sceneH_);
        if (!shadowFbo_) return;

        inShadowLayer_ = true;
        shadowLayerHasDraws_ = false;
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
        glViewport(0, 0, static_cast<GLsizei>(shadowW_), static_cast<GLsizei>(shadowH_));
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glEnable(GL_BLEND);
        glBlendEquation(GL_MAX);
        glBlendFunc(GL_ONE, GL_ONE);
    }

    void endShadowLayer() override {
        if (ctx_ <= 0 || !inShadowLayer_) return;
        emscripten_webgl_make_context_current(ctx_);
        inShadowLayer_ = false;

        bindActiveSceneFbo();
        glViewport(0, 0, static_cast<GLsizei>(sceneW_), static_cast<GLsizei>(sceneH_));
        glDisable(GL_SCISSOR_TEST);
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

        if (shadowLayerHasDraws_ && shadowTex_ && shadowCompProg_) {
            glUseProgram(shadowCompProg_);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, shadowTex_);
            glBindVertexArray(emptyVao_);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }

        shadowLayerHasDraws_ = false;
        applyCurrentBlendMode();
    }

    void applyBackdropBlur(float radius, float dimFactor) override {
        if (ctx_ <= 0 || !blurProg_ || !sceneTex_ || sceneW_ == 0 || sceneH_ == 0) return;
        emscripten_webgl_make_context_current(ctx_);

        if (inShadowLayer_) {
            endShadowLayer();
        }

        // Resolve current scene into sceneTex_
        if (postFxAppliedThisFrame_) {
            glDisable(GL_SCISSOR_TEST);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sceneFbo_);
            glBlitFramebuffer(0, 0, static_cast<GLint>(width_), static_cast<GLint>(height_),
                              0, 0, static_cast<GLint>(sceneW_), static_cast<GLint>(sceneH_),
                              GL_COLOR_BUFFER_BIT, GL_LINEAR);
        } else {
            resolveSceneMsaaToTexture();
        }
        ensureBlurFbo(sceneW_, sceneH_);
        if (!blurFbo_ || !blurTex_) return;

        const float clampedRadius = std::clamp(radius, 0.5f, 12.0f);
        const float dim = std::clamp(dimFactor, 0.0f, 1.0f);
        const float texelX = (1.0f / static_cast<float>(sceneW_)) * (clampedRadius * 0.65f);
        const float texelY = (1.0f / static_cast<float>(sceneH_)) * (clampedRadius * 0.65f);

        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_BLEND);
        glUseProgram(blurProg_);
        glBindVertexArray(emptyVao_);

        // Pass 1: Horizontal blur sceneTex_ -> blurFbo_
        glBindFramebuffer(GL_FRAMEBUFFER, blurFbo_);
        glViewport(0, 0, static_cast<GLsizei>(blurW_), static_cast<GLsizei>(blurH_));
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneTex_);
        glUniform2f(blurDirLoc_, texelX, 0.0f);
        glUniform1f(blurDimLoc_, 1.0f);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        // Pass 2: Vertical blur + dim blurTex_ -> sceneFbo_ (or directly to 0 if PostFX already applied)
        if (postFxAppliedThisFrame_) {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, static_cast<GLsizei>(width_), static_cast<GLsizei>(height_));
        } else {
            glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo_);
            glViewport(0, 0, static_cast<GLsizei>(sceneW_), static_cast<GLsizei>(sceneH_));
        }
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, blurTex_);
        glUniform2f(blurDirLoc_, 0.0f, texelY);
        glUniform1f(blurDimLoc_, dim);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        if (postFxAppliedThisFrame_) {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, static_cast<GLsizei>(width_), static_cast<GLsizei>(height_));
        } else {
            // If MSAA scene FBO is active, copy blurred sceneTex_ back into sceneMsaaFbo_
            if (useSceneMsaa()) {
                glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneFbo_);
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sceneMsaaFbo_);
                glBlitFramebuffer(0, 0, static_cast<GLint>(sceneW_), static_cast<GLint>(sceneH_),
                                  0, 0, static_cast<GLint>(sceneW_), static_cast<GLint>(sceneH_),
                                  GL_COLOR_BUFFER_BIT, GL_NEAREST);
            }
            bindActiveSceneFbo();
            glViewport(0, 0, static_cast<GLsizei>(sceneW_), static_cast<GLsizei>(sceneH_));
        }
        glEnable(GL_BLEND);
        applyCurrentBlendMode();
    }

    void setGlobalLight(const LightSource2D& light,
                        float colR, float colG, float colB,
                        float ambR, float ambG, float ambB,
                        float sceneDarkness, float lightStrength) override {
        globalLight_ = light;
        lightColor_[0] = colR;
        lightColor_[1] = colG;
        lightColor_[2] = colB;
        lightColor_[3] = lightStrength;
        ambientLight_[0] = ambR;
        ambientLight_[1] = ambG;
        ambientLight_[2] = ambB;
        ambientLight_[3] = sceneDarkness;
        uniformsDirty_ = true;
    }

    void setAccentLights(const AccentLight2D* lights, uint32_t count) override {
        const uint32_t clamped = lights ? std::min(count, kMaxAccentLights) : 0u;
        accentMeta_[0] = static_cast<float>(clamped);
        accentMeta_[1] = 0.0f;
        accentMeta_[2] = 0.0f;
        accentMeta_[3] = 0.0f;
        for (uint32_t i = 0; i < kMaxAccentLights; ++i) {
            if (i < clamped && lights[i].radius > 1.0f && lights[i].intensity > 0.001f) {
                const float invR2 = 1.0f / (lights[i].radius * lights[i].radius);
                accentPosRadius_[i][0] = lights[i].x;
                accentPosRadius_[i][1] = lights[i].y;
                accentPosRadius_[i][2] = lights[i].z;
                accentPosRadius_[i][3] = invR2;
                accentColorPower_[i][0] = lights[i].r;
                accentColorPower_[i][1] = lights[i].g;
                accentColorPower_[i][2] = lights[i].b;
                accentColorPower_[i][3] = lights[i].intensity;
                accentSpotParams_[i][0] = lights[i].spotDirX;
                accentSpotParams_[i][1] = lights[i].spotDirY;
                accentSpotParams_[i][2] = lights[i].spotCosOuter;
                accentSpotParams_[i][3] = lights[i].spotCosInner;
            } else {
                for (int c = 0; c < 4; ++c) {
                    accentPosRadius_[i][c] = 0.0f;
                    accentColorPower_[i][c] = 0.0f;
                    accentSpotParams_[i][c] = 0.0f;
                }
            }
        }
        uniformsDirty_ = true;
    }

    void setSceneAtmosphere(uint8_t goboType, float goboSoftness,
                            float dustMotesIntensity,
                            float steadyX, float steadyY,
                            float steadyZ, uint8_t lightAngle,
                            float cloudOpacity,
                            float rainIntensity = 0.0f,
                            float cardWidthPx = 96.0f,
                            float snowIntensity = 0.0f,
                            float /*goboOffsetX*/ = 0.0f,
                            float /*goboOffsetY*/ = 0.0f,
                            float /*goboScale*/ = 1.0f,
                            float /*goboRotationDeg*/ = 0.0f) override {
        sceneAtmosphere_[0] = static_cast<float>(goboType);
        sceneAtmosphere_[1] = goboSoftness;
        sceneAtmosphere_[2] = std::clamp(rainIntensity, 0.0f, 1.0f);
        sceneAtmosphere_[3] = dustMotesIntensity;
        steadyLight_[0] = steadyX;
        steadyLight_[1] = steadyY;
        steadyLight_[2] = steadyZ;
        steadyLight_[3] = static_cast<float>(lightAngle);
        cloudParams_[0] = cloudOpacity;
        cloudParams_[1] = std::clamp(cardWidthPx > 8.0f ? cardWidthPx : 96.0f, 24.0f, 512.0f);
        cloudParams_[2] = std::clamp(snowIntensity, 0.0f, 1.0f);
        uniformsDirty_ = true;
    }

    void setTableSurfaceMaterial(float roughness, float reliefStrength = 1.6f) override {
        tableLacquer_ = std::clamp(1.0f - roughness, 0.0f, 1.0f);
        tableBump_ = std::max(0.0f, reliefStrength);
    }

    void invalidateBgTexture() override {
        lastBgRgba_ = nullptr;
    }

    void setShaderTime(float timeSeconds) override {
        shaderTime_ = timeSeconds;
        uniformsDirty_ = true;
    }

    void setCameraTransform(float invZoom, float focusX, float focusY, float active) override {
        cameraTransform_[0] = invZoom;
        cameraTransform_[1] = focusX;
        cameraTransform_[2] = focusY;
        cameraTransform_[3] = active;
        uniformsDirty_ = true;
    }

    void setScissorRect(float x, float y, float w, float h) override {
        hasScissor_ = true;
        float rx = std::max(0.0f, x);
        float ry = std::max(0.0f, y);
        float rw = std::max(0.0f, w);
        float rh = std::max(0.0f, h);
        if (rx + rw > static_cast<float>(width_)) rw = std::max(0.0f, static_cast<float>(width_) - rx);
        if (ry + rh > static_cast<float>(height_)) rh = std::max(0.0f, static_cast<float>(height_) - ry);
        scissorX_ = static_cast<uint32_t>(std::round(rx));
        scissorY_ = static_cast<uint32_t>(std::round(ry));
        scissorW_ = static_cast<uint32_t>(std::round(rw));
        scissorH_ = static_cast<uint32_t>(std::round(rh));
    }

    void clearScissorRect() override {
        hasScissor_ = false;
        if (ctx_ > 0) {
            emscripten_webgl_make_context_current(ctx_);
            glDisable(GL_SCISSOR_TEST);
        }
    }

    bool setPostFxShader(const std::string& wgslSource) override {
        if (ctx_ <= 0) return false;
        if (postFxProg_ && wgslSource == cachedPostFxWgsl_) {
            return true;
        }
        emscripten_webgl_make_context_current(ctx_);
        if (postFxProg_) {
            glDeleteProgram(postFxProg_);
            postFxProg_ = 0;
        }
        cachedPostFxWgsl_.clear();
        if (wgslSource.empty()) return true;

        std::string glslFrag = translatePostFxWgslToGlsl(wgslSource);
        GLuint prog = linkProgram(kPostFxVertexShader, glslFrag.c_str(), "PostFx");
        if (!prog) {
            std::cerr << "[WebGL2] Translated PostFX GLSL failed to compile:\n" << glslFrag << std::endl;
            return false;
        }

        GLuint blockIdx = glGetUniformBlockIndex(prog, "PostFxUniforms");
        if (blockIdx != GL_INVALID_INDEX) {
            glUniformBlockBinding(prog, blockIdx, 1);
        }
        glUseProgram(prog);
        glUniform1i(glGetUniformLocation(prog, "uSceneTex"), 0);

        postFxProg_ = prog;
        cachedPostFxWgsl_ = wgslSource;
        return true;
    }

    void setPostFxParams(float intensity, float u0, float u1, float u2, float u3, float param1, float param2) override {
        postFxIntensity_ = intensity;
        postFxU_[0] = u0;
        postFxU_[1] = u1;
        postFxU_[2] = u2;
        postFxU_[3] = u3;
        postFxParam1_ = param1;
        postFxParam2_ = param2;
    }

    void setPostFxActive(bool active) override {
        postFxActive_ = active;
    }

    void applyPostFxPass() override {
        if (ctx_ <= 0 || !postFxActive_ || !postFxProg_ || postFxAppliedThisFrame_ || !sceneTex_) {
            return;
        }
        emscripten_webgl_make_context_current(ctx_);

        if (inShadowLayer_) {
            endShadowLayer();
        }

        // Resolve MSAA scene into sceneTex_
        resolveSceneMsaaToTexture();

        struct alignas(16) PostFxUniformData {
            float u0, u1, u2, u3;
            float intensity, param1, param2, time;
            float width, height, texelX, texelY;
        } fxUbo{};
        fxUbo.u0 = postFxU_[0];
        fxUbo.u1 = postFxU_[1];
        fxUbo.u2 = postFxU_[2];
        fxUbo.u3 = postFxU_[3];
        fxUbo.intensity = postFxIntensity_;
        fxUbo.param1 = postFxParam1_;
        fxUbo.param2 = postFxParam2_;
        fxUbo.time = shaderTime_;
        const uint32_t fxW = (sceneW_ > 0) ? sceneW_ : width_;
        const uint32_t fxH = (sceneH_ > 0) ? sceneH_ : height_;
        fxUbo.width = static_cast<float>(fxW);
        fxUbo.height = static_cast<float>(fxH);
        fxUbo.texelX = (fxW > 0) ? (1.0f / static_cast<float>(fxW)) : 0.0f;
        fxUbo.texelY = (fxH > 0) ? (1.0f / static_cast<float>(fxH)) : 0.0f;

        glBindBuffer(GL_UNIFORM_BUFFER, postFxUbo_);
        glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(PostFxUniformData), &fxUbo);

        // Render PostFX onto default framebuffer (0) at full native canvas resolution
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, static_cast<GLsizei>(width_), static_cast<GLsizei>(height_));
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_BLEND);

        glUseProgram(postFxProg_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneTex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        glBindVertexArray(emptyVao_);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        // Leave framebuffer 0 bound so subsequent HUD draws render sharp on top of PostFX
        postFxAppliedThisFrame_ = true;
        glEnable(GL_BLEND);
        applyCurrentBlendMode();
    }

    void setInternalMaxResolution(uint32_t maxW, uint32_t maxH) override {
        maxRenderW_ = maxW;
        maxRenderH_ = maxH;
    }

    void setPixelArtMode(bool enabled) override {
        pixelArtMode_ = enabled;
    }

    bool isLowCapabilityHardware() const override {
        return lowCapabilityHardware_;
    }

private:
    struct alignas(16) GpuUniforms {
        float viewport[2];
        float gamma;
        float time;
        float lightPos[3];
        float lightIntensity;
        float lightColor[4];
        float ambientLight[4];
        float sceneAtmosphere[4];
        float steadyLight[4];
        float cameraTransform[4];
        float cloudParams[4];
        float accentMeta[4];
        float accentPosRadius[6][4];
        float accentColorPower[6][4];
        float accentSpotParams[6][4];
    };

    bool initPrograms() {
        mainProg_ = linkProgram(kMainVertexShader, kMainFragmentShader, "Main2D");
        if (!mainProg_) return false;

        GLuint blockIdx = glGetUniformBlockIndex(mainProg_, "Uniforms");
        if (blockIdx != GL_INVALID_INDEX) {
            glUniformBlockBinding(mainProg_, blockIdx, 0);
        }

        glUseProgram(mainProg_);
        glUniform1i(glGetUniformLocation(mainProg_, "uFontTexture"), 0);
        glUniform1i(glGetUniformLocation(mainProg_, "uRgbaTexture"), 1);
        glUniform1i(glGetUniformLocation(mainProg_, "uBgTexture"), 2);
        glUniform1i(glGetUniformLocation(mainProg_, "uCloudTexture"), 3);

        shadowCompProg_ = linkProgram(kFullscreenVertexShader, kShadowCompositeFragmentShader, "ShadowComp");
        if (shadowCompProg_) {
            glUseProgram(shadowCompProg_);
            glUniform1i(glGetUniformLocation(shadowCompProg_, "uShadowTex"), 0);
        }

        passthroughProg_ = linkProgram(kFullscreenVertexShader, kPassthroughFragmentShader, "Passthrough");
        if (passthroughProg_) {
            glUseProgram(passthroughProg_);
            glUniform1i(glGetUniformLocation(passthroughProg_, "uSceneTex"), 0);
        }

        sharpBilinearProg_ = linkProgram(kFullscreenVertexShader, kSharpBilinearFragmentShader, "SharpBilinear");
        if (sharpBilinearProg_) {
            glUseProgram(sharpBilinearProg_);
            glUniform1i(glGetUniformLocation(sharpBilinearProg_, "uSceneTex"), 0);
            sharpTexSizeLoc_ = glGetUniformLocation(sharpBilinearProg_, "uTexSize");
        }

        blurProg_ = linkProgram(kFullscreenVertexShader, kBlurFragmentShader, "BackdropBlur");
        if (blurProg_) {
            glUseProgram(blurProg_);
            glUniform1i(glGetUniformLocation(blurProg_, "uSrcTex"), 0);
            blurDirLoc_ = glGetUniformLocation(blurProg_, "uDirection");
            blurDimLoc_ = glGetUniformLocation(blurProg_, "uDimFactor");
        }

        return passthroughProg_ != 0;
    }

    void initBuffers() {
        glGenVertexArrays(1, &vao_);
        glBindVertexArray(vao_);

        glGenBuffers(1, &vbo_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        vboCapacity_ = 524288;
        glBufferData(GL_ARRAY_BUFFER, vboCapacity_, nullptr, GL_STREAM_DRAW);

        // layout(location = 0) vec2 aPos
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex2D),
                              reinterpret_cast<const void*>(offsetof(Vertex2D, x)));
        // layout(location = 1) vec2 aUV
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex2D),
                              reinterpret_cast<const void*>(offsetof(Vertex2D, u)));
        // layout(location = 2) uint aColor
        glEnableVertexAttribArray(2);
        glVertexAttribIPointer(2, 1, GL_UNSIGNED_INT, sizeof(Vertex2D),
                               reinterpret_cast<const void*>(offsetof(Vertex2D, color)));
        // layout(location = 3) uint aMode
        glEnableVertexAttribArray(3);
        glVertexAttribIPointer(3, 1, GL_UNSIGNED_INT, sizeof(Vertex2D),
                               reinterpret_cast<const void*>(offsetof(Vertex2D, mode)));
        // layout(location = 4) vec2 aPad
        glEnableVertexAttribArray(4);
        glVertexAttribPointer(4, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex2D),
                              reinterpret_cast<const void*>(offsetof(Vertex2D, pad)));
        // layout(location = 5) vec2 aLocalUV
        glEnableVertexAttribArray(5);
        glVertexAttribPointer(5, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex2D),
                              reinterpret_cast<const void*>(offsetof(Vertex2D, localUV)));

        glBindVertexArray(0);

        glGenVertexArrays(1, &emptyVao_);

        glGenBuffers(1, &ubo_);
        glBindBuffer(GL_UNIFORM_BUFFER, ubo_);
        glBufferData(GL_UNIFORM_BUFFER, sizeof(GpuUniforms), nullptr, GL_DYNAMIC_DRAW);
        glBindBufferBase(GL_UNIFORM_BUFFER, 0, ubo_);

        glGenBuffers(1, &postFxUbo_);
        glBindBuffer(GL_UNIFORM_BUFFER, postFxUbo_);
        glBufferData(GL_UNIFORM_BUFFER, 64, nullptr, GL_DYNAMIC_DRAW);
        glBindBufferBase(GL_UNIFORM_BUFFER, 1, postFxUbo_);

        uploadUniforms();
    }

    void initTextures() {
        // 1. Font atlas (1024x1024 R8)
        glGenTextures(1, &fontTex_);
        glBindTexture(GL_TEXTURE_2D, fontTex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexStorage2D(GL_TEXTURE_2D, 1, GL_R8, static_cast<GLsizei>(kFontAtlasSize), static_cast<GLsizei>(kFontAtlasSize));

        // 2. Card / RGBA atlas (4096x4096 RGBA8)
        glGenTextures(1, &rgbaTex_);
        glBindTexture(GL_TEXTURE_2D, rgbaTex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, static_cast<GLsizei>(kRgbaAtlasSize), static_cast<GLsizei>(kRgbaAtlasSize));

        // 3. Table background texture (2048x2048 RGBA8)
        glGenTextures(1, &bgTex_);
        glBindTexture(GL_TEXTURE_2D, bgTex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, static_cast<GLsizei>(kBgTexSize), static_cast<GLsizei>(kBgTexSize));

        // 4. Seamless tileable 512x512 RGBA8 mipmapped atmosphere texture (clouds + tree canopy gobos)
        initAtmosphereTexture();
    }

    void initAtmosphereTexture() {
        glGenTextures(1, &cloudTex_);
        glBindTexture(GL_TEXTURE_2D, cloudTex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, static_cast<GLint>(kAtmoMips - 1u));
        glTexStorage2D(GL_TEXTURE_2D, static_cast<GLsizei>(kAtmoMips), GL_RGBA8,
                       static_cast<GLsizei>(kAtmoSize), static_cast<GLsizei>(kAtmoSize));

        auto hash2 = [](int x, int y, int period) noexcept -> float {
            int px = ((x % period) + period) % period;
            int py = ((y % period) + period) % period;
            uint32_t h = static_cast<uint32_t>(px * 374761393 + py * 668265263);
            h = (h ^ (h >> 13)) * 1274126177u;
            return static_cast<float>((h ^ (h >> 16)) & 0xFFFFu) / 65535.0f;
        };
        auto tileNoise = [&](float u, float v, int period) noexcept -> float {
            float fx = u * static_cast<float>(period);
            float fy = v * static_cast<float>(period);
            int ix = static_cast<int>(std::floor(fx));
            int iy = static_cast<int>(std::floor(fy));
            float tx = fx - static_cast<float>(ix);
            float ty = fy - static_cast<float>(iy);
            float sx = tx * tx * (3.0f - 2.0f * tx);
            float sy = ty * ty * (3.0f - 2.0f * ty);
            float n00 = hash2(ix, iy, period);
            float n10 = hash2(ix + 1, iy, period);
            float n01 = hash2(ix, iy + 1, period);
            float n11 = hash2(ix + 1, iy + 1, period);
            float nx0 = n00 + (n10 - n00) * sx;
            float nx1 = n01 + (n11 - n01) * sx;
            return nx0 + (nx1 - nx0) * sy;
        };
        auto wrapIdx = [](int i) noexcept -> uint32_t {
            int m = i % static_cast<int>(kAtmoSize);
            return static_cast<uint32_t>(m < 0 ? m + static_cast<int>(kAtmoSize) : m);
        };
        auto stampLeaf = [&](std::vector<float>& buf, float cx, float cy, float rx, float ry, float angle, float weight) {
            float ca = std::cos(angle);
            float sa = std::sin(angle);
            float bound = std::max(rx, ry) * 1.15f;
            int minX = static_cast<int>(std::floor((cx - bound) * kAtmoSize));
            int maxX = static_cast<int>(std::ceil((cx + bound) * kAtmoSize));
            int minY = static_cast<int>(std::floor((cy - bound) * kAtmoSize));
            int maxY = static_cast<int>(std::ceil((cy + bound) * kAtmoSize));
            for (int py = minY; py <= maxY; ++py) {
                float dy = (static_cast<float>(py) + 0.5f) / kAtmoSize - cy;
                uint32_t wy = wrapIdx(py);
                for (int px = minX; px <= maxX; ++px) {
                    float dx = (static_cast<float>(px) + 0.5f) / kAtmoSize - cx;
                    float lx = (dx * ca + dy * sa) / rx;
                    float ly = (-dx * sa + dy * ca) / ry;
                    float pinch = 1.0f - 0.32f * lx * lx;
                    float d2 = lx * lx + (ly * ly) / std::max(0.25f, pinch * pinch);
                    if (d2 < 1.0f) {
                        float edge = 1.0f - d2;
                        float val = std::min(1.0f, edge * 2.2f) * weight;
                        uint32_t idx = wy * kAtmoSize + wrapIdx(px);
                        buf[idx] = std::max(buf[idx], val);
                    }
                }
            }
        };
        auto stampBranch = [&](std::vector<float>& buf, float x0, float y0, float cx, float cy, float x1, float y1, float r0, float r1, float weight) {
            constexpr int kSteps = 32;
            for (int s = 0; s <= kSteps; ++s) {
                float t = static_cast<float>(s) / static_cast<float>(kSteps);
                float it = 1.0f - t;
                float bx = it * it * x0 + 2.0f * it * t * cx + t * t * x1;
                float by = it * it * y0 + 2.0f * it * t * cy + t * t * y1;
                float rad = r0 + (r1 - r0) * t;
                int minX = static_cast<int>(std::floor((bx - rad) * kAtmoSize));
                int maxX = static_cast<int>(std::ceil((bx + rad) * kAtmoSize));
                int minY = static_cast<int>(std::floor((by - rad) * kAtmoSize));
                int maxY = static_cast<int>(std::ceil((by + rad) * kAtmoSize));
                float invR = 1.0f / std::max(rad, 0.0005f);
                for (int py = minY; py <= maxY; ++py) {
                    float dy = (static_cast<float>(py) + 0.5f) / kAtmoSize - by;
                    uint32_t wy = wrapIdx(py);
                    for (int px = minX; px <= maxX; ++px) {
                        float dx = (static_cast<float>(px) + 0.5f) / kAtmoSize - bx;
                        float d = std::sqrt(dx * dx + dy * dy) * invR;
                        if (d < 1.0f) {
                            float val = std::min(1.0f, (1.0f - d) * 2.4f) * weight;
                            uint32_t idx = wy * kAtmoSize + wrapIdx(px);
                            buf[idx] = std::max(buf[idx], val);
                        }
                    }
                }
            }
        };
        auto blurToroidal = [&](std::vector<float>& buf, int radius) {
            std::vector<float> tmp(kAtmoSize * kAtmoSize, 0.0f);
            const float invW = 1.0f / static_cast<float>(radius * 2 + 1);
            for (uint32_t y = 0; y < kAtmoSize; ++y) {
                const uint32_t row = y * kAtmoSize;
                for (uint32_t x = 0; x < kAtmoSize; ++x) {
                    float sum = 0.0f;
                    for (int dx = -radius; dx <= radius; ++dx) {
                        sum += buf[row + wrapIdx(static_cast<int>(x) + dx)];
                    }
                    tmp[row + x] = sum * invW;
                }
            }
            for (uint32_t y = 0; y < kAtmoSize; ++y) {
                const uint32_t row = y * kAtmoSize;
                for (uint32_t x = 0; x < kAtmoSize; ++x) {
                    float sum = 0.0f;
                    for (int dy = -radius; dy <= radius; ++dy) {
                        sum += tmp[wrapIdx(static_cast<int>(y) + dy) * kAtmoSize + x];
                    }
                    buf[row + x] = sum * invW;
                }
            }
        };
        auto bakeCanopyLayer = [&](std::vector<float>& buf, uint32_t seed, int branchCount, int clusterCount,
                                   int leavesPerCluster, float leafScale, float branchThick, int blurRadius) {
            uint32_t rng = seed;
            auto nextF = [&]() noexcept -> float {
                rng = rng * 1664525u + 1013904223u;
                return static_cast<float>((rng >> 8) & 0x00FFFFFFu) / 16777215.0f;
            };
            for (int b = 0; b < branchCount; ++b) {
                float x0 = nextF();
                float y0 = nextF();
                float ang = nextF() * 6.2831853f;
                float len = 0.24f + nextF() * 0.26f;
                float x1 = x0 + std::cos(ang) * len;
                float y1 = y0 + std::sin(ang) * len;
                float perp = ang + 1.5707963f;
                float bend = (nextF() - 0.5f) * 0.14f;
                float cx = 0.5f * (x0 + x1) + std::cos(perp) * bend;
                float cy = 0.5f * (y0 + y1) + std::sin(perp) * bend;
                stampBranch(buf, x0, y0, cx, cy, x1, y1, branchThick, branchThick * 0.28f, 0.95f);

                for (int c = 0; c < clusterCount; ++c) {
                    float t = 0.22f + 0.78f * nextF();
                    float it = 1.0f - t;
                    float px = it * it * x0 + 2.0f * it * t * cx + t * t * x1;
                    float py = it * it * y0 + 2.0f * it * t * cy + t * t * y1;
                    float offAng = ang + (nextF() - 0.5f) * 2.4f;
                    float offDist = (0.02f + nextF() * 0.065f) * leafScale;
                    float clx = px + std::cos(offAng) * offDist;
                    float cly = py + std::sin(offAng) * offDist;
                    for (int l = 0; l < leavesPerCluster; ++l) {
                        float la = nextF() * 6.2831853f;
                        float lr = nextF() * 0.055f * leafScale;
                        float lx = clx + std::cos(la) * lr;
                        float ly = cly + std::sin(la) * lr;
                        float rx = (0.020f + nextF() * 0.024f) * leafScale;
                        float ry = rx * (0.42f + nextF() * 0.26f);
                        float rot = offAng + (nextF() - 0.5f) * 1.9f;
                        stampLeaf(buf, lx, ly, rx, ry, rot, 0.78f + nextF() * 0.22f);
                    }
                }
            }
            blurToroidal(buf, blurRadius);
            blurToroidal(buf, std::max(1, blurRadius - 1));
        };

        std::vector<float> upperCanopy(kAtmoSize * kAtmoSize, 0.0f);
        std::vector<float> lowerCanopy(kAtmoSize * kAtmoSize, 0.0f);
        std::vector<float> fineCanopy(kAtmoSize * kAtmoSize, 0.0f);
        bakeCanopyLayer(upperCanopy, 0xA17C3E29u, 9,  4, 7, 1.05f, 0.0085f, 4);
        bakeCanopyLayer(lowerCanopy, 0x5B92D417u, 11, 4, 6, 0.80f, 0.0060f, 3);
        bakeCanopyLayer(fineCanopy,  0xD34F8A61u, 14, 3, 4, 0.52f, 0.0038f, 2);

        std::vector<uint8_t> mipBytes(kAtmoSize * kAtmoSize * 4u);
        for (uint32_t y = 0; y < kAtmoSize; ++y) {
            float v = static_cast<float>(y) / static_cast<float>(kAtmoSize);
            for (uint32_t x = 0; x < kAtmoSize; ++x) {
                float u = static_cast<float>(x) / static_cast<float>(kAtmoSize);
                float n = tileNoise(u, v, 4) * 0.50f
                        + tileNoise(u, v, 8) * 0.28f
                        + tileNoise(u, v, 16) * 0.14f
                        + tileNoise(u, v, 32) * 0.08f;
                const uint32_t idx = y * kAtmoSize + x;
                mipBytes[idx * 4u + 0u] = static_cast<uint8_t>(std::clamp(n * 255.0f, 0.0f, 255.0f));
                mipBytes[idx * 4u + 1u] = static_cast<uint8_t>(std::clamp(upperCanopy[idx] * 255.0f, 0.0f, 255.0f));
                mipBytes[idx * 4u + 2u] = static_cast<uint8_t>(std::clamp(lowerCanopy[idx] * 255.0f, 0.0f, 255.0f));
                mipBytes[idx * 4u + 3u] = static_cast<uint8_t>(std::clamp(fineCanopy[idx] * 255.0f, 0.0f, 255.0f));
            }
        }

        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        uint32_t mipW = kAtmoSize;
        uint32_t mipH = kAtmoSize;
        for (uint32_t mip = 0; mip < kAtmoMips; ++mip) {
            glTexSubImage2D(GL_TEXTURE_2D, static_cast<GLint>(mip), 0, 0,
                            static_cast<GLsizei>(mipW), static_cast<GLsizei>(mipH),
                            GL_RGBA, GL_UNSIGNED_BYTE, mipBytes.data());
            if (mip + 1u < kAtmoMips) {
                const uint32_t nextW = std::max(1u, mipW / 2u);
                const uint32_t nextH = std::max(1u, mipH / 2u);
                std::vector<uint8_t> nextBytes(nextW * nextH * 4u);
                for (uint32_t y = 0; y < nextH; ++y) {
                    const uint32_t sy0 = (y * 2u) % mipH;
                    const uint32_t sy1 = (y * 2u + 1u) % mipH;
                    for (uint32_t x = 0; x < nextW; ++x) {
                        const uint32_t sx0 = (x * 2u) % mipW;
                        const uint32_t sx1 = (x * 2u + 1u) % mipW;
                        const size_t i00 = (sy0 * mipW + sx0) * 4u;
                        const size_t i10 = (sy0 * mipW + sx1) * 4u;
                        const size_t i01 = (sy1 * mipW + sx0) * 4u;
                        const size_t i11 = (sy1 * mipW + sx1) * 4u;
                        const size_t outI = (y * nextW + x) * 4u;
                        for (size_t c = 0; c < 4u; ++c) {
                            uint32_t sum = mipBytes[i00 + c] + mipBytes[i10 + c] + mipBytes[i01 + c] + mipBytes[i11 + c];
                            nextBytes[outI + c] = static_cast<uint8_t>((sum + 2u) >> 2u);
                        }
                    }
                }
                mipBytes.swap(nextBytes);
                mipW = nextW;
                mipH = nextH;
            }
        }
    }

    void computeSceneSize(uint32_t& outW, uint32_t& outH) const {
        if (maxRenderW_ > 0 && maxRenderH_ > 0) {
            const bool portrait = (height_ > width_);
            const uint32_t capW = portrait ? std::min(maxRenderW_, maxRenderH_) : std::max(maxRenderW_, maxRenderH_);
            const uint32_t capH = portrait ? std::max(maxRenderW_, maxRenderH_) : std::min(maxRenderW_, maxRenderH_);
            if (width_ > capW || height_ > capH) {
                const float s = std::min(static_cast<float>(capW) / static_cast<float>(width_),
                                         static_cast<float>(capH) / static_cast<float>(height_));
                outW = std::max(1u, static_cast<uint32_t>(std::round(static_cast<float>(width_) * s)));
                outH = std::max(1u, static_cast<uint32_t>(std::round(static_cast<float>(height_) * s)));
                return;
            }
        }
        outW = std::max(1u, width_);
        outH = std::max(1u, height_);
    }

    bool useSceneMsaa() const noexcept {
        return (!pixelArtMode_) && (sampleCount_ > 1u) && (sceneMsaaFbo_ != 0);
    }

    void bindActiveSceneFbo() {
        glBindFramebuffer(GL_FRAMEBUFFER, useSceneMsaa() ? sceneMsaaFbo_ : sceneFbo_);
    }

    void resolveSceneMsaaToTexture() {
        if (!useSceneMsaa() || !sceneFbo_) return;
        glDisable(GL_SCISSOR_TEST);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneMsaaFbo_);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sceneFbo_);
        glBlitFramebuffer(0, 0, static_cast<GLint>(sceneW_), static_cast<GLint>(sceneH_),
                          0, 0, static_cast<GLint>(sceneW_), static_cast<GLint>(sceneH_),
                          GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }

    void releaseSceneFbo() {
        if (sceneMsaaRbo_) { glDeleteRenderbuffers(1, &sceneMsaaRbo_); sceneMsaaRbo_ = 0; }
        if (sceneMsaaFbo_) { glDeleteFramebuffers(1, &sceneMsaaFbo_); sceneMsaaFbo_ = 0; }
        if (sceneTex_) { glDeleteTextures(1, &sceneTex_); sceneTex_ = 0; }
        if (sceneFbo_) { glDeleteFramebuffers(1, &sceneFbo_); sceneFbo_ = 0; }
        sceneW_ = 0;
        sceneH_ = 0;
        sceneMsaaSamples_ = 1u;
    }

    void ensureSceneFbo() {
        uint32_t targetW = 1u, targetH = 1u;
        computeSceneSize(targetW, targetH);
        const uint32_t desiredMsaa = (!pixelArtMode_ && sampleCount_ > 1u) ? sampleCount_ : 1u;
        if (sceneFbo_ && sceneTex_ && sceneW_ == targetW && sceneH_ == targetH &&
            sceneMsaaSamples_ == desiredMsaa) {
            return;
        }
        releaseSceneFbo();

        glGenTextures(1, &sceneTex_);
        glBindTexture(GL_TEXTURE_2D, sceneTex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, static_cast<GLsizei>(targetW), static_cast<GLsizei>(targetH));

        glGenFramebuffers(1, &sceneFbo_);
        glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo_);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneTex_, 0);

        sceneW_ = targetW;
        sceneH_ = targetH;
        sceneMsaaSamples_ = 1u;

        if (desiredMsaa > 1u) {
            glGenRenderbuffers(1, &sceneMsaaRbo_);
            glBindRenderbuffer(GL_RENDERBUFFER, sceneMsaaRbo_);
            glRenderbufferStorageMultisample(GL_RENDERBUFFER, static_cast<GLsizei>(desiredMsaa),
                                             GL_RGBA8, static_cast<GLsizei>(targetW), static_cast<GLsizei>(targetH));
            glGenFramebuffers(1, &sceneMsaaFbo_);
            glBindFramebuffer(GL_FRAMEBUFFER, sceneMsaaFbo_);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, sceneMsaaRbo_);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
                sceneMsaaSamples_ = desiredMsaa;
            } else {
                glDeleteRenderbuffers(1, &sceneMsaaRbo_); sceneMsaaRbo_ = 0;
                glDeleteFramebuffers(1, &sceneMsaaFbo_); sceneMsaaFbo_ = 0;
            }
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void releaseShadowFbo() {
        if (shadowTex_) { glDeleteTextures(1, &shadowTex_); shadowTex_ = 0; }
        if (shadowFbo_) { glDeleteFramebuffers(1, &shadowFbo_); shadowFbo_ = 0; }
        shadowW_ = 0;
        shadowH_ = 0;
    }

    void ensureShadowFbo(uint32_t w, uint32_t h) {
        if (w == 0 || h == 0) return;
        if (shadowFbo_ && shadowTex_ && shadowW_ == w && shadowH_ == h) return;
        releaseShadowFbo();

        glGenTextures(1, &shadowTex_);
        glBindTexture(GL_TEXTURE_2D, shadowTex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, static_cast<GLsizei>(w), static_cast<GLsizei>(h));

        glGenFramebuffers(1, &shadowFbo_);
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, shadowTex_, 0);
        shadowW_ = w;
        shadowH_ = h;
    }

    void releaseBlurFbo() {
        if (blurTex_) { glDeleteTextures(1, &blurTex_); blurTex_ = 0; }
        if (blurFbo_) { glDeleteFramebuffers(1, &blurFbo_); blurFbo_ = 0; }
        blurW_ = 0;
        blurH_ = 0;
    }

    void ensureBlurFbo(uint32_t w, uint32_t h) {
        if (w == 0 || h == 0) return;
        if (blurFbo_ && blurTex_ && blurW_ == w && blurH_ == h) return;
        releaseBlurFbo();

        glGenTextures(1, &blurTex_);
        glBindTexture(GL_TEXTURE_2D, blurTex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, static_cast<GLsizei>(w), static_cast<GLsizei>(h));

        glGenFramebuffers(1, &blurFbo_);
        glBindFramebuffer(GL_FRAMEBUFFER, blurFbo_);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, blurTex_, 0);
        blurW_ = w;
        blurH_ = h;
    }

    void uploadUniforms() {
        GpuUniforms ubo{};
        ubo.viewport[0] = static_cast<float>(width_);
        ubo.viewport[1] = static_cast<float>(height_);
        ubo.gamma = 1.0f;
        ubo.time = shaderTime_;
        ubo.lightPos[0] = globalLight_.x;
        ubo.lightPos[1] = globalLight_.y;
        ubo.lightPos[2] = globalLight_.z;
        ubo.lightIntensity = globalLight_.intensity;
        for (int i = 0; i < 4; ++i) {
            ubo.lightColor[i] = lightColor_[i];
            ubo.ambientLight[i] = ambientLight_[i];
            ubo.sceneAtmosphere[i] = sceneAtmosphere_[i];
            ubo.steadyLight[i] = steadyLight_[i];
            ubo.cameraTransform[i] = cameraTransform_[i];
            ubo.cloudParams[i] = cloudParams_[i];
            ubo.accentMeta[i] = accentMeta_[i];
        }
        for (uint32_t k = 0; k < kMaxAccentLights; ++k) {
            for (int i = 0; i < 4; ++i) {
                ubo.accentPosRadius[k][i] = accentPosRadius_[k][i];
                ubo.accentColorPower[k][i] = accentColorPower_[k][i];
                ubo.accentSpotParams[k][i] = accentSpotParams_[k][i];
            }
        }
        glBindBuffer(GL_UNIFORM_BUFFER, ubo_);
        glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(GpuUniforms), &ubo);
        uniformsDirty_ = false;
    }

    void applyCurrentBlendMode() {
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        switch (blendMode_) {
            case BlendMode::Multiply:
                glBlendFuncSeparate(GL_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
                break;
            case BlendMode::Screen:
                glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_COLOR, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
                break;
            case BlendMode::Add:
                glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
                break;
            case BlendMode::Normal:
            case BlendMode::Overlay:
            case BlendMode::SoftLight:
            default:
                glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
                break;
        }
    }

    void applyScissorForCurrentTarget() {
        if (!hasScissor_ || scissorW_ == 0 || scissorH_ == 0) {
            glDisable(GL_SCISSOR_TEST);
            return;
        }
        const uint32_t targetW = inShadowLayer_ ? shadowW_ : (postFxAppliedThisFrame_ ? width_ : sceneW_);
        const uint32_t targetH = inShadowLayer_ ? shadowH_ : (postFxAppliedThisFrame_ ? height_ : sceneH_);
        if (targetW == 0 || targetH == 0 || width_ == 0 || height_ == 0) {
            glDisable(GL_SCISSOR_TEST);
            return;
        }

        const float scaleX = static_cast<float>(targetW) / static_cast<float>(width_);
        const float scaleY = static_cast<float>(targetH) / static_cast<float>(height_);
        uint32_t sx = static_cast<uint32_t>(std::floor(static_cast<float>(scissorX_) * scaleX));
        uint32_t sy = static_cast<uint32_t>(std::floor(static_cast<float>(scissorY_) * scaleY));
        uint32_t sw = static_cast<uint32_t>(std::ceil(static_cast<float>(scissorW_) * scaleX));
        uint32_t sh = static_cast<uint32_t>(std::ceil(static_cast<float>(scissorH_) * scaleY));
        if (sx >= targetW || sy >= targetH) {
            glEnable(GL_SCISSOR_TEST);
            glScissor(0, 0, 0, 0);
            return;
        }
        sw = std::min(sw, targetW - sx);
        sh = std::min(sh, targetH - sy);
        const GLint glY = std::max(0, static_cast<GLint>(targetH) - static_cast<GLint>(sy + sh));
        glEnable(GL_SCISSOR_TEST);
        glScissor(static_cast<GLint>(sx), glY, static_cast<GLsizei>(sw), static_cast<GLsizei>(sh));
    }

    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE ctx_{0};
    uint32_t width_{1280};
    uint32_t height_{720};
    uint32_t maxRenderW_{0};
    uint32_t maxRenderH_{0};
    bool pixelArtMode_{false};
    int antiAliasingMode_{2};
    uint32_t sampleCount_{4};
    uint32_t maxSamples_{4};
    bool lowCapabilityHardware_{false};

    GLuint mainProg_{0};
    GLuint shadowCompProg_{0};
    GLuint passthroughProg_{0};
    GLuint sharpBilinearProg_{0};
    GLuint blurProg_{0};
    GLuint postFxProg_{0};
    GLint sharpTexSizeLoc_{-1};
    GLint blurDirLoc_{-1};
    GLint blurDimLoc_{-1};

    GLuint vao_{0};
    GLuint emptyVao_{0};
    GLuint vbo_{0};
    GLsizeiptr vboCapacity_{0};
    GLsizeiptr vboOffset_{0};
    std::vector<Vertex2D> scratchQuad_;
    GLuint ubo_{0};
    GLuint postFxUbo_{0};

    std::string cachedPostFxWgsl_;
    bool postFxActive_{false};
    bool postFxAppliedThisFrame_{false};
    float postFxIntensity_{1.0f};
    float postFxU_[4]{0.0f, 0.0f, 0.0f, 0.0f};
    float postFxParam1_{0.0f};
    float postFxParam2_{0.0f};

    GLuint fontTex_{0};
    GLuint rgbaTex_{0};
    GLuint bgTex_{0};
    GLuint cloudTex_{0};

    GLuint sceneFbo_{0};
    GLuint sceneTex_{0};
    GLuint sceneMsaaFbo_{0};
    GLuint sceneMsaaRbo_{0};
    uint32_t sceneW_{0};
    uint32_t sceneH_{0};
    uint32_t sceneMsaaSamples_{1};

    GLuint shadowFbo_{0};
    GLuint shadowTex_{0};
    uint32_t shadowW_{0};
    uint32_t shadowH_{0};
    bool inShadowLayer_{false};
    bool shadowLayerHasDraws_{false};

    GLuint blurFbo_{0};
    GLuint blurTex_{0};
    uint32_t blurW_{0};
    uint32_t blurH_{0};

    BlendMode blendMode_{BlendMode::Normal};
    bool hasScissor_{false};
    uint32_t scissorX_{0};
    uint32_t scissorY_{0};
    uint32_t scissorW_{0};
    uint32_t scissorH_{0};

    const uint8_t* lastBgRgba_{nullptr};
    uint32_t lastBgUploadW_{0};
    uint32_t lastBgUploadH_{0};

    bool uniformsDirty_{true};
    LightSource2D globalLight_{640.0f, 200.0f, 550.0f, 1.0f};
    float lightColor_[4]{1.04f, 1.00f, 0.94f, 1.0f};
    float ambientLight_[4]{0.35f, 0.35f, 0.35f, 0.0f};
    float sceneAtmosphere_[4]{0.0f, 0.45f, 0.0f, 0.0f};
    float steadyLight_[4]{640.0f, 200.0f, 550.0f, 0.0f};
    float cameraTransform_[4]{1.0f, 0.0f, 0.0f, 0.0f};
    float cloudParams_[4]{0.0f, 0.0f, 0.0f, 0.0f};
    float accentMeta_[4]{0.0f, 0.0f, 0.0f, 0.0f};
    float accentPosRadius_[kMaxAccentLights][4]{};
    float accentColorPower_[kMaxAccentLights][4]{};
    float accentSpotParams_[kMaxAccentLights][4]{};
    float shaderTime_{0.0f};
    float tableLacquer_{0.0f};
    float tableBump_{2.4f};
};

} // namespace

std::unique_ptr<IBatchRenderBackend> createWebGL2BatchBackend() {
    return std::make_unique<WebGLBatchBackend>();
}

} // namespace eatsbits::ui

#endif // EATS_ENABLE_WEBGL2 && __EMSCRIPTEN__

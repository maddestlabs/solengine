#include "solengine/card_texture_cache.hpp"
#include "solengine/procedural_background.hpp"
#include "solengine/postfx_system.hpp"
#include "solengine/lowpoly_deck_generator.hpp"
#include "solengine/card_canvas.hpp"
#include "solengine/card_back.hpp"
#include "solengine/vector_binary.hpp"
#include "solengine/sol_classic_embedded.hpp"
#include "solengine/ui/clockwork_theme.hpp"
#include "eatsbits/ui/batch_renderer_2d.hpp"
#include "eatsbits/eatscript/lexer.hpp"
#include "eatsbits/eatscript/parser.hpp"
#include "eatsbits/eatscript/evaluator.hpp"
#include "eatsbits/eatscript/wgsl_transpiler.hpp"
#include "eatsbits/ui/base64.hpp"
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <iostream>
#include <fstream>
#include <sstream>
#include <filesystem>
#include "stb_image.h"

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable: 4996 4100 4127 4244)
#endif
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "stb_image_write.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace solengine {

static bool resolveCardBackWgsl(const CardBackDescriptor& desc, std::string& outWgsl) {
    outWgsl.clear();
    if (desc.gpuShaderSource.empty()) return false;
    static std::unordered_map<std::string, std::string> sWgslCache;
    const std::string key = desc.id + ":" + desc.gpuShaderFuncName;
    auto it = sWgslCache.find(key);
    if (it != sWgslCache.end()) {
        outWgsl = it->second;
        return !outWgsl.empty();
    }
    eatsbits::eatscript::WgslShaderTranspiler transpiler;
    std::string err;
    std::string wgsl = transpiler.transpileBackgroundSource(desc.gpuShaderSource, desc.gpuShaderFuncName, &err);
    if (wgsl.empty() && !err.empty()) {
        std::cerr << "[SolEngine] GPU card back WGSL transpile fallback for '" << desc.id << "': " << err << "\n";
    }
    sWgslCache[key] = wgsl;
    outWgsl = std::move(wgsl);
    return !outWgsl.empty();
}

CardTextureCache& CardTextureCache::instance() {
    static CardTextureCache s_instance;
    return s_instance;
}

static inline size_t svgCellIndexForCard(Suit s, Rank r) noexcept {
    size_t rIdx = (static_cast<size_t>(r) >= 1 && static_cast<size_t>(r) <= 13)
                  ? (static_cast<size_t>(r) - 1) : 0;
    switch (s) {
        case Suit::Spades:   return 0 + rIdx;
        case Suit::Hearts:   return 13 + rIdx;
        case Suit::Clubs:    return 26 + rIdx;
        case Suit::Diamonds: return 39 + rIdx;
    }
    return 0;
}

static void syncArgb32AndMipsSingle(CardTexture& tex) {
#if defined(__EMSCRIPTEN__)
    (void)tex;
    return;
#else
    if (tex.width <= 0 || tex.height <= 0 || tex.rgba.size() < static_cast<size_t>(tex.width * tex.height * 4)) return;
    const int w = tex.width;
    const int h = tex.height;
    const size_t count = static_cast<size_t>(w * h);

    tex.argb32.resize(count);
    for (size_t p = 0; p < count; ++p) {
        uint32_t r = tex.rgba[p * 4 + 0];
        uint32_t g = tex.rgba[p * 4 + 1];
        uint32_t b = tex.rgba[p * 4 + 2];
        uint32_t a = tex.rgba[p * 4 + 3];
        tex.argb32[p] = (a << 24) | (r << 16) | (g << 8) | b;
    }

    // Generate Mip 1 (W/2 x H/2, 2x2 box-supersampled)
    if (w >= 100 && h >= 140) {
        const int w1 = w / 2;
        const int h1 = h / 2;
        tex.mip1.resize(static_cast<size_t>(w1 * h1));
        for (int y = 0; y < h1; ++y) {
            const int y2 = y * 2;
            const uint32_t* row0 = &tex.argb32[y2 * w];
            const uint32_t* row1 = &tex.argb32[(y2 + 1) * w];
            uint32_t* dst = &tex.mip1[y * w1];
            for (int x = 0; x < w1; ++x) {
                const int x2 = x * 2;
                uint32_t p00 = row0[x2],     p10 = row0[x2 + 1];
                uint32_t p01 = row1[x2],     p11 = row1[x2 + 1];

                uint32_t r = (((p00 >> 16) & 0xFF) + ((p10 >> 16) & 0xFF) + ((p01 >> 16) & 0xFF) + ((p11 >> 16) & 0xFF) + 2) >> 2;
                uint32_t g = (((p00 >> 8)  & 0xFF) + ((p10 >> 8)  & 0xFF) + ((p01 >> 8)  & 0xFF) + ((p11 >> 8)  & 0xFF) + 2) >> 2;
                uint32_t b = ((p00 & 0xFF)         + (p10 & 0xFF)         + (p01 & 0xFF)         + (p11 & 0xFF)         + 2) >> 2;
                uint32_t a = (((p00 >> 24) & 0xFF) + ((p10 >> 24) & 0xFF) + ((p01 >> 24) & 0xFF) + ((p11 >> 24) & 0xFF) + 2) >> 2;

                dst[x] = (a << 24) | (r << 16) | (g << 8) | b;
            }
        }

        // Generate Mip 2 (W/4 x H/4, 4x4 box-supersampled)
        if (w1 >= 80 && h1 >= 100) {
            const int w2 = w1 / 2;
            const int h2 = h1 / 2;
            tex.mip2.resize(static_cast<size_t>(w2 * h2));
            for (int y = 0; y < h2; ++y) {
                const int y2 = y * 2;
                const uint32_t* row0 = &tex.mip1[y2 * w1];
                const uint32_t* row1 = &tex.mip1[(y2 + 1) * w1];
                uint32_t* dst = &tex.mip2[y * w2];
                for (int x = 0; x < w2; ++x) {
                    const int x2 = x * 2;
                    uint32_t p00 = row0[x2],     p10 = row0[x2 + 1];
                    uint32_t p01 = row1[x2],     p11 = row1[x2 + 1];

                    uint32_t r = (((p00 >> 16) & 0xFF) + ((p10 >> 16) & 0xFF) + ((p01 >> 16) & 0xFF) + ((p11 >> 16) & 0xFF) + 2) >> 2;
                    uint32_t g = (((p00 >> 8)  & 0xFF) + ((p10 >> 8)  & 0xFF) + ((p01 >> 8)  & 0xFF) + ((p11 >> 8)  & 0xFF) + 2) >> 2;
                    uint32_t b = ((p00 & 0xFF)         + (p10 & 0xFF)         + (p01 & 0xFF)         + (p11 & 0xFF)         + 2) >> 2;
                    uint32_t a = (((p00 >> 24) & 0xFF) + ((p10 >> 24) & 0xFF) + ((p01 >> 24) & 0xFF) + ((p11 >> 24) & 0xFF) + 2) >> 2;

                    dst[x] = (a << 24) | (r << 16) | (g << 8) | b;
                }
            }
        }
    }
#endif
}

static void syncArgb32AndMips(std::array<CardTexture, CardTextureCache::kTotalTextures>& textures) {
    #pragma omp parallel for schedule(static)
    for (int i = 0; i < static_cast<int>(CardTextureCache::kTotalTextures); ++i) {
        syncArgb32AndMipsSingle(textures[static_cast<size_t>(i)]);
    }
}

struct HandlingScratch {
    float x0{0.0f}, y0{0.0f};
    float len{0.0f};
    float cosA{1.0f}, sinA{0.0f};
    float curvature{0.0f};
    float sigma{1.2f};
    float strength{0.0f};
};

struct EdgeNotch {
    float sCenter{0.0f};
    float depth{0.0f};
    float width{0.0f};
    float raggedScale{0.3f};
};

struct DirtSmudge {
    float cx{0.0f}, cy{0.0f};
    float rx{1.0f}, ry{1.0f};
    float cosA{1.0f}, sinA{0.0f};
    float strength{0.0f};
    uint32_t seed{0};
    int minX{0}, maxX{-1}, minY{0}, maxY{-1};
};

struct FoxingCluster {
    float cx{0.0f}, cy{0.0f};
    float rx{1.0f}, ry{1.0f};
    float strength{0.0f};
    uint32_t seed{0};
    int minX{0}, maxX{-1}, minY{0}, maxY{-1};
};

struct CoffeeStain {
    bool active{false};
    bool isRing{false};
    float cx{0.0f}, cy{0.0f};
    float radius{1.0f};
    float ringHalfWidth{6.0f};
    float strength{0.0f};
    float phase1{0.0f}, phase2{0.0f}, phase3{0.0f};
    float gapAngle{0.0f}, gapStrength{0.0f};
    uint32_t seed{0};
    int minX{0}, maxX{-1}, minY{0}, maxY{-1};
};

static inline float wearHash2D(int ix, int iy, uint32_t seed) noexcept {
    uint32_t h = static_cast<uint32_t>(ix) * 0x27D4EB2Du ^
                 static_cast<uint32_t>(iy) * 0x165667B1u ^
                 seed * 0x9E3779B9u;
    h ^= h >> 15;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    h ^= h >> 16;
    return static_cast<float>(h & 0xFFFFu) * (1.0f / 65535.0f);
}

static inline float wearValueNoise2D(float x, float y, uint32_t seed) noexcept {
    const float fx = std::floor(x);
    const float fy = std::floor(y);
    const int ix = static_cast<int>(fx);
    const int iy = static_cast<int>(fy);
    const float tx = x - fx;
    const float ty = y - fy;
    const float ux = tx * tx * (3.0f - 2.0f * tx);
    const float uy = ty * ty * (3.0f - 2.0f * ty);

    const float v00 = wearHash2D(ix,     iy,     seed);
    const float v10 = wearHash2D(ix + 1, iy,     seed);
    const float v01 = wearHash2D(ix,     iy + 1, seed);
    const float v11 = wearHash2D(ix + 1, iy + 1, seed);

    const float a = v00 + (v10 - v00) * ux;
    const float b = v01 + (v11 - v01) * ux;
    return a + (b - a) * uy;
}

static inline float wearFbm2D(float x, float y, uint32_t seed, int octaves) noexcept {
    float sum = 0.0f;
    float amp = 0.5f;
    float norm = 0.0f;
    float freq = 1.0f;
    for (int o = 0; o < octaves; ++o) {
        sum += wearValueNoise2D(x * freq, y * freq, seed + static_cast<uint32_t>(o) * 1013u) * amp;
        norm += amp;
        freq *= 2.03f;
        amp *= 0.5f;
    }
    return sum / norm;
}

static inline float wearSmoothstep(float e0, float e1, float x) noexcept {
    const float t = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

static inline float wearRand01(uint32_t seed, uint8_t cardId, uint32_t channel) noexcept {
    return std::clamp((cardHashNoise(seed, cardId, channel) + 1.0f) * 0.5f, 0.0f, 1.0f);
}

struct WearParams {
    float paperWarmth{0.40f};
    float stockStrength{0.080f};
    float inkSoftening{0.25f};
    float edgePatina{0.0f};
    float edgeScuff{0.0f};
    float deckleFray{0.0f};
    float foxingStrength{0.0f};
    float sepiaShift{0.0f};
    float creaseStrength{0.0f};
    float contentBlur{0.0f};
    float contentDesat{0.0f};
};

static WearParams getWearParams(CardWearLevel wearLevel, CardStock cardStock) {
    WearParams p;
    switch (wearLevel) {
        case CardWearLevel::Pristine:
            p.paperWarmth    = 0.40f;
            p.stockStrength  = 0.080f;
            p.inkSoftening   = 0.25f;
            p.edgePatina     = 0.0f;
            p.edgeScuff      = 0.0f;
            p.deckleFray     = 0.0f;
            p.foxingStrength = 0.0f;
            p.sepiaShift     = 0.0f;
            p.creaseStrength = 0.0f;
            p.contentBlur    = 0.0f;
            p.contentDesat   = 0.0f;
            break;
        case CardWearLevel::Natural:
            p.paperWarmth    = 0.65f;
            p.stockStrength  = 0.120f;
            p.inkSoftening   = 0.45f;
            p.edgePatina     = 0.25f;
            p.edgeScuff      = 0.18f;
            p.deckleFray     = 0.20f;
            p.foxingStrength = 0.0f;
            p.sepiaShift     = 0.08f;
            p.creaseStrength = 0.0f;
            p.contentBlur    = 0.06f;
            p.contentDesat   = 0.04f;
            break;
        case CardWearLevel::Played:
            p.paperWarmth    = 0.88f;
            p.stockStrength  = 0.165f;
            p.inkSoftening   = 0.70f;
            p.edgePatina     = 0.65f;
            p.edgeScuff      = 0.55f;
            p.deckleFray     = 0.50f;
            p.foxingStrength = 0.0f;
            p.sepiaShift     = 0.35f;
            p.creaseStrength = 0.30f;
            p.contentBlur    = 0.22f;
            p.contentDesat   = 0.14f;
            break;
        case CardWearLevel::Vintage:
            p.paperWarmth    = 1.0f;
            p.stockStrength  = 0.220f;
            p.inkSoftening   = 0.92f;
            p.edgePatina     = 1.0f;
            p.edgeScuff      = 1.0f;
            p.deckleFray     = 1.0f;
            p.foxingStrength = 0.85f;
            p.sepiaShift     = 0.75f;
            p.creaseStrength = 0.75f;
            p.contentBlur    = 0.45f;
            p.contentDesat   = 0.28f;
            break;
        default:
            break;
    }
    if (cardStock == CardStock::None) {
        p.stockStrength = 0.0f;
    }
    return p;
}

static void conditionSingleCard(
    const CardTexture& src,
    CardTexture& dst,
    size_t i,
    CardWearLevel wearLevel,
    CardStock cardStock,
    const WearParams& wp,
    CardColorMode colorMode = CardColorMode::None
) {
    if (cardStock == CardStock::None && wearLevel == CardWearLevel::Pristine && colorMode == CardColorMode::None) {
        dst.width = src.width;
        dst.height = src.height;
        dst.rgba = src.rgba;
        return;
    }

    dst.width = src.width;
    dst.height = src.height;
    dst.rgba = src.rgba;
    if (dst.width <= 0 || dst.height <= 0 || dst.rgba.empty()) return;

    const float paperWarmth    = wp.paperWarmth;
    const float stockStrength  = wp.stockStrength;
    const float inkSoftening   = wp.inkSoftening;
    const float edgePatina     = wp.edgePatina;
    const float edgeScuff      = wp.edgeScuff;
    const float deckleFray     = wp.deckleFray;
    const float foxingStrength = wp.foxingStrength;
    const float sepiaShift     = wp.sepiaShift;
    const float creaseStrength = wp.creaseStrength;
    const float contentBlur    = wp.contentBlur;
    const float contentDesat   = wp.contentDesat;

        const int w = dst.width;
        const int h = dst.height;
        const float invW = 1.0f / static_cast<float>(w);
        const float invH = 1.0f / static_cast<float>(h);
        const uint8_t cardId = (i >= CardTextureCache::kCardBackIndex)
            ? static_cast<uint8_t>(0xA0u + (i - CardTextureCache::kCardBackIndex) * 19u)
            : static_cast<uint8_t>(i);

        const float honorBias = (i < 52 && (i % 13 == 0 || i % 13 >= 10)) ? 0.08f : 0.0f;
        const float cardAgeVariance = cardHashNoise(0x7F4A23u, cardId, 601) * 0.15f + honorBias;

        // 1. Procedural Hairline Scratches (with subtle blur, directional micro-relief, and distortion)
        int numScratches = 0;
        if (wearLevel == CardWearLevel::Natural) numScratches = 1;
        else if (wearLevel == CardWearLevel::Played) numScratches = 2;
        else if (wearLevel == CardWearLevel::Vintage) numScratches = 4;

        std::array<HandlingScratch, 4> scratches;
        for (int s = 0; s < numScratches; ++s) {
            uint32_t scSeed = (static_cast<uint32_t>(cardId) * 0x9E3779B9u) ^ (static_cast<uint32_t>(s) * 0x85EBCA6Bu);
            float rx = cardHashNoise(scSeed, cardId, 101);
            float ry = cardHashNoise(scSeed, cardId, 102);
            scratches[s].x0 = static_cast<float>(w) * (0.15f + 0.70f * rx);
            scratches[s].y0 = static_cast<float>(h) * (0.15f + 0.70f * ry);
            scratches[s].len = static_cast<float>(w) * (0.14f + 0.28f * cardHashNoise(scSeed, cardId, 103));
            float angle = (cardHashNoise(scSeed, cardId, 104) - 0.5f) * 2.6f;
            scratches[s].cosA = std::cos(angle);
            scratches[s].sinA = std::sin(angle);
            scratches[s].curvature = (cardHashNoise(scSeed, cardId, 105) - 0.5f) * 0.0025f;
            scratches[s].sigma = 1.15f + 0.35f * cardHashNoise(scSeed, cardId, 106);
            scratches[s].strength = (wearLevel == CardWearLevel::Vintage ? 0.85f : (wearLevel == CardWearLevel::Played ? 0.60f : 0.35f));
        }

        // 2. Precompute 1D Edge Recession: Notches, Bite-Outs, Deckled Fibers & Indented Regions
        const int perimLen = 2 * (w + h);
        std::vector<float> edgeRecession(static_cast<size_t>(perimLen), 0.0f);
        std::vector<float> edgeScuffMod(static_cast<size_t>(perimLen), 0.5f);

        int numNotches = 0;
        float macroAmp = 0.0f;
        float deckleAmp = 0.0f;
        float bevelRadius = 3.2f;

        switch (wearLevel) {
            case CardWearLevel::Pristine:
                numNotches = 0;
                macroAmp = 0.0f;
                deckleAmp = 0.0f;
                bevelRadius = 2.4f;
                break;
            case CardWearLevel::Natural:
                numNotches = 2;
                macroAmp = 0.28f;
                deckleAmp = 0.18f * (1.0f + deckleFray * 0.25f);
                bevelRadius = 3.0f;
                break;
            case CardWearLevel::Played:
                numNotches = 5;
                macroAmp = 0.85f;
                deckleAmp = 0.35f * (1.0f + deckleFray * 0.25f);
                bevelRadius = 4.0f;
                break;
            case CardWearLevel::Vintage:
                numNotches = 8;
                macroAmp = 1.65f;
                deckleAmp = 0.65f * (1.0f + deckleFray * 0.25f);
                bevelRadius = 5.0f;
                break;
            default:
                break;
        }

        std::array<EdgeNotch, 12> notches;
        for (int k = 0; k < numNotches; ++k) {
            uint32_t nSeed = (static_cast<uint32_t>(cardId) * 0x9E3779B9u) ^ (static_cast<uint32_t>(k) * 0x6C62272Eu);
            float normPos = cardHashNoise(nSeed, cardId, 301);

            // In vintage decks, bias a couple of notches to corner areas (matching reference photo tears)
            if (wearLevel == CardWearLevel::Vintage && (k == 0 || k == 1)) {
                float cornerCenters[4] = {
                    4.0f,
                    static_cast<float>(w),
                    static_cast<float>(w + h),
                    static_cast<float>(2 * w + h)
                };
                int cornerIdx = (cardId + k) % 4;
                normPos = (cornerCenters[cornerIdx] + (cardHashNoise(nSeed, cardId, 305) - 0.5f) * 20.0f) / static_cast<float>(perimLen);
                if (normPos < 0.0f) normPos += 1.0f;
                if (normPos >= 1.0f) normPos -= 1.0f;
            }

            notches[k].sCenter = normPos * static_cast<float>(perimLen);
            float depthBase = (wearLevel == CardWearLevel::Vintage) ? 3.8f : 2.2f;
            if (wearLevel == CardWearLevel::Vintage && k < 2) depthBase = 6.2f;
            notches[k].depth = depthBase * (0.7f + 0.6f * cardHashNoise(nSeed, cardId, 302));
            notches[k].width = 12.0f + 18.0f * cardHashNoise(nSeed, cardId, 303);
            notches[k].raggedScale = 0.20f + 0.30f * cardHashNoise(nSeed, cardId, 304);
        }

        auto sampleSmoothPerimNoise = [&](float sPos, uint32_t salt, float wavelength) -> float {
            float coord = sPos / wavelength;
            int i0 = static_cast<int>(std::floor(coord));
            int i1 = i0 + 1;
            float t = coord - static_cast<float>(i0);
            float smoothT = t * t * (3.0f - 2.0f * t);
            float h0 = cardHashNoise(static_cast<uint32_t>(i0) ^ salt, cardId, 501);
            float h1 = cardHashNoise(static_cast<uint32_t>(i1) ^ salt, cardId, 501);
            return h0 * (1.0f - smoothT) + h1 * smoothT;
        };

        for (int s = 0; s < perimLen; ++s) {
            float uPerim = static_cast<float>(s) / static_cast<float>(perimLen);

            // Macro organic indentation curves (uneven wear from handling)
            float macro = 0.0f;
            if (macroAmp > 0.01f) {
                float wave1 = std::sin(uPerim * 6.2831853f * 2.0f + cardId * 0.73f);
                float wave2 = std::sin(uPerim * 6.2831853f * 5.0f + cardId * 1.41f);
                float wave3 = std::sin(uPerim * 6.2831853f * 11.0f + cardId * 2.19f);
                macro = (wave1 * 0.50f + wave2 * 0.35f + wave3 * 0.20f) * macroAmp;

                float gripBR = std::exp(-std::pow(uPerim - 0.42f, 2.0f) * 350.0f) * 1.6f;
                float gripBL = std::exp(-std::pow(uPerim - 0.64f, 2.0f) * 350.0f) * 1.8f;
                macro += (gripBR + gripBL) * macroAmp * 0.4f;
            }

            // Discrete torn notches and chipped bite-outs
            float notchRec = 0.0f;
            for (int k = 0; k < numNotches; ++k) {
                float ds = std::abs(static_cast<float>(s) - notches[k].sCenter);
                if (ds > static_cast<float>(perimLen) * 0.5f) {
                    ds = static_cast<float>(perimLen) - ds;
                }
                if (ds < notches[k].width) {
                    float t = ds / notches[k].width;
                    float shape = std::pow(std::max(0.0f, 1.0f - t * t), 1.8f);
                    float jag = 1.0f + (sampleSmoothPerimNoise(static_cast<float>(s), 0x510E527Fu ^ (static_cast<uint32_t>(k) * 19u), 7.0f) - 0.5f) * notches[k].raggedScale;
                    notchRec += shape * notches[k].depth * std::max(0.2f, jag);
                }
            }

            // Multi-scale soft deckled paper fibers (band-limited to prevent needle/comb spikes)
            float deckle = 0.0f;
            if (deckleAmp > 0.01f) {
                float n1 = sampleSmoothPerimNoise(static_cast<float>(s), 0x9E3779B9u, 14.0f);
                float n2 = sampleSmoothPerimNoise(static_cast<float>(s), 0x510E527Fu, 6.0f);
                deckle = (n1 * 0.65f + n2 * 0.35f) * deckleAmp;
            }

            edgeRecession[s] = std::max(0.0f, macro + notchRec + deckle);

            // Organic perimeter scuff variation so wear forms localized patches rather than a uniform border
            float sCoarse = sampleSmoothPerimNoise(static_cast<float>(s), 0xA341316Cu, 48.0f);
            float sMed    = sampleSmoothPerimNoise(static_cast<float>(s), 0xC8013EA4u, 16.0f);
            float notchBoost = std::clamp(notchRec * 0.30f, 0.0f, 0.55f);
            edgeScuffMod[s] = std::clamp(sCoarse * 0.65f + sMed * 0.35f + notchBoost, 0.12f, 1.0f);
        }

        // 5-tap Gaussian circular smoothing pass to eliminate single-pixel spike artifacts
        if (deckleAmp > 0.01f || numNotches > 0) {
            std::vector<float> smoothed(static_cast<size_t>(perimLen));
            constexpr float kG5[5] = { 0.06136f, 0.24477f, 0.38774f, 0.24477f, 0.06136f };
            for (int s = 0; s < perimLen; ++s) {
                float sum = 0.0f;
                for (int tap = -2; tap <= 2; ++tap) {
                    int pIdx = (s + tap) % perimLen;
                    if (pIdx < 0) pIdx += perimLen;
                    sum += edgeRecession[static_cast<size_t>(pIdx)] * kG5[tap + 2];
                }
                smoothed[static_cast<size_t>(s)] = sum;
            }
            edgeRecession = std::move(smoothed);
        }

        const float effRu = CardTextureCache::instance().effectiveRu();
        const float cornerR = (effRu <= 0.001f) ? 0.0f : std::max(1.0f, effRu * static_cast<float>(w));

        // 3. Precompute Organic Handling Smudges (Played & Vintage) with tight AABBs
        int numSmudges = 0;
        if (wearLevel == CardWearLevel::Played) numSmudges = 2;
        else if (wearLevel == CardWearLevel::Vintage) numSmudges = 4;

        std::array<DirtSmudge, 4> smudges;
        for (int m = 0; m < numSmudges; ++m) {
            const uint32_t smSeed = (static_cast<uint32_t>(cardId) * 0x85EBCA6Bu) ^
                                    (static_cast<uint32_t>(m) * 0xC2B2AE35u) ^ 0x51F3A11Du;
            // Bias smudges toward margins, corners, and grip zones where fingers/tables transfer grime
            const int zone = static_cast<int>(wearRand01(smSeed, cardId, 701) * 4.0f) & 3;
            float uPos = wearRand01(smSeed, cardId, 702);
            float vPos = wearRand01(smSeed, cardId, 703);
            if (zone == 0) {
                // Bottom-right / right thumb-fan zone
                uPos = 0.68f + 0.28f * uPos;
                vPos = 0.52f + 0.42f * vPos;
            } else if (zone == 1) {
                // Bottom-left / left edge
                uPos = 0.04f + 0.30f * uPos;
                vPos = 0.48f + 0.46f * vPos;
            } else if (zone == 2) {
                // Top corner/margin
                uPos = (uPos < 0.5f) ? (0.05f + 0.30f * uPos * 2.0f) : (0.65f + 0.30f * (uPos - 0.5f) * 2.0f);
                vPos = 0.05f + 0.28f * vPos;
            } else {
                // Occasional interior thumb/table scuff
                uPos = 0.16f + 0.68f * uPos;
                vPos = 0.16f + 0.68f * vPos;
            }

            DirtSmudge& sm = smudges[m];
            sm.cx = static_cast<float>(w) * uPos;
            sm.cy = static_cast<float>(h) * vPos;
            const float baseR = static_cast<float>(w) * (0.055f + 0.075f * wearRand01(smSeed, cardId, 704));
            const float aspect = 1.6f + 1.5f * wearRand01(smSeed, cardId, 705);
            sm.rx = baseR * aspect;
            sm.ry = baseR;
            const float angle = (wearRand01(smSeed, cardId, 706) - 0.5f) * 3.1415926f;
            sm.cosA = std::cos(angle);
            sm.sinA = std::sin(angle);
            const float baseStr = (wearLevel == CardWearLevel::Vintage) ? 0.24f : 0.16f;
            sm.strength = baseStr * (0.65f + 0.70f * wearRand01(smSeed, cardId, 707));
            sm.seed = smSeed;

            const float pad = std::max(sm.rx, sm.ry) * 1.35f;
            sm.minX = std::max(0, static_cast<int>(std::floor(sm.cx - pad)));
            sm.maxX = std::min(w - 1, static_cast<int>(std::ceil(sm.cx + pad)));
            sm.minY = std::max(0, static_cast<int>(std::floor(sm.cy - pad)));
            sm.maxY = std::min(h - 1, static_cast<int>(std::ceil(sm.cy + pad)));
        }

        // 4. Precompute Clustered Organic Foxing Patches (Vintage only) with tight AABBs
        int numFoxClusters = 0;
        std::array<FoxingCluster, 2> foxClusters;
        if (foxingStrength > 0.05f) {
            const uint32_t fcBase = static_cast<uint32_t>(cardId) * 0x27D4EB2Du ^ 0x4A1C9E37u;
            numFoxClusters = (wearRand01(fcBase, cardId, 720) > 0.45f) ? 2 : 1;
            for (int c = 0; c < numFoxClusters; ++c) {
                const uint32_t cSeed = fcBase ^ (static_cast<uint32_t>(c) * 0x9E3779B9u);
                FoxingCluster& fc = foxClusters[c];
                // Damp oxidation clusters naturally prefer edges/corners with occasional interior drift
                float u = wearRand01(cSeed, cardId, 721);
                float v = wearRand01(cSeed, cardId, 722);
                if (c == 0) {
                    u = (u < 0.5f) ? (0.08f + u * 0.44f) : (0.70f + (u - 0.5f) * 0.44f);
                }
                fc.cx = static_cast<float>(w) * std::clamp(u, 0.06f, 0.94f);
                fc.cy = static_cast<float>(h) * (0.08f + 0.84f * v);
                fc.rx = static_cast<float>(w) * (0.16f + 0.16f * wearRand01(cSeed, cardId, 723));
                fc.ry = static_cast<float>(h) * (0.12f + 0.14f * wearRand01(cSeed, cardId, 724));
                fc.strength = foxingStrength * (0.65f + 0.45f * wearRand01(cSeed, cardId, 725));
                fc.seed = cSeed;

                const float padX = fc.rx * 1.25f;
                const float padY = fc.ry * 1.25f;
                fc.minX = std::max(0, static_cast<int>(std::floor(fc.cx - padX)));
                fc.maxX = std::min(w - 1, static_cast<int>(std::ceil(fc.cx + padX)));
                fc.minY = std::max(0, static_cast<int>(std::floor(fc.cy - padY)));
                fc.maxY = std::min(h - 1, static_cast<int>(std::ceil(fc.cy + padY)));
            }
        }

        // 5. Precompute Rare, Subtle Coffee Stains (Played ~5.5%, Vintage ~10%) with tight AABBs
        int numCoffeeStains = 0;
        std::array<CoffeeStain, 3> coffeeStains;
        if (wearLevel == CardWearLevel::Played || wearLevel == CardWearLevel::Vintage) {
            const uint32_t cfSeed = static_cast<uint32_t>(cardId) * 0x6C62272Eu ^ 0x1B873593u;
            const bool isBack = (i >= CardTextureCache::kCardBackIndex);
            const float chance = (wearLevel == CardWearLevel::Vintage)
                ? (isBack ? 0.06f : 0.10f)
                : (isBack ? 0.04f : 0.055f);
            if (wearRand01(cfSeed, cardId, 740) < chance) {
                CoffeeStain& cs = coffeeStains[numCoffeeStains++];
                cs.active = true;
                cs.isRing = (wearRand01(cfSeed, cardId, 741) < 0.56f);
                cs.seed = cfSeed;
                cs.phase1 = wearRand01(cfSeed, cardId, 742) * 6.2831853f;
                cs.phase2 = wearRand01(cfSeed, cardId, 743) * 6.2831853f;
                cs.phase3 = wearRand01(cfSeed, cardId, 744) * 6.2831853f;
                const float baseStr = (wearLevel == CardWearLevel::Vintage) ? 0.38f : 0.25f;
                cs.strength = baseStr * (0.72f + 0.50f * wearRand01(cfSeed, cardId, 745));

                if (cs.isRing) {
                    // Mug-bottom arc clipping a corner or edge of the card
                    cs.radius = static_cast<float>(w) * (0.38f + 0.24f * wearRand01(cfSeed, cardId, 746));
                    cs.ringHalfWidth = 4.5f + 4.5f * wearRand01(cfSeed, cardId, 747);
                    cs.gapAngle = wearRand01(cfSeed, cardId, 748) * 6.2831853f;
                    cs.gapStrength = 0.25f + 0.45f * wearRand01(cfSeed, cardId, 749);

                    const int anchor = static_cast<int>(wearRand01(cfSeed, cardId, 750) * 6.0f) % 6;
                    const float jitter = (wearRand01(cfSeed, cardId, 751) - 0.5f) * 0.25f;
                    const float offset = cs.radius * (0.58f + 0.26f * wearRand01(cfSeed, cardId, 752));
                    switch (anchor) {
                        case 0: cs.cx = static_cast<float>(w) + offset * 0.65f; cs.cy = static_cast<float>(h) * (0.85f + jitter * 0.4f); break;
                        case 1: cs.cx = -offset * 0.65f; cs.cy = static_cast<float>(h) * (0.82f + jitter * 0.4f); break;
                        case 2: cs.cx = static_cast<float>(w) + offset * 0.65f; cs.cy = static_cast<float>(h) * (0.18f + jitter * 0.4f); break;
                        case 3: cs.cx = -offset * 0.65f; cs.cy = static_cast<float>(h) * (0.20f + jitter * 0.4f); break;
                        case 4: cs.cx = static_cast<float>(w) * (0.55f + jitter); cs.cy = static_cast<float>(h) + offset * 0.70f; break;
                        default: cs.cx = static_cast<float>(w) * (0.45f + jitter); cs.cy = -offset * 0.70f; break;
                    }
                    const float maxR = cs.radius * 1.15f + cs.ringHalfWidth * 2.5f;
                    cs.minX = std::max(0, static_cast<int>(std::floor(cs.cx - maxR)));
                    cs.maxX = std::min(w - 1, static_cast<int>(std::ceil(cs.cx + maxR)));
                    cs.minY = std::max(0, static_cast<int>(std::floor(cs.cy - maxR)));
                    cs.maxY = std::min(h - 1, static_cast<int>(std::ceil(cs.cy + maxR)));
                } else {
                    // Pooled coffee splash/droplet with capillary tide-line rim
                    cs.radius = static_cast<float>(w) * (0.055f + 0.075f * wearRand01(cfSeed, cardId, 746));
                    cs.cx = static_cast<float>(w) * (0.12f + 0.76f * wearRand01(cfSeed, cardId, 747));
                    cs.cy = static_cast<float>(h) * (0.10f + 0.80f * wearRand01(cfSeed, cardId, 748));
                    const float maxR = cs.radius * 1.38f;
                    cs.minX = std::max(0, static_cast<int>(std::floor(cs.cx - maxR)));
                    cs.maxX = std::min(w - 1, static_cast<int>(std::ceil(cs.cx + maxR)));
                    cs.minY = std::max(0, static_cast<int>(std::floor(cs.cy - maxR)));
                    cs.maxY = std::min(h - 1, static_cast<int>(std::ceil(cs.cy + maxR)));

                    // Add 1-2 tiny satellite micro-droplets near the main splash
                    const int numSat = (wearRand01(cfSeed, cardId, 753) > 0.45f) ? 2 : 1;
                    for (int sat = 0; sat < numSat && numCoffeeStains < 3; ++sat) {
                        const uint32_t sSeed = cfSeed ^ (static_cast<uint32_t>(sat + 1) * 0x9E3779B9u);
                        CoffeeStain& drop = coffeeStains[numCoffeeStains++];
                        drop.active = true;
                        drop.isRing = false;
                        drop.seed = sSeed;
                        const float ang = wearRand01(sSeed, cardId, 754) * 6.2831853f;
                        const float dist = cs.radius * (1.35f + 0.95f * wearRand01(sSeed, cardId, 755));
                        drop.cx = cs.cx + std::cos(ang) * dist;
                        drop.cy = cs.cy + std::sin(ang) * dist;
                        drop.radius = 4.0f + 5.5f * wearRand01(sSeed, cardId, 756);
                        drop.strength = cs.strength * (0.75f + 0.25f * wearRand01(sSeed, cardId, 757));
                        drop.phase1 = wearRand01(sSeed, cardId, 758) * 6.2831853f;
                        drop.phase2 = wearRand01(sSeed, cardId, 759) * 6.2831853f;
                        drop.phase3 = wearRand01(sSeed, cardId, 760) * 6.2831853f;
                        const float sMaxR = drop.radius * 1.40f;
                        drop.minX = std::max(0, static_cast<int>(std::floor(drop.cx - sMaxR)));
                        drop.maxX = std::min(w - 1, static_cast<int>(std::ceil(drop.cx + sMaxR)));
                        drop.minY = std::max(0, static_cast<int>(std::floor(drop.cy - sMaxR)));
                        drop.maxY = std::min(h - 1, static_cast<int>(std::ceil(drop.cy + sMaxR)));
                    }
                }
            }
        }

        for (int y = 0; y < h; ++y) {
            const float ny = (static_cast<float>(y) + 0.5f) * invH;

            for (int x = 0; x < w; ++x) {
                const size_t p = static_cast<size_t>(y * w + x) * 4;

                // Evaluate handling scratch displacement & shading
                float scratchDispX = 0.0f;
                float scratchDispY = 0.0f;
                float scratchHighlight = 0.0f;
                float scratchShadow = 0.0f;

                for (int s = 0; s < numScratches; ++s) {
                    const auto& sc = scratches[s];
                    float dx = static_cast<float>(x) - sc.x0;
                    float dy = static_cast<float>(y) - sc.y0;
                    float tProj = dx * sc.cosA + dy * sc.sinA;
                    if (tProj >= -4.0f && tProj <= sc.len + 4.0f) {
                        float perp = -dx * sc.sinA + dy * sc.cosA - sc.curvature * tProj * tProj;
                        float dPerpAbs = std::abs(perp);
                        if (dPerpAbs < 3.2f * sc.sigma) {
                            float g = std::exp(-perp * perp / (2.0f * sc.sigma * sc.sigma));
                            float disp = std::sin(perp * 1.4f) * g * 2.0f * sc.strength;
                            scratchDispX += -sc.sinA * disp;
                            scratchDispY += sc.cosA * disp;
                            if (perp < 0.0f) {
                                scratchHighlight += -perp * g * 0.16f * sc.strength;
                            } else {
                                scratchShadow += perp * g * 0.22f * sc.strength;
                            }
                        }
                    }
                }

                int sampleX = x;
                int sampleY = y;
                if (std::abs(scratchDispX) > 0.05f || std::abs(scratchDispY) > 0.05f) {
                    sampleX = std::clamp(x + static_cast<int>(std::round(scratchDispX)), 0, w - 1);
                    sampleY = std::clamp(y + static_cast<int>(std::round(scratchDispY)), 0, h - 1);
                }
                const size_t sp = static_cast<size_t>(sampleY * w + sampleX) * 4;

                float r = static_cast<float>(src.rgba[sp + 0]);
                float g = static_cast<float>(src.rgba[sp + 1]);
                float b = static_cast<float>(src.rgba[sp + 2]);
                const float a = static_cast<float>(src.rgba[sp + 3]);
                if (a < 10.0f) {
                    dst.rgba[p + 0] = 0;
                    dst.rgba[p + 1] = 0;
                    dst.rgba[p + 2] = 0;
                    dst.rgba[p + 3] = 0;
                    continue;
                }

                // Subtle 5-tap alpha-safe ink-diffusion blur (softens crisp digital edges into aged printed cardstock)
                if (contentBlur > 0.01f && sampleX > 0 && sampleX < w - 1 && sampleY > 0 && sampleY < h - 1) {
                    const size_t spL = sp - 4;
                    const size_t spR = sp + 4;
                    const size_t spU = sp - static_cast<size_t>(w) * 4;
                    const size_t spD = sp + static_cast<size_t>(w) * 4;
                    float sumR = 0.0f, sumG = 0.0f, sumB = 0.0f;
                    float wSum = 0.0f;
                    if (src.rgba[spL + 3] >= 10) { sumR += src.rgba[spL + 0]; sumG += src.rgba[spL + 1]; sumB += src.rgba[spL + 2]; wSum += 1.0f; }
                    if (src.rgba[spR + 3] >= 10) { sumR += src.rgba[spR + 0]; sumG += src.rgba[spR + 1]; sumB += src.rgba[spR + 2]; wSum += 1.0f; }
                    if (src.rgba[spU + 3] >= 10) { sumR += src.rgba[spU + 0]; sumG += src.rgba[spU + 1]; sumB += src.rgba[spU + 2]; wSum += 1.0f; }
                    if (src.rgba[spD + 3] >= 10) { sumR += src.rgba[spD + 0]; sumG += src.rgba[spD + 1]; sumB += src.rgba[spD + 2]; wSum += 1.0f; }
                    if (wSum > 0.5f) {
                        const float invWsum = 1.0f / wSum;
                        r = r * (1.0f - contentBlur) + (sumR * invWsum) * contentBlur;
                        g = g * (1.0f - contentBlur) + (sumG * invWsum) * contentBlur;
                        b = b * (1.0f - contentBlur) + (sumB * invWsum) * contentBlur;
                    }
                }

                const float nx = (static_cast<float>(x) + 0.5f) * invW;
                const float dxEdge = static_cast<float>(std::min(x, (w - 1) - x));
                const float dyEdge = static_cast<float>(std::min(y, (h - 1) - y));
                float minEdgeDist = std::min(dxEdge, dyEdge);

                if (cornerR > 0.5f) {
                    if (x < cornerR && y < cornerR) {
                        float qx = cornerR - static_cast<float>(x);
                        float qy = cornerR - static_cast<float>(y);
                        minEdgeDist = std::min(minEdgeDist, cornerR - std::sqrt(qx * qx + qy * qy));
                    } else if (x > (w - 1) - cornerR && y < cornerR) {
                        float qx = static_cast<float>(x) - ((w - 1) - cornerR);
                        float qy = cornerR - static_cast<float>(y);
                        minEdgeDist = std::min(minEdgeDist, cornerR - std::sqrt(qx * qx + qy * qy));
                    } else if (x < cornerR && y > (h - 1) - cornerR) {
                        float qx = cornerR - static_cast<float>(x);
                        float qy = static_cast<float>(y) - ((h - 1) - cornerR);
                        minEdgeDist = std::min(minEdgeDist, cornerR - std::sqrt(qx * qx + qy * qy));
                    } else if (x > (w - 1) - cornerR && y > (h - 1) - cornerR) {
                        float qx = static_cast<float>(x) - ((w - 1) - cornerR);
                        float qy = static_cast<float>(y) - ((h - 1) - cornerR);
                        minEdgeDist = std::min(minEdgeDist, cornerR - std::sqrt(qx * qx + qy * qy));
                    }
                }

                int perimS = 0;
                float dxIn = 0.0f, dyIn = 0.0f;
                float tx = 0.0f, ty = 0.0f;

                if (y <= (h - 1 - y) && x >= y && (w - 1 - x) >= y) {
                    perimS = std::clamp(x, 0, w - 1);
                    dxIn = 0.0f; dyIn = 1.0f;
                    tx = 1.0f; ty = 0.0f;
                } else if ((w - 1 - x) <= x && y >= (w - 1 - x) && (h - 1 - y) >= (w - 1 - x)) {
                    perimS = w + std::clamp(y, 0, h - 1);
                    dxIn = -1.0f; dyIn = 0.0f;
                    tx = 0.0f; ty = 1.0f;
                } else if ((h - 1 - y) <= y && x >= (h - 1 - y) && (w - 1 - x) >= (h - 1 - y)) {
                    perimS = w + h + std::clamp((w - 1) - x, 0, w - 1);
                    dxIn = 0.0f; dyIn = -1.0f;
                    tx = -1.0f; ty = 0.0f;
                } else {
                    perimS = 2 * w + h + std::clamp((h - 1) - y, 0, h - 1);
                    dxIn = 1.0f; dyIn = 0.0f;
                    tx = 0.0f; ty = -1.0f;
                }
                perimS = std::clamp(perimS, 0, perimLen - 1);

                const float recession = edgeRecession[perimS];
                const float effectiveDist = minEdgeDist - recession;

                // Transparent notched areas & missing edge parts
                if (effectiveDist < -0.8f) {
                    dst.rgba[p + 0] = 0;
                    dst.rgba[p + 1] = 0;
                    dst.rgba[p + 2] = 0;
                    dst.rgba[p + 3] = 0;
                    continue;
                }

                // 0. Pre-Stock Color Mode Transform (runs before Stock & Wear so physical finishes layer authentically)
                if (colorMode != CardColorMode::None) {
                    const float cLum = 0.299f * r + 0.587f * g + 0.114f * b;
                    const float cMax = std::max(r, std::max(g, b));
                    const float cMin = std::min(r, std::min(g, b));
                    const float chroma = cMax - cMin;
                    const bool isFace = (i < 52);
                    const size_t suitIdx = isFace ? (i / 13) : 99; // 0=Spades, 1=Hearts, 2=Diamonds, 3=Clubs

                    switch (colorMode) {
                        case CardColorMode::FourColor: {
                            if (isFace) {
                                if (suitIdx == 2) {
                                    // Diamonds: remap red ink -> vivid Royal Blue (#195CD6)
                                    const float redDom = std::clamp((r - std::max(g, b) - 22.0f) / 72.0f, 0.0f, 1.0f);
                                    if (redDom > 0.01f) {
                                        const float shade = std::clamp(r / 210.0f, 0.25f, 1.15f);
                                        const float tR = std::clamp(24.0f * shade, 0.0f, 255.0f);
                                        const float tG = std::clamp(96.0f * shade, 0.0f, 255.0f);
                                        const float tB = std::clamp(220.0f * shade, 0.0f, 255.0f);
                                        r = r * (1.0f - redDom) + tR * redDom;
                                        g = g * (1.0f - redDom) + tG * redDom;
                                        b = b * (1.0f - redDom) + tB * redDom;
                                    }
                                } else if (suitIdx == 3) {
                                    // Clubs: remap dark neutral ink -> rich Emerald Green (#127D3B)
                                    const float neutral = 1.0f - std::clamp((chroma - 22.0f) / 42.0f, 0.0f, 1.0f);
                                    const float darkInk = std::clamp((140.0f - cLum) / 100.0f, 0.0f, 1.0f) * neutral;
                                    if (darkInk > 0.01f) {
                                        const float shade = std::clamp(0.65f + (cLum / 140.0f) * 0.55f, 0.55f, 1.25f);
                                        const float tR = std::clamp(18.0f * shade, 0.0f, 255.0f);
                                        const float tG = std::clamp(128.0f * shade, 0.0f, 255.0f);
                                        const float tB = std::clamp(58.0f * shade, 0.0f, 255.0f);
                                        r = r * (1.0f - darkInk) + tR * darkInk;
                                        g = g * (1.0f - darkInk) + tG * darkInk;
                                        b = b * (1.0f - darkInk) + tB * darkInk;
                                    }
                                }
                            }
                            break;
                        }
                        case CardColorMode::DarkInvert: {
                            // Hue-preserving luminance inversion: white paper -> charcoal, black ink -> silver-white,
                            // while chromatic suit hues (red hearts, blue/gold courts) stay true to hue!
                            const float satFactor = std::clamp(chroma / 120.0f, 0.0f, 1.0f);
                            const float invLum = 255.0f - cLum;
                            const float targetLum = invLum * (1.0f - satFactor * 0.45f) + std::max(cLum, 132.0f) * (satFactor * 0.45f);
                            const float delta = targetLum - cLum;
                            r = std::clamp(r + delta, 16.0f, 246.0f);
                            g = std::clamp(g + delta, 16.0f, 246.0f);
                            b = std::clamp(b + delta, 18.0f, 248.0f);
                            break;
                        }
                        case CardColorMode::NoirRed: {
                            // Sin City Noir: high-contrast silver monochrome except vivid crimson reds
                            const float norm = cLum / 255.0f;
                            const float noir = std::clamp(((norm - 0.5f) * 1.18f + 0.5f) * 255.0f, 0.0f, 255.0f);
                            const float redKeep = std::clamp((r - std::max(g, b) - 24.0f) / 68.0f, 0.0f, 1.0f);
                            const float crR = std::clamp(r * 1.08f, 0.0f, 255.0f);
                            const float crG = g * 0.78f;
                            const float crB = b * 0.78f;
                            r = noir * (1.0f - redKeep) + crR * redKeep;
                            g = noir * (1.0f - redKeep) + crG * redKeep;
                            b = noir * (1.0f - redKeep) + crB * redKeep;
                            break;
                        }
                        case CardColorMode::NoirGold: {
                            // Noir + 24K Gold: high-contrast monochrome with red suits shifted into rich 24K gold
                            const float norm = cLum / 255.0f;
                            const float noir = std::clamp(((norm - 0.5f) * 1.16f + 0.5f) * 255.0f, 0.0f, 255.0f);
                            const float redDom = std::clamp((r - std::max(g, b) - 24.0f) / 68.0f, 0.0f, 1.0f);
                            const float shade = std::clamp(r / 205.0f, 0.35f, 1.12f);
                            const float gR = std::clamp(232.0f * shade, 0.0f, 255.0f);
                            const float gG = std::clamp(190.0f * shade, 0.0f, 255.0f);
                            const float gB = std::clamp(68.0f  * shade, 0.0f, 255.0f);
                            r = noir * (1.0f - redDom) + gR * redDom;
                            g = noir * (1.0f - redDom) + gG * redDom;
                            b = noir * (1.0f - redDom) + gB * redDom;
                            break;
                        }
                        case CardColorMode::Monochrome: {
                            const float norm = cLum / 255.0f;
                            const float mono = std::clamp(((norm - 0.5f) * 1.10f + 0.5f) * 255.0f, 0.0f, 255.0f);
                            r = mono;
                            g = mono;
                            b = mono;
                            break;
                        }
                        case CardColorMode::WarmSepia: {
                            const float sR = std::clamp(cLum * 1.08f + 12.0f, 0.0f, 255.0f);
                            const float sG = std::clamp(cLum * 0.94f + 4.0f,  0.0f, 255.0f);
                            const float sB = std::clamp(cLum * 0.72f - 6.0f,  0.0f, 255.0f);
                            r = r * 0.14f + sR * 0.86f;
                            g = g * 0.14f + sG * 0.86f;
                            b = b * 0.14f + sB * 0.86f;
                            break;
                        }
                        case CardColorMode::ColorblindSafe: {
                            // Deuteranopia / Protanopia-safe Okabe-Ito inspired suit palette:
                            // Hearts -> vivid Vermilion-Orange (#E65C00), Diamonds -> Cobalt Blue (#0072B2)
                            if (isFace && (suitIdx == 1 || suitIdx == 2)) {
                                const float redDom = std::clamp((r - std::max(g, b) - 22.0f) / 72.0f, 0.0f, 1.0f);
                                if (redDom > 0.01f) {
                                    const float shade = std::clamp(r / 205.0f, 0.30f, 1.12f);
                                    const float tR = std::clamp((suitIdx == 1 ? 236.0f : 12.0f)  * shade, 0.0f, 255.0f);
                                    const float tG = std::clamp((suitIdx == 1 ? 96.0f  : 118.0f) * shade, 0.0f, 255.0f);
                                    const float tB = std::clamp((suitIdx == 1 ? 8.0f   : 204.0f) * shade, 0.0f, 255.0f);
                                    r = r * (1.0f - redDom) + tR * redDom;
                                    g = g * (1.0f - redDom) + tG * redDom;
                                    b = b * (1.0f - redDom) + tB * redDom;
                                }
                            }
                            break;
                        }
                        case CardColorMode::HighContrast: {
                            // Boosted tonal separation + punchy suit saturation for low-vision legibility
                            const float contrastR = std::clamp((r - 128.0f) * 1.24f + 128.0f, 0.0f, 255.0f);
                            const float contrastG = std::clamp((g - 128.0f) * 1.24f + 128.0f, 0.0f, 255.0f);
                            const float contrastB = std::clamp((b - 128.0f) * 1.24f + 128.0f, 0.0f, 255.0f);
                            const float newLum = 0.299f * contrastR + 0.587f * contrastG + 0.114f * contrastB;
                            r = std::clamp(newLum + (contrastR - newLum) * 1.32f, 0.0f, 255.0f);
                            g = std::clamp(newLum + (contrastG - newLum) * 1.32f, 0.0f, 255.0f);
                            b = std::clamp(newLum + (contrastB - newLum) * 1.32f, 0.0f, 255.0f);
                            break;
                        }
                        default:
                            break;
                    }
                }

                // 1. Physical Paper Stock Microstructure
                float stockMod = 1.0f;
                switch (cardStock) {
                    case CardStock::CasinoLinen: {
                        // Modern casino air-cushion linen finish: dual-frequency cross-hatch dimple embossing
                        const float fx = static_cast<float>(x);
                        const float fy = static_cast<float>(y);
                        const float kGrid = 1.1424f; // 2*pi / 5.5
                        const float wx = std::sin(fx * kGrid);
                        const float wy = std::cos(fy * kGrid);
                        const float relief = (std::cos(fx * kGrid) + std::sin(fy * kGrid)) * 0.45f;
                        const float linen = (wx * wy * 0.75f + relief * 0.55f);
                        stockMod = 1.0f + linen * stockStrength;
                        break;
                    }
                    case CardStock::AntiqueLaid: {
                        // Traditional laid paper from wire mould sieves (as in reference deck)
                        const float fx = static_cast<float>(x);
                        const float fy = static_cast<float>(y);
                        const float kLaid = 1.18f;
                        const float wireWarp = std::sin(fx * 0.035f) * 1.8f;
                        const float laid = std::sin((fy + wireWarp) * kLaid);
                        const float chainMod = std::fmod(fx + 21.0f, 42.0f) - 21.0f;
                        const float chainDist = std::fabs(chainMod);
                        const float chain = std::exp(-chainDist * chainDist * 0.18f) * 0.65f;
                        const float grain = (static_cast<float>((x * 37 ^ y * 131) & 0xFF) / 255.0f - 0.5f) * 0.45f;
                        const float macroPulp = std::sin(nx * 7.0f) * std::cos(ny * 5.0f) * 0.25f;
                        const float laidTexture = laid * 0.70f - chain + grain + macroPulp;
                        stockMod = 1.0f + laidTexture * stockStrength;
                        break;
                    }
                    case CardStock::CottonRag: {
                        // Heavy fibrous cotton rag pasteboard with multi-directional organic pulp tooth
                        const float macroCloud = (std::sin(nx * 9.0f) * std::cos(ny * 7.0f) + std::sin((nx + ny) * 11.0f) * 0.5f) * 0.40f;
                        const uint32_t fHash1 = (static_cast<uint32_t>(x / 3) * 0x85EBCA6Bu) ^ (static_cast<uint32_t>(y / 3) * 0xC2B2AE35u);
                        const uint32_t fHash2 = (static_cast<uint32_t>(x / 2) * 0x7FED1631u) ^ (static_cast<uint32_t>(y / 2) * 0x510E527Fu);
                        const float fiber1 = (static_cast<float>(fHash1 & 0xFFFFu) / 32767.5f) - 1.0f;
                        const float fiber2 = (static_cast<float>(fHash2 & 0xFFFFu) / 32767.5f) - 1.0f;
                        float fleck = 0.0f;
                        if ((fHash2 & 0x1FFFu) < 22) {
                            fleck = -0.55f;
                        }
                        const float rag = macroCloud + fiber1 * 0.45f + fiber2 * 0.35f + fleck;
                        stockMod = 1.0f + rag * stockStrength;
                        break;
                    }
                    case CardStock::SmoothParchment: {
                        const float vellumMottle = (std::sin(nx * 6.0f) * std::cos(ny * 5.0f) + std::cos((nx - ny) * 8.0f) * 0.5f) * 0.50f;
                        const uint32_t pHash = (static_cast<uint32_t>(x) * 0x9E3779B9u) ^ (static_cast<uint32_t>(y) * 0x85EBCA6Bu);
                        const float fineGrain = (static_cast<float>(pHash & 0xFFFu) / 2047.5f) - 1.0f;
                        stockMod = 1.0f + (vellumMottle * 0.65f + fineGrain * 0.35f) * stockStrength;
                        break;
                    }
                    case CardStock::PlasticGloss: {
                        // Optically sleek casino plastic: virtually zero pulp grain
                        stockMod = 1.0f;
                        break;
                    }
                    case CardStock::GildedFoil: {
                        // Subtle anisotropic stamped metallic micro-sheen
                        const float fx = static_cast<float>(x);
                        const float fy = static_cast<float>(y);
                        const float brush = std::sin(fx * 0.85f + fy * 0.14f) * 0.35f;
                        const float luster = std::sin((nx + ny) * 5.5f) * 0.35f;
                        stockMod = 1.0f + (brush + luster) * (stockStrength * 0.55f);
                        break;
                    }
                    case CardStock::FrostedGold: {
                        // Embossed 24K frosted/sandblasted gold-foil PET/PVC micro-pebble grain:
                        // Dual-scale crystalline facets (1px sharp sparkle + 2px pebble) + broad sheen
                        const uint32_t h1 = (static_cast<uint32_t>(x) * 0x9E3779B9u) ^ (static_cast<uint32_t>(y) * 0x85EBCA6Bu);
                        const uint32_t h2 = ((static_cast<uint32_t>(x) >> 1) * 0xC2B2AE35u) ^ ((static_cast<uint32_t>(y) >> 1) * 0x27D4EB2Du);
                        const float fineFacet = (static_cast<float>((h1 ^ (h1 >> 13)) & 0xFFFu) / 2047.5f) - 1.0f;
                        const float pebble    = (static_cast<float>((h2 ^ (h2 >> 11)) & 0xFFFu) / 2047.5f) - 1.0f;
                        const float spark = fineFacet * std::fabs(fineFacet);
                        const float macro = std::sin((nx * 2.4f - ny * 1.6f) * 3.14159f) * 0.14f;
                        const float effStr = std::max(stockStrength, 0.14f);
                        stockMod = 1.0f + (spark * 0.72f + pebble * 0.42f + macro) * (effStr * 1.85f);
                        break;
                    }
                    case CardStock::ObsidianPVC: {
                        // Ultra-fine bead-blasted waterproof matte black PVC polymer micro-grain
                        uint32_t bh = (static_cast<uint32_t>(x) * 0x9E3779B9u) ^ (static_cast<uint32_t>(y) * 0x85EBCA6Bu);
                        bh ^= (bh >> 13);
                        bh *= 0x27D4EB2Du;
                        const float bead = (static_cast<float>((bh ^ (bh >> 15)) & 0xFFFu) / 2047.5f) - 1.0f;
                        stockMod = 1.0f + bead * 0.18f;
                        break;
                    }
                    default:
                        break;
                }

                // 2. Paper Stock Tone & Substrate Radiance
                const float lum = 0.299f * r + 0.587f * g + 0.114f * b;
                const float whiteMask = std::clamp((lum - 160.0f) / 75.0f, 0.0f, 1.0f);
                const bool isObsidianStock = (cardStock == CardStock::ObsidianPVC);
                if (isObsidianStock) {
                    const float fx = static_cast<float>(x);
                    const float fy = static_cast<float>(y);
                    const float cMax = std::max(r, std::max(g, b));
                    const float cMin = std::min(r, std::min(g, b));
                    const float chroma = cMax - cMin;
                    const float neutralMask = 1.0f - std::clamp((chroma - 22.0f) / 48.0f, 0.0f, 1.0f);

                    // Fine bead-blasted polymer speckle + subtle embossed guilloche ridge for hot-stamped foil
                    const float beadDelta = (stockMod - 1.0f); // ~[-0.18, +0.18]
                    const float beadSpark = (beadDelta > 0.0f) ? (beadDelta * beadDelta * 145.0f) : 0.0f;
                    const float pvcR = std::clamp(20.0f + beadDelta * 26.0f + beadSpark, 7.0f, 72.0f);
                    const float pvcG = std::clamp(21.0f + beadDelta * 27.0f + beadSpark, 8.0f, 74.0f);
                    const float pvcB = std::clamp(24.0f + beadDelta * 29.0f + beadSpark * 1.06f, 10.0f, 78.0f);

                    if (i < CardTextureCache::kCardBackIndex) {
                        const float foilRidge = 1.0f + std::sin((fx * 0.62f + fy * 0.44f) + std::sin(fx * 0.13f - fy * 0.11f) * 3.0f) * 0.085f;
                        auto sampleBorderLum = [&](int bx, int by) noexcept -> float {
                            const int cx = std::clamp(bx, 0, w - 1);
                            const int cy = std::clamp(by, 0, h - 1);
                            const size_t bp = (static_cast<size_t>(cy) * w + cx) * 4;
                            return 0.299f * src.rgba[bp + 0] + 0.587f * src.rgba[bp + 1] + 0.114f * src.rgba[bp + 2];
                        };
                        const float borderLum = 0.25f * (
                            sampleBorderLum(w / 2, static_cast<int>(h * 0.025f)) +
                            sampleBorderLum(w / 2, static_cast<int>(h * 0.975f)) +
                            sampleBorderLum(static_cast<int>(w * 0.025f), h / 2) +
                            sampleBorderLum(static_cast<int>(w * 0.975f), h / 2)
                        );
                        if (borderLum < 110.0f) {
                            auto smoothstep = [](float e0, float e1, float v) noexcept {
                                const float t = std::clamp((v - e0) / std::max(1e-5f, e1 - e0), 0.0f, 1.0f);
                                return t * t * (3.0f - 2.0f * t);
                            };
                            const float silverInk = smoothstep(38.0f, 128.0f, lum);
                            const float neutR = pvcR * (1.0f - silverInk) + std::clamp(r * foilRidge, 0.0f, 255.0f) * silverInk;
                            const float neutG = pvcG * (1.0f - silverInk) + std::clamp(g * foilRidge, 0.0f, 255.0f) * silverInk;
                            const float neutB = pvcB * (1.0f - silverInk) + std::clamp(b * foilRidge, 0.0f, 255.0f) * silverInk;
                            const float chrInk = smoothstep(26.0f, 88.0f, cMax);
                            const float chrR = pvcR * (1.0f - chrInk) + std::clamp(r * 1.08f * foilRidge, 0.0f, 255.0f) * chrInk;
                            const float chrG = pvcG * (1.0f - chrInk) + std::clamp(g * 1.08f * foilRidge, 0.0f, 255.0f) * chrInk;
                            const float chrB = pvcB * (1.0f - chrInk) + std::clamp(b * 1.08f * foilRidge, 0.0f, 255.0f) * chrInk;
                            r = chrR * (1.0f - neutralMask) + neutR * neutralMask;
                            g = chrG * (1.0f - neutralMask) + neutG * neutralMask;
                            b = chrB * (1.0f - neutralMask) + neutB * neutralMask;
                        } else {
                            // Card faces: neutral white stock -> bead-blasted black PVC,
                            // neutral dark ink -> hot-stamped Silver Foil,
                            // chromatic ink (crimson, 4-color blue/green, noir-gold, colorblind) -> hot-stamped Metallic Foil preserving hue!
                            const float darkInk = 1.0f - std::clamp(lum / 225.0f, 0.0f, 1.0f);
                            const float sR = std::clamp(206.0f * foilRidge, 0.0f, 255.0f);
                            const float sG = std::clamp(212.0f * foilRidge, 0.0f, 255.0f);
                            const float sB = std::clamp(222.0f * foilRidge, 0.0f, 255.0f);
                            const float neutR = pvcR * (1.0f - darkInk) + sR * darkInk;
                            const float neutG = pvcG * (1.0f - darkInk) + sG * darkInk;
                            const float neutB = pvcB * (1.0f - darkInk) + sB * darkInk;

                            if (neutralMask >= 0.99f) {
                                r = neutR;
                                g = neutG;
                                b = neutB;
                            } else {
                                // Chromatic foil pip/artwork: boost vibrancy slightly and stamp embossed foil ridges
                                const float pipAlpha = std::clamp((255.0f - cMin) / 165.0f, 0.0f, 1.0f);
                                const float fR = std::clamp(r * 1.08f * foilRidge, 0.0f, 255.0f);
                                const float fG = std::clamp(g * 1.08f * foilRidge, 0.0f, 255.0f);
                                const float fB = std::clamp(b * 1.08f * foilRidge, 0.0f, 255.0f);
                                const float chrR = pvcR * (1.0f - pipAlpha) + fR * pipAlpha;
                                const float chrG = pvcG * (1.0f - pipAlpha) + fG * pipAlpha;
                                const float chrB = pvcB * (1.0f - pipAlpha) + fB * pipAlpha;
                                r = chrR * (1.0f - neutralMask) + neutR * neutralMask;
                                g = chrG * (1.0f - neutralMask) + neutG * neutralMask;
                                b = chrB * (1.0f - neutralMask) + neutB * neutralMask;
                            }
                        }
                    } else {
                        // Card backs: turn neutral white/ivory borders into sleek matte black PVC,
                        // while preserving dark grounds & hot-stamped gold/colored artwork
                        const float borderBlend = whiteMask * neutralMask * 0.96f;
                        if (borderBlend > 0.01f) {
                            r = r * (1.0f - borderBlend) + pvcR * borderBlend;
                            g = g * (1.0f - borderBlend) + pvcG * borderBlend;
                            b = b * (1.0f - borderBlend) + pvcB * borderBlend;
                        } else {
                            const float backMod = 1.0f + beadDelta * 0.28f;
                            r = std::clamp(r * backMod, 0.0f, 255.0f);
                            g = std::clamp(g * backMod, 0.0f, 255.0f);
                            b = std::clamp(b * backMod, 0.0f, 255.0f);
                        }
                    }
                } else if (whiteMask > 0.0f) {
                    float paperTargetR = 250.0f - sepiaShift * 26.0f;
                    float paperTargetG = 244.0f - sepiaShift * 38.0f;
                    float paperTargetB = 232.0f - sepiaShift * 62.0f;
                    float blend = whiteMask * paperWarmth;

                    if (cardStock == CardStock::AntiqueLaid) {
                        paperTargetR -= 3.0f;
                        paperTargetB -= 6.0f;
                    } else if (cardStock == CardStock::CottonRag) {
                        paperTargetR -= 4.0f;
                        paperTargetG -= 3.0f;
                        paperTargetB -= 9.0f;
                    } else if (cardStock == CardStock::SmoothParchment) {
                        paperTargetR += 2.0f;
                        paperTargetB -= 3.0f;
                    } else if (cardStock == CardStock::PlasticGloss) {
                        // Neutral bright white synthetic stock (resists pulp yellowing)
                        paperTargetR = 252.0f - sepiaShift * 8.0f;
                        paperTargetG = 252.0f - sepiaShift * 10.0f;
                        paperTargetB = 250.0f - sepiaShift * 14.0f;
                    } else if (cardStock == CardStock::GildedFoil) {
                        // Warm champagne-tinted luxury collector stock
                        paperTargetR = std::min(255.0f, paperTargetR + 4.0f);
                        paperTargetG = std::min(255.0f, paperTargetG + 1.0f);
                        paperTargetB = std::max(0.0f, paperTargetB - 8.0f);
                    } else if (cardStock == CardStock::FrostedGold) {
                        // Full-face 24K embossed gold-foil laminate: transforms neutral white stock into solid gold
                        const float cMax = std::max(r, std::max(g, b));
                        const float cMin = std::min(r, std::min(g, b));
                        const float neutralMask = 1.0f - std::clamp((cMax - cMin - 20.0f) / 52.0f, 0.0f, 1.0f);
                        paperTargetR = 224.0f - sepiaShift * 18.0f;
                        paperTargetG = 186.0f - sepiaShift * 24.0f;
                        paperTargetB = 78.0f  - sepiaShift * 18.0f;
                        blend = whiteMask * neutralMask * 0.96f;
                    }

                    r = r * (1.0f - blend) + paperTargetR * blend;
                    g = g * (1.0f - blend) + paperTargetG * blend;
                    b = b * (1.0f - blend) + paperTargetB * blend;

                    r = std::clamp(r * stockMod, 0.0f, 255.0f);
                    g = std::clamp(g * stockMod, 0.0f, 255.0f);
                    b = std::clamp(b * stockMod, 0.0f, 255.0f);
                } else {
                    const float inkFactor = (cardStock == CardStock::FrostedGold) ? 0.24f : 0.45f;
                    const float inkMod = 1.0f + (stockMod - 1.0f) * inkFactor;
                    r = std::clamp(r * inkMod, 0.0f, 255.0f);
                    g = std::clamp(g * inkMod, 0.0f, 255.0f);
                    b = std::clamp(b * inkMod, 0.0f, 255.0f);
                }

                // 3. Printing Press Ink Softening & Black Lift (skipped for ObsidianPVC / ObsidianCrimson foil-on-black)
                if (!isObsidianStock) {
                if (r > 140.0f && r > (g + b) * 0.9f) {
                    const float redTargetR = 196.0f - sepiaShift * 26.0f;
                    const float redTargetG = 34.0f  + sepiaShift * 14.0f;
                    const float redTargetB = 34.0f  - sepiaShift * 10.0f;
                    const float inkBlend = inkSoftening * std::clamp((r - (g + b) * 0.9f) / 100.0f, 0.0f, 1.0f);
                    r = r * (1.0f - inkBlend) + redTargetR * inkBlend;
                    g = g * (1.0f - inkBlend) + redTargetG * inkBlend;
                    b = b * (1.0f - inkBlend) + redTargetB * inkBlend;
                } else if (lum < 55.0f) {
                    const float blackLiftR = 24.0f + sepiaShift * 24.0f;
                    const float blackLiftG = 24.0f + sepiaShift * 16.0f;
                    const float blackLiftB = 28.0f + sepiaShift * 8.0f;
                    const float blackBlend = inkSoftening * (1.0f - lum / 55.0f);
                    r = r * (1.0f - blackBlend) + blackLiftR * blackBlend;
                    g = g * (1.0f - blackBlend) + blackLiftG * blackBlend;
                    b = b * (1.0f - blackBlend) + blackLiftB * blackBlend;
                }
                }

                // 3b. Global Content Desaturation, Sun-Fade & Micro Ink-Rub (affects all colors, court art & backs)
                if (contentDesat > 0.005f) {
                    const float curLum = 0.299f * r + 0.587f * g + 0.114f * b;
                    const float effDesat = std::clamp(contentDesat * (1.0f + cardAgeVariance * 0.35f), 0.0f, 0.45f);
                    // Blend toward warm-tinted luminance so aged pigments fade warmly rather than cold grey
                    const float warmGrayR = curLum;
                    const float warmGrayG = curLum * (1.0f - sepiaShift * 0.025f);
                    const float warmGrayB = curLum * (1.0f - sepiaShift * 0.075f);
                    r = r * (1.0f - effDesat) + warmGrayR * effDesat;
                    g = g * (1.0f - effDesat) + warmGrayG * effDesat;
                    b = b * (1.0f - effDesat) + warmGrayB * effDesat;

                    // Subtle high-point ink rub-off on raised paper grain peaks (Played & Vintage)
                    if (whiteMask < 0.85f && stockMod > 1.0f) {
                        const float rubAmt = std::clamp((stockMod - 1.0f) * contentDesat * 0.65f * (1.0f - whiteMask), 0.0f, 0.14f);
                        const float subR = 236.0f - sepiaShift * 24.0f;
                        const float subG = 228.0f - sepiaShift * 34.0f;
                        const float subB = 212.0f - sepiaShift * 52.0f;
                        r = r * (1.0f - rubAmt) + subR * rubAmt;
                        g = g * (1.0f - rubAmt) + subG * rubAmt;
                        b = b * (1.0f - rubAmt) + subB * rubAmt;
                    }
                }

                // Common substrate coupling: grime/stains settle into paper stock valleys and attenuate slightly on dark inks
                const float grainValleyMod = std::clamp(1.0f - (stockMod - 1.0f) * 1.45f, 0.72f, 1.28f);
                const float inkGrimeAtten = 0.45f + 0.55f * std::clamp(lum * (1.0f / 255.0f), 0.0f, 1.0f);

                // 4a. Organic Handling Smudges (Played & Vintage) - AABB-culled, domain-warped fBM
                if (numSmudges > 0) {
                    float totalSmudge = 0.0f;
                    const float fx = static_cast<float>(x);
                    const float fy = static_cast<float>(y);
                    for (int m = 0; m < numSmudges; ++m) {
                        const auto& sm = smudges[m];
                        if (x < sm.minX || x > sm.maxX || y < sm.minY || y > sm.maxY) continue;
                        const float dxS = fx - sm.cx;
                        const float dyS = fy - sm.cy;
                        const float lu = (dxS * sm.cosA + dyS * sm.sinA) / sm.rx;
                        const float lv = (-dxS * sm.sinA + dyS * sm.cosA) / sm.ry;
                        const float rSq = lu * lu + lv * lv;
                        if (rSq < 1.55f) {
                            const float wx = (wearValueNoise2D(fx * 0.055f, fy * 0.055f, sm.seed ^ 0x11u) - 0.5f) * 0.55f;
                            const float wy = (wearValueNoise2D(fx * 0.055f + 13.7f, fy * 0.055f - 9.3f, sm.seed ^ 0x22u) - 0.5f) * 0.55f;
                            const float wDistSq = (lu + wx) * (lu + wx) + (lv + wy) * (lv + wy);
                            if (wDistSq < 1.0f) {
                                const float env = (1.0f - wDistSq) * (1.0f - wDistSq);
                                const float mottle = wearFbm2D(fx * 0.085f + wx * 2.0f, fy * 0.085f + wy * 2.0f, sm.seed ^ 0x33u, 2);
                                totalSmudge += env * wearSmoothstep(0.28f, 0.85f, mottle) * sm.strength;
                            }
                        }
                    }
                    if (totalSmudge > 0.001f) {
                        const float smAmt = std::clamp(totalSmudge * grainValleyMod * inkGrimeAtten, 0.0f, 0.42f);
                        // Warm grey-taupe skin-oil & dust tone (not saturated orange)
                        r *= (1.0f - smAmt * 0.32f);
                        g *= (1.0f - smAmt * 0.36f);
                        b *= (1.0f - smAmt * 0.44f);
                    }
                }

                // 4b. Clustered Organic Foxing & Oxidation (Vintage only) - domain-warped fibrous patches, zero grid/circles
                if (numFoxClusters > 0) {
                    float totalFox = 0.0f;
                    const float fx = static_cast<float>(x);
                    const float fy = static_cast<float>(y);
                    for (int c = 0; c < numFoxClusters; ++c) {
                        const auto& fc = foxClusters[c];
                        if (x < fc.minX || x > fc.maxX || y < fc.minY || y > fc.maxY) continue;
                        const float ux = (fx - fc.cx) / fc.rx;
                        const float uy = (fy - fc.cy) / fc.ry;
                        const float rSq = ux * ux + uy * uy;
                        if (rSq < 1.35f) {
                            const float warpX = (wearValueNoise2D(fx * 0.045f, fy * 0.045f, fc.seed ^ 0x41u) - 0.5f) * 14.0f;
                            const float warpY = (wearValueNoise2D(fx * 0.045f + 7.1f, fy * 0.045f + 19.3f, fc.seed ^ 0x52u) - 0.5f) * 14.0f;
                            const float wx = fx + warpX;
                            const float wy = fy + warpY;
                            const float wUx = (wx - fc.cx) / fc.rx;
                            const float wUy = (wy - fc.cy) / fc.ry;
                            const float wRSq = wUx * wUx + wUy * wUy;
                            if (wRSq < 1.0f) {
                                const float clusterEnv = (1.0f - wRSq);
                                // Irregular jagged foxing flecks + faint damp oxidation halo
                                const float fleckN = wearFbm2D(wx * 0.11f, wy * 0.11f, fc.seed ^ 0x63u, 2);
                                const float flecks = wearSmoothstep(0.60f, 0.86f, fleckN);
                                const float cloudN = wearValueNoise2D(wx * 0.032f, wy * 0.032f, fc.seed ^ 0x74u);
                                const float cloud = wearSmoothstep(0.46f, 0.84f, cloudN) * 0.24f;
                                totalFox += clusterEnv * (flecks * 0.58f + cloud) * fc.strength;
                            }
                        }
                    }
                    if (totalFox > 0.001f) {
                        const float foxAmt = std::clamp(totalFox * grainValleyMod * inkGrimeAtten, 0.0f, 0.52f);
                        // Authentic warm ochre-amber cellulose oxidation
                        r *= (1.0f - foxAmt * 0.30f);
                        g *= (1.0f - foxAmt * 0.48f);
                        b *= (1.0f - foxAmt * 0.72f);
                    }
                }

                // 4c. Rarer Coffee Stains (Played & Vintage) - capillary tide-line rim + translucent amber wash
                if (numCoffeeStains > 0) {
                    float totalWash = 0.0f;
                    float totalRim = 0.0f;
                    const float fx = static_cast<float>(x);
                    const float fy = static_cast<float>(y);
                    for (int csIdx = 0; csIdx < numCoffeeStains; ++csIdx) {
                        const auto& cs = coffeeStains[csIdx];
                        if (!cs.active || x < cs.minX || x > cs.maxX || y < cs.minY || y > cs.maxY) continue;

                        const float dxC = fx - cs.cx;
                        const float dyC = fy - cs.cy;
                        const float dist = std::sqrt(dxC * dxC + dyC * dyC);
                        const float theta = std::atan2(dyC, dxC);

                        // Organic angular harmonics + fiber wicking noise to break circularity
                        const float fiberN = wearValueNoise2D(fx * 0.095f, fy * 0.095f, cs.seed ^ 0x91u) - 0.5f;
                        const float angWarp = std::sin(theta * 2.0f + cs.phase1) * 0.075f +
                                              std::sin(theta * 5.0f + cs.phase2) * 0.038f +
                                              std::sin(theta * 9.0f + cs.phase3) * 0.018f;

                        if (cs.isRing) {
                            // Mug-bottom arc: thin annulus with double capillary tide-lines and subtle dry gap
                            const float rPerturbed = cs.radius * (1.0f + angWarp * 0.35f) + fiberN * 3.8f;
                            const float dFromRing = std::abs(dist - rPerturbed);
                            if (dFromRing < cs.ringHalfWidth * 2.2f) {
                                // Subtle angular fade where the cup rim was drier
                                const float gapCos = 0.5f + 0.5f * std::cos(theta - cs.gapAngle);
                                const float wetness = 1.0f - cs.gapStrength * gapCos * gapCos;
                                const float uRing = dFromRing / cs.ringHalfWidth;
                                if (uRing < 1.35f) {
                                    const float mottle = 0.65f + 0.55f * wearValueNoise2D(fx * 0.07f, fy * 0.07f, cs.seed ^ 0xA2u);
                                    // Crisp capillary tide-line along outer & inner edges of the mug rim contact
                                    const float edgeLine = std::exp(-std::pow((uRing - 0.88f) / 0.22f, 2.0f));
                                    const float bandWash = wearSmoothstep(1.15f, 0.20f, uRing) * 0.42f;
                                    totalWash += bandWash * mottle * wetness * cs.strength;
                                    totalRim  += edgeLine * (0.65f + 0.35f * mottle) * wetness * cs.strength;
                                }
                            } else if (dist < rPerturbed) {
                                // Very faint translucent coffee film inside the mug ring
                                const float innerFade = wearSmoothstep(rPerturbed * 0.68f, rPerturbed - cs.ringHalfWidth, dist);
                                if (innerFade > 0.01f) {
                                    const float filmN = wearValueNoise2D(fx * 0.05f, fy * 0.05f, cs.seed ^ 0xB3u);
                                    totalWash += innerFade * filmN * 0.14f * cs.strength;
                                }
                            }
                        } else {
                            // Pooled coffee splash/droplet: pale mottled interior + dark sharp capillary outer rim
                            const float effR = cs.radius * (1.0f + angWarp + fiberN * 0.16f);
                            const float rNorm = dist / std::max(1.5f, effR);
                            if (rNorm < 1.12f) {
                                const float mottle = 0.55f + 0.70f * wearFbm2D(fx * 0.075f, fy * 0.075f, cs.seed ^ 0xC4u, 2);
                                // Interior wash thins slightly in the middle and builds toward the pinned rim
                                const float interiorMask = wearSmoothstep(1.04f, 0.92f, rNorm);
                                const float radialGrad = 0.58f + 0.42f * std::clamp(rNorm, 0.0f, 1.0f);
                                const float tideLine = std::exp(-std::pow((rNorm - 0.96f) / 0.068f, 2.0f));
                                totalWash += interiorMask * radialGrad * mottle * 0.36f * cs.strength;
                                totalRim  += tideLine * (0.65f + 0.35f * mottle) * 0.82f * cs.strength;
                            }
                        }
                    }

                    if (totalWash > 0.001f || totalRim > 0.001f) {
                        const float coffeeAtten = (0.50f + 0.50f * std::clamp(lum * (1.0f / 255.0f), 0.0f, 1.0f)) * grainValleyMod;
                        const float wash = std::clamp(totalWash * coffeeAtten, 0.0f, 0.30f);
                        const float rim  = std::clamp(totalRim * coffeeAtten, 0.0f, 0.42f);
                        // Coffee optical absorption: strongest in blue, moderate in green, lightest in red
                        r *= (1.0f - wash * 0.18f) * (1.0f - rim * 0.42f);
                        g *= (1.0f - wash * 0.36f) * (1.0f - rim * 0.62f);
                        b *= (1.0f - wash * 0.58f) * (1.0f - rim * 0.78f);
                    }
                }

                // 5. Perimeter Handling Patina & Finger Oils (Played & Vintage)
                if (edgePatina > 0.01f) {
                    const float cdx = (nx - 0.5f) * 2.0f;
                    const float cdy = (ny - 0.5f) * 2.0f;
                    const float rDist = std::sqrt(cdx * cdx + cdy * cdy) * 0.70710678f;

                    // Asymmetric thumb grip zones
                    const float thumbBR = std::exp(-((nx - 0.88f) * (nx - 0.88f) * 14.0f + (ny - 0.92f) * (ny - 0.92f) * 10.0f));
                    const float thumbBL = std::exp(-((nx - 0.12f) * (nx - 0.12f) * 14.0f + (ny - 0.92f) * (ny - 0.92f) * 10.0f));
                    const float thumbSide = std::exp(-((nx - 0.96f) * (nx - 0.96f) * 20.0f + (ny - 0.50f) * (ny - 0.50f) * 8.0f)) * 0.6f;
                    float thumbPatina = (thumbBR + thumbBL * 0.75f + thumbSide) * 0.18f;

                    // Break up smooth Gaussian thumb & edge grime with mottled skin-oil noise on Played & Vintage
                    float patinaMottle = 1.0f;
                    if (edgePatina > 0.30f && (rDist > 0.42f || thumbPatina > 0.015f)) {
                        const float nMottle = wearFbm2D(static_cast<float>(x) * 0.042f, static_cast<float>(y) * 0.042f,
                                                        static_cast<uint32_t>(cardId) * 0x517CC1B7u ^ 0x3D1A9u, 2);
                        patinaMottle = 0.58f + 0.84f * nMottle;
                        thumbPatina *= patinaMottle;
                    }

                    const float edgeVignette = std::pow(std::clamp(rDist, 0.0f, 1.0f), 2.2f) *
                                               (0.16f + cardAgeVariance * 0.10f) * (0.72f + 0.28f * patinaMottle);
                    float vignette = (edgeVignette + thumbPatina) * edgePatina;

                    r *= (1.0f - vignette * 0.55f);
                    g *= (1.0f - vignette * 0.75f);
                    b *= (1.0f - vignette * 1.15f);
                }

                // 6. Exposed Paper Pulp Core & Subtle 3D Edge Shading (wrapping around notches!)
                // Account for actual card content luminance so dark backgrounds show subtle abraded/soiled
                // ink wear rather than a uniform bright white-ish border.
                const float lightnessFactor = std::clamp((lum / 255.0f - 0.12f) / 0.70f, 0.0f, 1.0f);
                const float scuffMod = edgeScuffMod[perimS];
                const float widthScale = (0.18f + 0.27f * lightnessFactor) + (0.32f + 0.33f * lightnessFactor) * scuffMod;
                const float pulpWidth = (1.5f + edgeScuff * 6.5f) * widthScale;
                if (edgeScuff > 0.01f && effectiveDist > 0.0f && effectiveDist <= pulpWidth) {
                    const float basePulpR = 240.0f - sepiaShift * 16.0f;
                    const float basePulpG = 232.0f - sepiaShift * 26.0f;
                    const float basePulpB = 210.0f - sepiaShift * 44.0f;

                    // On dark card content, blend toward a muted, ink-stained weathered fiber tone
                    const float mutedR = r * 0.45f + (122.0f - sepiaShift * 12.0f) * 0.55f;
                    const float mutedG = g * 0.45f + (114.0f - sepiaShift * 18.0f) * 0.55f;
                    const float mutedB = b * 0.45f + (100.0f - sepiaShift * 24.0f) * 0.55f;

                    const float pulpR = mutedR + (basePulpR - mutedR) * lightnessFactor;
                    const float pulpG = mutedG + (basePulpG - mutedG) * lightnessFactor;
                    const float pulpB = mutedB + (basePulpB - mutedB) * lightnessFactor;

                    const float contentIntensity = (0.34f + 0.66f * lightnessFactor) * (0.40f + 0.60f * scuffMod);
                    float pulpIntensity = std::clamp((pulpWidth - effectiveDist) / pulpWidth, 0.0f, 1.0f) * edgeScuff * 0.92f * contentIntensity;
                    uint32_t tSeed = static_cast<uint32_t>(perimS * 3) ^ (static_cast<uint32_t>(cardId) * 0x31u);
                    float pulpTooth = 1.0f + (cardHashNoise(tSeed, cardId, 601) - 0.5f) * 0.12f;
                    r = (r * (1.0f - pulpIntensity) + pulpR * pulpIntensity) * pulpTooth;
                    g = (g * (1.0f - pulpIntensity) + pulpG * pulpIntensity) * pulpTooth;
                    b = (b * (1.0f - pulpIntensity) + pulpB * pulpIntensity) * pulpTooth;
                }

                if (effectiveDist <= bevelRadius) {
                    int sPrev = (perimS == 0) ? (perimLen - 1) : (perimS - 1);
                    int sNext = (perimS + 1 >= perimLen) ? 0 : (perimS + 1);
                    float dRec_ds = (edgeRecession[sNext] - edgeRecession[sPrev]) * 0.5f;
                    float grad_s = -dRec_ds;

                    float gx = dxIn + tx * grad_s;
                    float gy = dyIn + ty * grad_s;
                    float gLen = std::sqrt(gx * gx + gy * gy);
                    if (gLen > 0.001f) {
                        float nx2d = gx / gLen;
                        float ny2d = gy / gLen;

                        float uB = std::clamp(effectiveDist / bevelRadius, 0.0f, 1.0f);
                        float nz = std::sin(uB * 1.5707963f);
                        float nRim = std::cos(uB * 1.5707963f);
                        float bnx = -nx2d * nRim;
                        float bny = -ny2d * nRim;

                        constexpr float kLx = -0.473f;
                        constexpr float kLy = -0.473f;
                        constexpr float kLz = 0.743f;

                        float nDotL = bnx * kLx + bny * kLy + nz * kLz;
                        float relShade = (nDotL - kLz) * 0.65f;

                        float hDotN = bnx * -0.32f + bny * -0.32f + nz * 0.89f;
                        float specAtten = (1.0f - edgeScuff * 0.65f) * (0.28f + 0.72f * lightnessFactor);
                        float spec = 0.0f;
                        if (hDotN > 0.82f) {
                            float h2 = hDotN * hDotN;
                            float h4 = h2 * h2;
                            float h8 = h4 * h4;
                            spec = (h8 * h4 * h2) * 0.35f * specAtten;
                        }

                        float ao = std::clamp(effectiveDist / 1.5f, 0.68f, 1.0f);
                        float lightMod = std::clamp(1.0f + relShade, 0.48f, 1.45f) * ao;

                        r = std::clamp(r * lightMod + spec * 255.0f, 0.0f, 255.0f);
                        g = std::clamp(g * lightMod + spec * 250.0f, 0.0f, 255.0f);
                        b = std::clamp(b * lightMod + spec * 235.0f, 0.0f, 255.0f);
                    }
                }

                // 7. Organic Handling Crease (Vintage & Played)
                if (creaseStrength > 0.05f) {
                    const float creaseAngle = (static_cast<float>(cardId % 7) - 3.0f) * 0.15f;
                    const float creaseY = static_cast<float>(h) * (0.35f + 0.05f * static_cast<float>(cardId % 5));
                    const float distToCrease = std::fabs(static_cast<float>(y) - creaseY - (static_cast<float>(x) - static_cast<float>(w) * 0.5f) * creaseAngle);
                    if (distToCrease < 3.5f) {
                        const float foldSign = (static_cast<float>(y) > creaseY) ? 1.0f : -1.0f;
                        const float foldEffect = std::exp(-distToCrease * distToCrease / 3.0f) * foldSign * 0.08f * creaseStrength;
                        r = std::clamp(r * (1.0f + foldEffect), 0.0f, 255.0f);
                        g = std::clamp(g * (1.0f + foldEffect), 0.0f, 255.0f);
                        b = std::clamp(b * (1.0f + foldEffect), 0.0f, 255.0f);
                    }
                }

                // 8. Hairline Scratch Micro-Relief (sunward highlight & groove shadow)
                if (scratchShadow > 0.001f || scratchHighlight > 0.001f) {
                    r = std::clamp(r * (1.0f - scratchShadow) + scratchHighlight * 255.0f, 0.0f, 255.0f);
                    g = std::clamp(g * (1.0f - scratchShadow) + scratchHighlight * 242.0f, 0.0f, 255.0f);
                    b = std::clamp(b * (1.0f - scratchShadow) + scratchHighlight * 215.0f, 0.0f, 255.0f);
                }

                float finalA = a;
                if (effectiveDist <= 0.4f) {
                    finalA *= std::clamp((effectiveDist + 0.8f) / 1.2f, 0.0f, 1.0f);
                }

                dst.rgba[p + 0] = static_cast<uint8_t>(std::clamp(r, 0.0f, 255.0f));
                dst.rgba[p + 1] = static_cast<uint8_t>(std::clamp(g, 0.0f, 255.0f));
                dst.rgba[p + 2] = static_cast<uint8_t>(std::clamp(b, 0.0f, 255.0f));
                dst.rgba[p + 3] = static_cast<uint8_t>(std::clamp(finalA, 0.0f, 255.0f));
            }
        }
}

static void ensureCardBackVariantsPopulated(
    std::array<CardTexture, CardTextureCache::kTotalTextures>& textures
) {
    const auto& primary = textures[CardTextureCache::kCardBackIndex];
    if (primary.width <= 0 || primary.height <= 0 || primary.rgba.empty()) {
        return;
    }
    for (size_t v = 1; v < CardTextureCache::kCardBackVariants; ++v) {
        auto& dst = textures[CardTextureCache::kCardBackIndex + v];
        if (dst.width != primary.width || dst.height != primary.height || dst.rgba.size() != primary.rgba.size()) {
            dst = primary;
        }
    }
}

static bool sampleTextureEdgeColor(const CardTexture& tex, float& outR, float& outG, float& outB) noexcept {
    if (tex.width < 16 || tex.height < 16) return false;
    const bool hasRgba = tex.rgba.size() >= static_cast<size_t>(tex.width * tex.height * 4);
    const bool hasArgb = tex.argb32.size() >= static_cast<size_t>(tex.width * tex.height);
    if (!hasRgba && !hasArgb) return false;

    const int w = tex.width;
    const int h = tex.height;
    const int insetX = std::clamp(w / 60, 2, 6);
    const int insetY = std::clamp(h / 80, 2, 6);
    const int xStart = w / 5;
    const int xEnd = w - w / 5;
    const int yStart = h / 5;
    const int yEnd = h - h / 5;

    double sumR = 0.0, sumG = 0.0, sumB = 0.0;
    int count = 0;
    auto samplePx = [&](int px, int py) {
        if (px < 0 || px >= w || py < 0 || py >= h) return;
        const size_t idx = static_cast<size_t>(py * w + px);
        uint8_t r = 0, g = 0, b = 0, a = 0;
        if (hasRgba) {
            r = tex.rgba[idx * 4 + 0];
            g = tex.rgba[idx * 4 + 1];
            b = tex.rgba[idx * 4 + 2];
            a = tex.rgba[idx * 4 + 3];
        } else {
            uint32_t c = tex.argb32[idx];
            a = static_cast<uint8_t>((c >> 24) & 0xFF);
            r = static_cast<uint8_t>((c >> 16) & 0xFF);
            g = static_cast<uint8_t>((c >> 8) & 0xFF);
            b = static_cast<uint8_t>(c & 0xFF);
        }
        if (a < 200) return;
        sumR += static_cast<double>(r);
        sumG += static_cast<double>(g);
        sumB += static_cast<double>(b);
        ++count;
    };

    const int xStep = std::max(1, (xEnd - xStart) / 16);
    const int yStep = std::max(1, (yEnd - yStart) / 16);
    for (int x = xStart; x < xEnd; x += xStep) {
        samplePx(x, insetY);
        samplePx(x, h - 1 - insetY);
    }
    for (int y = yStart; y < yEnd; y += yStep) {
        samplePx(insetX, y);
        samplePx(w - 1 - insetX, y);
    }
    if (count == 0) return false;
    const double inv = 1.0 / (255.0 * static_cast<double>(count));
    outR = static_cast<float>(sumR * inv);
    outG = static_cast<float>(sumG * inv);
    outB = static_cast<float>(sumB * inv);
    return true;
}

static bool applyCardConditioning(
    const std::array<CardTexture, CardTextureCache::kTotalTextures>& srcTextures,
    std::array<CardTexture, CardTextureCache::kTotalTextures>& dstTextures,
    CardWearLevel wearLevel,
    CardStock cardStock,
    const std::function<bool(float progress, const char* desc)>& onProgress = nullptr,
    CardColorMode colorMode = CardColorMode::None
) {
    auto resolveSrc = [&srcTextures](size_t idx) -> const CardTexture& {
        if (idx >= CardTextureCache::kCardBackIndex && srcTextures[idx].rgba.empty()) {
            return srcTextures[CardTextureCache::kCardBackIndex];
        }
        return srcTextures[idx];
    };

    if (cardStock == CardStock::None && wearLevel == CardWearLevel::Pristine && colorMode == CardColorMode::None) {
        for (size_t i = 0; i < CardTextureCache::kTotalTextures; ++i) {
            if (onProgress && (i % 13 == 0 || i == CardTextureCache::kCardBackIndex)) {
                float frac = static_cast<float>(i) / static_cast<float>(CardTextureCache::kTotalTextures);
                if (!onProgress(frac, "Copying crisp unconditioned card artwork...")) {
                    return false;
                }
            }
            const CardTexture& src = resolveSrc(i);
            dstTextures[i].width = src.width;
            dstTextures[i].height = src.height;
            dstTextures[i].rgba = src.rgba;
        }
        return true;
    }

    WearParams wp = getWearParams(wearLevel, cardStock);

    if (!onProgress) {
        #pragma omp parallel for schedule(dynamic, 2)
        for (int i = 0; i < static_cast<int>(CardTextureCache::kTotalTextures); ++i) {
            const size_t idx = static_cast<size_t>(i);
            conditionSingleCard(resolveSrc(idx), dstTextures[idx], idx, wearLevel, cardStock, wp, colorMode);
        }
        return true;
    }

    // Process in parallel chunks so progress/cancellation callbacks stay strictly on the calling thread
    constexpr size_t kChunkSize = 8;
    for (size_t base = 0; base < CardTextureCache::kTotalTextures; base += kChunkSize) {
        const size_t end = std::min(base + kChunkSize, CardTextureCache::kTotalTextures);
        float frac = static_cast<float>(base) / static_cast<float>(CardTextureCache::kTotalTextures);
        char desc[128];
        if (base >= CardTextureCache::kCardBackIndex) {
            std::snprintf(desc, sizeof(desc), "Conditioning Card Back...");
        } else {
            std::snprintf(desc, sizeof(desc), "Conditioning cards %zu-%zu/54...",
                          std::min<size_t>(base + 1, 54), std::min<size_t>(end, 54));
        }
        if (!onProgress(frac, desc)) {
            return false;
        }
        #pragma omp parallel for schedule(dynamic, 1)
        for (int i = static_cast<int>(base); i < static_cast<int>(end); ++i) {
            const size_t idx = static_cast<size_t>(i);
            conditionSingleCard(resolveSrc(idx), dstTextures[idx], idx, wearLevel, cardStock, wp, colorMode);
        }
    }
    return true;
}

static void bakeThemeCardBack(CardTexture& back, DeckThemeId theme, int cardW, int cardH) {
    back.width = cardW;
    back.height = cardH;
    back.rgba.resize(static_cast<size_t>(cardW * cardH * 4));

    const float pad = std::max(6.0f, static_cast<float>(cardW) * 0.065f);
    const float padInner = pad + std::max(4.0f, static_cast<float>(cardW) * 0.045f);

    for (int y = 0; y < cardH; ++y) {
        float ny = static_cast<float>(y) / static_cast<float>(cardH);
        for (int x = 0; x < cardW; ++x) {
            size_t p = static_cast<size_t>(y * cardW + x) * 4;
            uint8_t r = 240, g = 232, b = 214, a = 255;

            if (theme == DeckThemeId::SolEngineClassic) {
                // Crisp minimal card back in solid charcoal with clean geometric inner border
                r = 24; g = 24; b = 27;
                if (x >= pad && x < cardW - pad && y >= pad && y < cardH - pad) {
                    if (x == static_cast<int>(pad) || x == static_cast<int>(cardW - pad - 1) ||
                        y == static_cast<int>(pad) || y == static_cast<int>(cardH - pad - 1)) {
                        r = 63; g = 63; b = 70;
                    }
                }
            } else if (theme == DeckThemeId::SteampunkAi) {
                // Warm antique ivory border with Victorian brass & copper filigree
                r = 248; g = 242; b = 230;
                if (x >= pad && x < cardW - pad && y >= pad && y < cardH - pad) {
                    float t = ny;
                    r = static_cast<uint8_t>(58.0f + 16.0f * t);
                    g = static_cast<uint8_t>(28.0f + 10.0f * t);
                    b = static_cast<uint8_t>(24.0f + 10.0f * t);

                    // Polished brass outer border
                    float dEdgeX = std::min(x - pad, (cardW - pad) - x);
                    float dEdgeY = std::min(y - pad, (cardH - pad) - y);
                    if (dEdgeX <= 1.8f || dEdgeY <= 1.8f) {
                        r = 200; g = 150; b = 62;
                    }

                    // Inner copper line
                    if (x >= padInner && x < cardW - padInner && y >= padInner && y < cardH - padInner) {
                        float dInnerX = std::min(x - padInner, (cardW - padInner) - x);
                        float dInnerY = std::min(y - padInner, (cardH - padInner) - y);
                        if (dInnerX <= 1.0f || dInnerY <= 1.0f) {
                            r = 184; g = 115; b = 51;
                        }
                    }
                }
            } else if (theme == DeckThemeId::Anime) {
                // Crisp anime cardstock with midnight navy / luminous sapphire & gold celestial frame
                r = 248; g = 250; b = 255;
                if (x >= pad && x < cardW - pad && y >= pad && y < cardH - pad) {
                    float t = ny;
                    r = static_cast<uint8_t>(18.0f + 12.0f * t);
                    g = static_cast<uint8_t>(24.0f + 16.0f * t);
                    b = static_cast<uint8_t>(44.0f + 26.0f * t);

                    float dEdgeX = std::min(x - pad, (cardW - pad) - x);
                    float dEdgeY = std::min(y - pad, (cardH - pad) - y);
                    if (dEdgeX <= 1.8f || dEdgeY <= 1.8f) {
                        r = 255; g = 183; b = 3;
                    }

                    if (x >= padInner && x < cardW - padInner && y >= padInner && y < cardH - padInner) {
                        float dInnerX = std::min(x - padInner, (cardW - padInner) - x);
                        float dInnerY = std::min(y - padInner, (cardH - padInner) - y);
                        if (dInnerX <= 1.0f || dInnerY <= 1.0f) {
                            r = 58; g = 134; b = 255;
                        }

                        float cx = static_cast<float>(cardW) * 0.5f;
                        float cy = static_cast<float>(cardH) * 0.5f;
                        float dx = std::abs(static_cast<float>(x) - cx) / (static_cast<float>(cardW) * 0.18f);
                        float dy = std::abs(static_cast<float>(y) - cy) / (static_cast<float>(cardH) * 0.18f);
                        if (dx + dy <= 1.0f || (dx <= 0.2f && dy <= 0.7f) || (dy <= 0.2f && dx <= 0.7f)) {
                            r = 255; g = 183; b = 3;
                        }
                    }
                }
            } else if (theme == DeckThemeId::Cyberpunk) {
                // Dark obsidian cardstock with neon cyan brackets and hot magenta circuit trace
                r = 12; g = 16; b = 23;
                if (x >= pad && x < cardW - pad && y >= pad && y < cardH - pad) {
                    float t = ny;
                    r = static_cast<uint8_t>(10.0f + 6.0f * t);
                    g = static_cast<uint8_t>(14.0f + 8.0f * t);
                    b = static_cast<uint8_t>(25.0f + 16.0f * t);

                    float dEdgeX = std::min(x - pad, (cardW - pad) - x);
                    float dEdgeY = std::min(y - pad, (cardH - pad) - y);
                    if (dEdgeX <= 1.8f || dEdgeY <= 1.8f) {
                        r = 0; g = 240; b = 255;
                    }

                    if (x >= padInner && x < cardW - padInner && y >= padInner && y < cardH - padInner) {
                        float dInnerX = std::min(x - padInner, (cardW - padInner) - x);
                        float dInnerY = std::min(y - padInner, (cardH - padInner) - y);
                        if (dInnerX <= 1.0f || dInnerY <= 1.0f) {
                            r = 255; g = 0; b = 127;
                        }

                        float cx = static_cast<float>(cardW) * 0.5f;
                        float cy = static_cast<float>(cardH) * 0.5f;
                        float dx = std::abs(static_cast<float>(x) - cx) / (static_cast<float>(cardW) * 0.16f);
                        float dy = std::abs(static_cast<float>(y) - cy) / (static_cast<float>(cardH) * 0.16f);
                        if (dx + dy <= 1.0f && dx + dy >= 0.82f) {
                            r = 0; g = 240; b = 255;
                        } else if (dx + dy <= 0.45f) {
                            r = 255; g = 230; b = 0;
                        }
                    }
                }
            } else if (theme == DeckThemeId::BaroqueNoir || theme == DeckThemeId::Custom) {
                // Dark Baroque Noir: deep charcoal/obsidian with sculpted antique silver border and central medallion
                r = 24; g = 26; b = 30; // Dark slate border
                if (x >= pad && x < cardW - pad && y >= pad && y < cardH - pad) {
                    float t = ny;
                    r = static_cast<uint8_t>(18.0f + 10.0f * t);
                    g = static_cast<uint8_t>(20.0f + 10.0f * t);
                    b = static_cast<uint8_t>(24.0f + 12.0f * t);

                    // Chiseled antique silver outer border
                    float dEdgeX = std::min(x - pad, (cardW - pad) - x);
                    float dEdgeY = std::min(y - pad, (cardH - pad) - y);
                    if (dEdgeX <= 1.8f || dEdgeY <= 1.8f) {
                        r = 192; g = 196; b = 204;
                    }

                    // Inner silver relief filigree line
                    if (x >= padInner && x < cardW - padInner && y >= padInner && y < cardH - padInner) {
                        float dInnerX = std::min(x - padInner, (cardW - padInner) - x);
                        float dInnerY = std::min(y - padInner, (cardH - padInner) - y);
                        if (dInnerX <= 1.2f || dInnerY <= 1.2f) {
                            r = 140; g = 145; b = 155;
                        }

                        // Center Baroque Diamond Medallion
                        float cx = static_cast<float>(cardW) * 0.5f;
                        float cy = static_cast<float>(cardH) * 0.5f;
                        float dx = std::abs(static_cast<float>(x) - cx) / (static_cast<float>(cardW) * 0.16f);
                        float dy = std::abs(static_cast<float>(y) - cy) / (static_cast<float>(cardH) * 0.16f);
                        if (dx + dy <= 1.0f && dx + dy >= 0.80f) {
                            r = 192; g = 196; b = 204; // Bright antique silver rim
                        } else if (dx + dy < 0.80f && dx + dy >= 0.35f) {
                            r = 45; g = 48; b = 56;  // Deep relief dark field
                        } else if (dx + dy < 0.35f) {
                            r = 210; g = 215; b = 224; // Central silver flourish core
                        }
                    }
                }
            } else if (theme == DeckThemeId::BaroqueLight) {
                // Luminous Baroque Light: warm ivory/alabaster cardstock with sculpted dark pewter border & blooming ruby medallion
                r = 246; g = 244; b = 238;
                if (x >= pad && x < cardW - pad && y >= pad && y < cardH - pad) {
                    float t = ny;
                    r = static_cast<uint8_t>(242.0f + 6.0f * t);
                    g = static_cast<uint8_t>(239.0f + 6.0f * t);
                    b = static_cast<uint8_t>(232.0f + 6.0f * t);

                    // Chiseled dark pewter outer relief border
                    float dEdgeX = std::min(x - pad, (cardW - pad) - x);
                    float dEdgeY = std::min(y - pad, (cardH - pad) - y);
                    if (dEdgeX <= 2.0f || dEdgeY <= 2.0f) {
                        r = 45; g = 48; b = 55;
                    }

                    // Inner dark acanthus relief frame line
                    if (x >= padInner && x < cardW - padInner && y >= padInner && y < cardH - padInner) {
                        float dInnerX = std::min(x - padInner, (cardW - padInner) - x);
                        float dInnerY = std::min(y - padInner, (cardH - padInner) - y);
                        if (dInnerX <= 1.2f || dInnerY <= 1.2f) {
                            r = 75; g = 80; b = 90;
                        }

                        // Center Blooming Ruby Diamond Medallion
                        float cx = static_cast<float>(cardW) * 0.5f;
                        float cy = static_cast<float>(cardH) * 0.5f;
                        float dx = std::abs(static_cast<float>(x) - cx) / (static_cast<float>(cardW) * 0.18f);
                        float dy = std::abs(static_cast<float>(y) - cy) / (static_cast<float>(cardH) * 0.18f);
                        if (dx + dy <= 1.0f) {
                            // Outer sculpted dark silver relief casing
                            r = 45; g = 48; b = 55;
                            // Inner glowing ruby core
                            if (dx + dy <= 0.55f) {
                                float glowT = 1.0f - ((dx + dy) / 0.55f);
                                r = static_cast<uint8_t>(220.0f + 35.0f * glowT);
                                g = static_cast<uint8_t>(20.0f + 80.0f * glowT);
                                b = static_cast<uint8_t>(35.0f + 85.0f * glowT);
                            }
                        }
                    }
                }
            } else if (theme == DeckThemeId::BaroqueDark || theme == DeckThemeId::BaroqueCellShaded) {
                // Baroque Dark: archaic dark slate/charcoal obsidian with sculpted antique silver border and radiant ruby bloom medallion
                r = 20; g = 22; b = 26; // Dark slate border
                if (x >= pad && x < cardW - pad && y >= pad && y < cardH - pad) {
                    float t = ny;
                    r = static_cast<uint8_t>(16.0f + 8.0f * t);
                    g = static_cast<uint8_t>(18.0f + 8.0f * t);
                    b = static_cast<uint8_t>(22.0f + 10.0f * t);

                    // Chiseled antique silver outer border
                    float dEdgeX = std::min(x - pad, (cardW - pad) - x);
                    float dEdgeY = std::min(y - pad, (cardH - pad) - y);
                    if (dEdgeX <= 1.8f || dEdgeY <= 1.8f) {
                        r = 192; g = 196; b = 204;
                    }

                    // Inner silver relief filigree line
                    if (x >= padInner && x < cardW - padInner && y >= padInner && y < cardH - padInner) {
                        float dInnerX = std::min(x - padInner, (cardW - padInner) - x);
                        float dInnerY = std::min(y - padInner, (cardH - padInner) - y);
                        if (dInnerX <= 1.2f || dInnerY <= 1.2f) {
                            r = 140; g = 145; b = 155;
                        }

                        // Center Radiant Blooming Ruby Diamond Medallion
                        float cx = static_cast<float>(cardW) * 0.5f;
                        float cy = static_cast<float>(cardH) * 0.5f;
                        float dx = std::abs(static_cast<float>(x) - cx) / (static_cast<float>(cardW) * 0.18f);
                        float dy = std::abs(static_cast<float>(y) - cy) / (static_cast<float>(cardH) * 0.18f);
                        if (dx + dy <= 1.0f) {
                            // Sculpted antique silver rim
                            r = 192; g = 196; b = 204;
                            // Intensely prominent glowing ruby bloom core
                            if (dx + dy <= 0.65f) {
                                float glowT = 1.0f - ((dx + dy) / 0.65f);
                                r = static_cast<uint8_t>(220.0f + 35.0f * glowT);
                                g = static_cast<uint8_t>(15.0f + 60.0f * glowT);
                                b = static_cast<uint8_t>(35.0f + 60.0f * glowT);
                            }
                        }
                    }
                }
            } else {
                // Classic baize felt panel
                r = 240; g = 232; b = 214;
                if (x >= pad && x < cardW - pad && y >= pad && y < cardH - pad) {
                    float t = ny;
                    r = static_cast<uint8_t>(22.0f + (36.0f - 22.0f) * t);
                    g = static_cast<uint8_t>(44.0f + (68.0f - 44.0f) * t);
                    b = static_cast<uint8_t>(62.0f + (88.0f - 62.0f) * t);

                    // Gold filigree line
                    float dEdgeX = std::min(x - pad, (cardW - pad) - x);
                    float dEdgeY = std::min(y - pad, (cardH - pad) - y);
                    if (dEdgeX <= 1.5f || dEdgeY <= 1.5f) {
                        r = 218; g = 178; b = 88;
                    }

                    // Inner second gold border
                    if (x >= padInner && x < cardW - padInner && y >= padInner && y < cardH - padInner) {
                        float dInnerX = std::min(x - padInner, (cardW - padInner) - x);
                        float dInnerY = std::min(y - padInner, (cardH - padInner) - y);
                        if (dInnerX <= 1.0f || dInnerY <= 1.0f) {
                            r = 180; g = 145; b = 70;
                        }

                        // Center Diamond Sigil
                        float cx = static_cast<float>(cardW) * 0.5f;
                        float cy = static_cast<float>(cardH) * 0.5f;
                        float dx = std::abs(static_cast<float>(x) - cx) / (static_cast<float>(cardW) * 0.16f);
                        float dy = std::abs(static_cast<float>(y) - cy) / (static_cast<float>(cardH) * 0.16f);
                        if (dx + dy <= 1.0f) {
                            r = 224; g = 185; b = 92;
                        }
                    }
                }
            }

            back.rgba[p + 0] = r;
            back.rgba[p + 1] = g;
            back.rgba[p + 2] = b;
            back.rgba[p + 3] = a;
        }
    }

    // For Steampunk deck theme, stamp SolEngine's signature Clockwork Logo medallion centered on the card back
    if (theme == DeckThemeId::SteampunkAi) {
        const float logoR = std::min(static_cast<float>(cardW) * 0.34f, static_cast<float>(cardH) * 0.24f);
        clockwork_ui::bakeClockworkLogoRgba(
            back.rgba.data(), cardW, cardH, cardW * 4,
            static_cast<float>(cardW) * 0.5f,
            static_cast<float>(cardH) * 0.5f,
            logoR, 1.0f
        );
    }
}

const char* CardTextureCache::deckThemeName(DeckThemeId theme) noexcept {
    switch (theme) {
        case DeckThemeId::SolEngineClassic: return "SOLENGINE CLASSIC";
        case DeckThemeId::ClassicVector:  return "Sol Classic";
        case DeckThemeId::SteampunkAi: return "Sol Steampunk";
        case DeckThemeId::Anime:       return "ANIME";
        case DeckThemeId::Cyberpunk:   return "CYBERPUNK";
        case DeckThemeId::BaroqueNoir:       return "BAROQUE NOIR";
        case DeckThemeId::BaroqueLight:      return "BAROQUE LIGHT";
        case DeckThemeId::BaroqueDark:       return "BAROQUE DARK";
        case DeckThemeId::BaroqueCellShaded: return "BAROQUE CELL SHADED";
        case DeckThemeId::StainedGlass:      return "STAINED GLASS";
        case DeckThemeId::PolychromeCrt:     return "POLYCHROME CRT";
        case DeckThemeId::WatercolorSketch:  return "DA VINCI WATERCOLOR";
        case DeckThemeId::Custom:            return "CUSTOM";
        case DeckThemeId::SolPolyWhite:      return "SolPoly";
        case DeckThemeId::SolPolyDark:       return "SolPoly Obsidian";
        case DeckThemeId::ScoundrelLowPoly:  return "SolPoly Scoundrel";
        case DeckThemeId::MemoryLowPoly:     return "SolPoly Memory";
        case DeckThemeId::SolPolyMobile:     return "SolPoly Mobile";
        case DeckThemeId::SolPolyJumbo:      return "SolPoly Jumbo";
        case DeckThemeId::Count:       return "DEFAULT";
    }
    return "UNKNOWN";
}

const char* CardTextureCache::cardWearLevelName(CardWearLevel level) noexcept {
    switch (level) {
        case CardWearLevel::Pristine: return "PRISTINE";
        case CardWearLevel::Natural:  return "NATURAL";
        case CardWearLevel::Played:   return "PLAYED";
        case CardWearLevel::Vintage:  return "VINTAGE";
        case CardWearLevel::Count:    return "DEFAULT";
    }
    return "UNKNOWN";
}

const char* CardTextureCache::cardStockName(CardStock stock) noexcept {
    switch (stock) {
        case CardStock::None:            return "NONE";
        case CardStock::CasinoLinen:     return "LINEN";
        case CardStock::AntiqueLaid:     return "LAID RAG";
        case CardStock::CottonRag:       return "COTTON";
        case CardStock::SmoothParchment: return "PARCHMENT";
        case CardStock::PlasticGloss:    return "PLASTIC";
        case CardStock::GildedFoil:      return "GILDED FOIL";
        case CardStock::FrostedGold:     return "FROSTED GOLD";
        case CardStock::ObsidianPVC:     return "OBSIDIAN PVC";
        case CardStock::Count:           return "DEFAULT";
    }
    return "UNKNOWN";
}

const char* CardTextureCache::cardColorModeName(CardColorMode mode) noexcept {
    switch (mode) {
        case CardColorMode::None:           return "NONE";
        case CardColorMode::FourColor:      return "4-COLOR DECK";
        case CardColorMode::DarkInvert:     return "DARK INVERT";
        case CardColorMode::NoirRed:        return "NOIR RED";
        case CardColorMode::NoirGold:       return "NOIR GOLD";
        case CardColorMode::Monochrome:     return "MONOCHROME";
        case CardColorMode::WarmSepia:      return "WARM SEPIA";
        case CardColorMode::ColorblindSafe: return "COLORBLIND SAFE";
        case CardColorMode::HighContrast:   return "HIGH CONTRAST";
        case CardColorMode::Count:          return "DEFAULT";
    }
    return "NONE";
}

const char* CardTextureCache::cornerStyleName(CardCornerStyle style) noexcept {
    switch (style) {
        case CardCornerStyle::Auto:    return "CORNERS: AUTO [C]";
        case CardCornerStyle::Sharp:   return "CORNERS: SHARP [C]";
        case CardCornerStyle::Vintage: return "CORNERS: VINTAGE [C]";
        case CardCornerStyle::Round:   return "CORNERS: ROUND [C]";
        case CardCornerStyle::Count:   return "CORNERS [C]";
    }
    return "CORNERS [C]";
}

std::string CardTextureCache::currentDeckSlug() const {
    switch (currentTheme_) {
        case DeckThemeId::SolEngineClassic:  return "solengine";
        case DeckThemeId::ClassicVector:        return "sol_classic";
        case DeckThemeId::SteampunkAi:       return "steampunk";
        case DeckThemeId::Anime:             return "anime";
        case DeckThemeId::Cyberpunk:         return "cyberpunk";
        case DeckThemeId::BaroqueNoir:       return "baroque_noir";
        case DeckThemeId::BaroqueLight:      return "baroque_light";
        case DeckThemeId::BaroqueDark:       return "baroque_dark";
        case DeckThemeId::BaroqueCellShaded: return "baroque_cell_shaded";
        case DeckThemeId::StainedGlass:      return "shader_stained_glass";
        case DeckThemeId::PolychromeCrt:     return "shader_holo_synthwave";
        case DeckThemeId::WatercolorSketch:  return "shader_watercolor_sketch";
        case DeckThemeId::Custom:            return !currentDeckId_.empty() ? currentDeckId_ : "custom";
        case DeckThemeId::SolPolyWhite:      return "solpoly";
        case DeckThemeId::SolPolyDark:       return "solpoly_obsidian";
        case DeckThemeId::ScoundrelLowPoly:  return "solpoly_scoundrel";
        case DeckThemeId::MemoryLowPoly:     return "solpoly_memory";
        case DeckThemeId::SolPolyMobile:     return "solpoly_mobile";
        case DeckThemeId::SolPolyJumbo:      return "solpoly_jumbo";
        default:                             return "solengine";
    }
}

std::string CardTextureCache::getCardBackDisplayName(const std::string& backId) const {
    std::string slug = currentDeckSlug();
    if (backId == "auto" || backId.empty()) {
        const auto* def = CardBackRegistry::instance().getDefaultBackForDeck(slug);
        std::string defName = def ? def->displayName : "Default";
        return "Auto (" + defName + ")";
    }
    const auto* desc = CardBackRegistry::instance().findBack(backId, slug);
    if (desc) return desc->displayName;
    return backId;
}

bool CardTextureCache::cardBackSupportsSeed(const std::string& backId) const {
    const auto* desc = CardBackRegistry::instance().findBack(backId, currentDeckSlug());
    return desc != nullptr && desc->supportsSeed;
}

bool CardTextureCache::cardBackSupportsAnimation(const std::string& backId) const {
    const auto* desc = CardBackRegistry::instance().findBack(backId, currentDeckSlug());
    if (!desc) return false;
    return desc->supportsAnimation && !desc->gpuShaderSource.empty();
}

void CardTextureCache::setAnimateCardBacks(bool enabled) noexcept {
    if (animateCardBacks_ == enabled) return;
    animateCardBacks_ = enabled;
    lastAnimatedBackTime_ = -1.0f;
    if (hasGpuAtlas_ && activeBackAnimated_) {
        atlasCardBackDirty_ = true;
    }
}

bool CardTextureCache::isActiveCardBackAnimated() const {
    return animateCardBacks_ && activeBackAnimated_ && gpuCardPipelineActive_ && hasGpuAtlas_;
}

bool CardTextureCache::cardStyleSupportsAnimation(const std::string& styleId) const {
    if (styleId.empty() || styleId == "none") return false;
    const PostFxDef* def = PostFxSystem::instance().getCardStyleById(styleId);
    return def != nullptr && def->supportsAnimation && !def->wgslSource.empty();
}

void CardTextureCache::setAnimateCardStyles(bool enabled) noexcept {
    if (animateCardStyles_ == enabled) return;
    animateCardStyles_ = enabled;
    lastAnimatedStyleTime_ = -1.0f;
    if (hasGpuAtlas_) {
        if (cardStyleSupportsAnimation(cardStyleId_)) {
            atlasConditioningDirty_ = true;
        }
        if (cardStyleSupportsAnimation(previewStyleId_)) {
            atlasPreviewDirty_ = true;
        }
    }
}

bool CardTextureCache::isActiveCardStyleAnimated() const {
    return animateCardStyles_ && gpuCardPipelineActive_ && hasGpuAtlas_ && cardStyleSupportsAnimation(cardStyleId_);
}

bool CardTextureCache::isPreviewCardStyleAnimated() const {
    if (!animateCardStyles_ || !gpuCardPipelineActive_ || !hasGpuAtlas_) return false;
    const std::string& effPreview = (!previewStyleId_.empty() && previewStyleId_ != "none") ? previewStyleId_ : cardStyleId_;
    return cardStyleSupportsAnimation(effPreview);
}

bool CardTextureCache::deckSupportsSeed(const std::string& deckId, DeckThemeId legacyId) const {
    auto isBuiltinLowPoly = [](DeckThemeId t) {
        return t == DeckThemeId::SolPolyWhite ||
               t == DeckThemeId::SolPolyDark ||
               t == DeckThemeId::ScoundrelLowPoly ||
               t == DeckThemeId::MemoryLowPoly ||
               t == DeckThemeId::SolPolyMobile ||
               t == DeckThemeId::SolPolyJumbo;
    };
    if (isBuiltinLowPoly(legacyId)) return true;
    if (!deckId.empty()) {
        std::string lowId = deckId;
        std::transform(lowId.begin(), lowId.end(), lowId.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        for (const auto& d : scannedDecks_) {
            if (d.id == lowId) {
                return d.supportsSeed || isBuiltinLowPoly(d.legacyId);
            }
        }
    }
    return false;
}

void CardTextureCache::cycleCardBack(std::string& inOutId, int stepDelta) {
    std::string slug = currentDeckSlug();
    auto available = CardBackRegistry::instance().getAvailableBacks(slug);
    if (available.empty()) return;

    int curIdx = 0;
    for (size_t i = 0; i < available.size(); ++i) {
        if (available[i].id == inOutId) {
            curIdx = static_cast<int>(i);
            break;
        }
    }

    int n = static_cast<int>(available.size());
    int newIdx = (curIdx + stepDelta) % n;
    if (newIdx < 0) newIdx += n;
    inOutId = available[static_cast<size_t>(newIdx)].id;
}

void CardTextureCache::setActiveCardBack(const std::string& backId, bool force) {
    if (!force && backId == activeCardBackId_ && isLoaded_) {
        return;
    }
    activeCardBackId_ = backId;
    if (!isLoaded_) return;

    std::string slug = currentDeckSlug();
    const auto* desc = CardBackRegistry::instance().findBack(backId, slug);
    if (!desc) {
        activeBackAnimated_ = false;
        return;
    }

    // Fast GPU path for Custom Studio: bake the chosen background theme directly on GPU via WGSL
    // and composite the transparent ornament/frame overlay on top inside buildGpuAtlas().
    if (gpuCardPipelineActive_ && hasGpuAtlas_ && backId == "custom_studio") {
        std::string bgWgsl;
        std::array<float, 4> bgU{};
        std::array<float, 3> bgBase{};
        if (ProceduralBackgroundSystem::instance().resolveThemeGpuShader(
                customCardBackConfig_.backgroundThemeId,
                customCardBackConfig_.backgroundOptionId,
                bgWgsl, bgU, bgBase, nullptr)) {
            activeBackAnimated_ = false;
            lastAnimatedBackTime_ = -1.0f;
            if (customCardBackConfig_.fillStyle == CustomBackFillStyle::Framed) {
                backEdgeR_ = 0.96f;
                backEdgeG_ = 0.945f;
                backEdgeB_ = 0.91f;
            } else if (bgU[0] + bgU[1] + bgU[2] > 0.01f) {
                backEdgeR_ = std::clamp(bgU[0], 0.05f, 0.96f);
                backEdgeG_ = std::clamp(bgU[1], 0.05f, 0.96f);
                backEdgeB_ = std::clamp(bgU[2], 0.05f, 0.96f);
            } else {
                backEdgeR_ = 0.22f;
                backEdgeG_ = 0.26f;
                backEdgeB_ = 0.30f;
            }
            atlasCardBackDirty_ = true;
            return;
        }
    }

    // Fast GPU path: if GPU card pipeline is active and this back has a transpilable WGSL shader,
    // skip CPU shader execution, CPU conditioning, and CPU mip packing completely!
    if (gpuCardPipelineActive_ && hasGpuAtlas_ && !desc->gpuShaderSource.empty()) {
        std::string wgslTest;
        if (resolveCardBackWgsl(*desc, wgslTest)) {
            activeBackAnimated_ = desc->supportsAnimation;
            lastAnimatedBackTime_ = -1.0f;
            backEdgeR_ = desc->gpuEdgeColor[0];
            backEdgeG_ = desc->gpuEdgeColor[1];
            backEdgeB_ = desc->gpuEdgeColor[2];
            atlasCardBackDirty_ = true;
            return;
        }
    }
    activeBackAnimated_ = false;

    if (desc->baseTexture.rgba.size() == static_cast<size_t>(cardW_ * cardH_ * 4)) {
        baseTextures_[kCardBackIndex] = desc->baseTexture;
    } else if (desc->generator) {
        CardTexture genTex;
        if (desc->generator(genTex, cardW_, cardH_)) {
            baseTextures_[kCardBackIndex] = std::move(genTex);
        }
    }

    for (size_t v = 1; v < kCardBackVariants; ++v) {
        baseTextures_[kCardBackIndex + v] = baseTextures_[kCardBackIndex];
    }

    if (gpuCardPipelineActive_ && hasGpuAtlas_) {
        // GPU conditioning will run directly on the GPU atlas slots in buildGpuAtlas()
        float er = 0.86f, eg = 0.84f, eb = 0.80f;
        if (sampleTextureEdgeColor(baseTextures_[kCardBackIndex], er, eg, eb)) {
            backEdgeR_ = er;
            backEdgeG_ = eg;
            backEdgeB_ = eb;
        }
        atlasCardBackDirty_ = true;
        return;
    }

    WearParams wp = getWearParams(wearLevel_, cardStock_);
    for (size_t v = 0; v < kCardBackVariants; ++v) {
        conditionSingleCard(baseTextures_[kCardBackIndex + v], textures_[kCardBackIndex + v], kCardBackIndex + v, wearLevel_, cardStock_, wp, colorMode_);
        syncArgb32AndMipsSingle(textures_[kCardBackIndex + v]);
    }
    updateSampledEdgeColors();
    if (hasGpuAtlas_) {
        atlasCardBackDirty_ = true;
    }
}

const char* customBackFillStyleName(CustomBackFillStyle style) noexcept {
    switch (style) {
        case CustomBackFillStyle::Framed:    return "Framed";
        case CustomBackFillStyle::FullBleed: return "Full Bleed";
        default:                             return "Framed";
    }
}

const char* customBackFrameStyleName(CustomBackFrameStyle style) noexcept {
    switch (style) {
        case CustomBackFrameStyle::None:              return "None";
        case CustomBackFrameStyle::SimpleRule:        return "Simple Rule";
        case CustomBackFrameStyle::DoubleBeaded:      return "Double Beaded";
        case CustomBackFrameStyle::BaroqueCorners:    return "Baroque Corners";
        case CustomBackFrameStyle::ArtDeco:           return "Art Deco";
        case CustomBackFrameStyle::Clockwork:         return "Clockwork";
        case CustomBackFrameStyle::FiligreeCartouche: return "Filigree Cartouche";
        default:                                      return "Double Beaded";
    }
}

const char* customBackTrimFinishName(CustomBackTrimFinish finish) noexcept {
    switch (finish) {
        case CustomBackTrimFinish::Gold:       return "Gold";
        case CustomBackTrimFinish::Silver:     return "Silver";
        case CustomBackTrimFinish::RoseBronze: return "Rose Bronze";
        case CustomBackTrimFinish::Ivory:      return "Ivory";
        case CustomBackTrimFinish::Obsidian:   return "Obsidian";
        default:                               return "Gold";
    }
}

const char* customBackCenterArtName(CustomBackCenterArt art) noexcept {
    switch (art) {
        case CustomBackCenterArt::None:             return "None";
        case CustomBackCenterArt::Spades:           return "Spades";
        case CustomBackCenterArt::Hearts:           return "Hearts";
        case CustomBackCenterArt::Diamonds:         return "Diamonds";
        case CustomBackCenterArt::Clubs:            return "Clubs";
        case CustomBackCenterArt::BaroqueCrest:     return "Baroque Crest";
        case CustomBackCenterArt::CompassRose:      return "Compass Rose";
        case CustomBackCenterArt::ClockworkGear:    return "Clockwork Gear";
        case CustomBackCenterArt::DiamondMedallion: return "Diamond Medallion";
        case CustomBackCenterArt::OrnateSpade:      return "Ornate Spade";
        default:                                    return "Spades";
    }
}

const char* customBackBlendModeName(CustomBackBlendMode mode) noexcept {
    switch (mode) {
        case CustomBackBlendMode::Normal:     return "Normal";
        case CustomBackBlendMode::Overlay:    return "Overlay";
        case CustomBackBlendMode::SoftLight:  return "Soft Light";
        case CustomBackBlendMode::Screen:     return "Screen";
        case CustomBackBlendMode::Multiply:   return "Multiply";
        case CustomBackBlendMode::HardLight:  return "Hard Light";
        case CustomBackBlendMode::ColorDodge: return "Color Dodge";
        case CustomBackBlendMode::LinearBurn: return "Linear Burn";
        default:                              return "Normal";
    }
}

void randomizeCustomCardBackFromSeed(CustomCardBackConfig& cfg, uint32_t seed) {
    uint32_t s = (seed == 0u) ? 1u : seed;
    cfg.seed = s;
    auto nextRand = [&s]() -> uint32_t {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    };
    // Warm up hash state so adjacent seeds diverge cleanly
    (void)nextRand();
    (void)nextRand();

    auto& bgSys = ProceduralBackgroundSystem::instance();
    const auto& themes = bgSys.availableThemes();
    if (!themes.empty()) {
        const auto& chosenTheme = themes[nextRand() % themes.size()];
        cfg.backgroundThemeId = chosenTheme.id;
        if (!chosenTheme.options.empty()) {
            cfg.backgroundOptionId = chosenTheme.options[nextRand() % chosenTheme.options.size()].id;
        } else {
            cfg.backgroundOptionId.clear();
        }
    } else {
        cfg.backgroundThemeId = "classic_patterns";
        cfg.backgroundOptionId = "emerald_felt";
    }

    cfg.fillStyle = static_cast<CustomBackFillStyle>(nextRand() % static_cast<uint32_t>(CustomBackFillStyle::Count));
    cfg.frameStyle = static_cast<CustomBackFrameStyle>(nextRand() % static_cast<uint32_t>(CustomBackFrameStyle::Count));
    cfg.trimFinish = static_cast<CustomBackTrimFinish>(nextRand() % static_cast<uint32_t>(CustomBackTrimFinish::Count));
    cfg.centerArt = static_cast<CustomBackCenterArt>(nextRand() % static_cast<uint32_t>(CustomBackCenterArt::Count));
    cfg.blendMode = static_cast<CustomBackBlendMode>(nextRand() % static_cast<uint32_t>(CustomBackBlendMode::Count));
    cfg.centerArtMirrored = ((nextRand() & 1u) != 0u);
}

void CardTextureCache::setCustomCardBackConfig(const CustomCardBackConfig& config, bool forceRebake) {
    if (!forceRebake && config == customCardBackConfig_) {
        return;
    }
    customCardBackConfig_ = config;
    if (isLoaded_ && activeCardBackId_ == "custom_studio") {
        setActiveCardBack("custom_studio", true);
    }
}

void CardTextureCache::updateSampledEdgeColors() noexcept {
    float r = 0.86f, g = 0.84f, b = 0.80f;
    if (sampleTextureEdgeColor(textures_[cardIndex(Suit::Spades, Rank::Ace)], r, g, b)) {
        faceEdgeR_ = r;
        faceEdgeG_ = g;
        faceEdgeB_ = b;
    }
    if (sampleTextureEdgeColor(textures_[kCardBackIndex], r, g, b)) {
        backEdgeR_ = r;
        backEdgeG_ = g;
        backEdgeB_ = b;
    }
}

void CardTextureCache::getCardEdgeColor(bool faceUp, float& outR, float& outG, float& outB) const noexcept {
    if (faceUp) {
        outR = faceEdgeR_;
        outG = faceEdgeG_;
        outB = faceEdgeB_;
    } else {
        outR = backEdgeR_;
        outG = backEdgeG_;
        outB = backEdgeB_;
    }
}

void CardTextureCache::applyCardStyleToColor(float& r, float& g, float& b) const noexcept {
    auto applyColorModeMath = [](int mode, float& ioR, float& ioG, float& ioB) noexcept {
        float rr = ioR * 255.0f;
        float gg = ioG * 255.0f;
        float bb = ioB * 255.0f;
        const float luma = 0.299f * rr + 0.587f * gg + 0.114f * bb;
        const float maxC = std::max(rr, std::max(gg, bb));
        const float minC = std::min(rr, std::min(gg, bb));
        const float sat = maxC - minC;

        if (mode == 2) {
            // Dark Invert
            if (luma > 130.0f && sat < 45.0f) {
                const float nr = 270.0f - rr;
                const float ng = 270.0f - gg;
                const float nb = 270.0f - bb;
                rr = nr * 0.88f + 14.0f;
                gg = ng * 0.88f + 15.0f;
                bb = nb * 0.88f + 18.0f;
            } else if (luma < 90.0f && sat < 40.0f) {
                rr = 250.0f - rr * 0.85f;
                gg = 248.0f - gg * 0.85f;
                bb = 242.0f - bb * 0.85f;
            } else {
                rr = std::min(255.0f, rr * 1.15f + 16.0f);
                gg = std::min(255.0f, gg * 1.12f + 12.0f);
                bb = std::min(255.0f, bb * 1.12f + 12.0f);
            }
        } else if (mode == 3) {
            // Noir Red
            const float redExcess = rr - std::max(gg, bb);
            if (redExcess > 32.0f && rr > 75.0f) {
                const float pop = std::clamp((redExcess - 32.0f) / 70.0f, 0.0f, 1.0f);
                const float nr = std::min(255.0f, rr * 1.12f + 10.0f);
                const float ng = gg * 0.72f;
                const float nb = bb * 0.72f;
                rr = luma + (nr - luma) * pop;
                gg = luma + (ng - luma) * pop;
                bb = luma + (nb - luma) * pop;
            } else {
                const float cL = std::clamp((luma - 128.0f) * 1.18f + 128.0f, 0.0f, 255.0f);
                rr = cL; gg = cL; bb = cL;
            }
        } else if (mode == 4) {
            // Noir Gold
            const float redExcess = rr - std::max(gg, bb);
            if (redExcess > 30.0f && rr > 70.0f) {
                const float pop = std::clamp((redExcess - 30.0f) / 65.0f, 0.0f, 1.0f);
                const float gr = std::clamp(luma * 1.45f + 65.0f, 0.0f, 245.0f);
                const float ggg = std::clamp(luma * 1.12f + 38.0f, 0.0f, 200.0f);
                const float gb = std::clamp(luma * 0.42f + 6.0f, 0.0f, 95.0f);
                rr = luma + (gr - luma) * pop;
                gg = luma + (ggg - luma) * pop;
                bb = luma + (gb - luma) * pop;
            } else {
                const float cL = std::clamp((luma - 128.0f) * 1.15f + 128.0f, 0.0f, 255.0f);
                rr = cL * 0.99f; gg = cL * 0.98f; bb = cL * 0.96f;
            }
        } else if (mode == 5) {
            // Monochrome
            const float cL = std::clamp((luma - 128.0f) * 1.12f + 128.0f, 0.0f, 255.0f);
            rr = cL; gg = cL; bb = cL;
        } else if (mode == 6) {
            // Warm Sepia
            const float sr = std::min(255.0f, luma * 1.08f + 18.0f);
            const float sg = std::min(255.0f, luma * 0.96f + 8.0f);
            const float sb = std::min(255.0f, luma * 0.78f);
            rr = rr + (sr - rr) * 0.85f;
            gg = gg + (sg - gg) * 0.85f;
            bb = bb + (sb - bb) * 0.85f;
        } else if (mode == 8) {
            // High Contrast
            rr = std::clamp((rr - 128.0f) * 1.45f + 128.0f, 0.0f, 255.0f);
            gg = std::clamp((gg - 128.0f) * 1.45f + 128.0f, 0.0f, 255.0f);
            bb = std::clamp((bb - 128.0f) * 1.45f + 128.0f, 0.0f, 255.0f);
        }

        ioR = std::clamp(rr / 255.0f, 0.0f, 1.0f);
        ioG = std::clamp(gg / 255.0f, 0.0f, 1.0f);
        ioB = std::clamp(bb / 255.0f, 0.0f, 1.0f);
    };

    // 1. Apply legacy GPU conditioning CardColorMode if CPU textures were not re-conditioned
    if (gpuCardPipelineActive_ && colorMode_ != CardColorMode::None) {
        applyColorModeMath(static_cast<int>(colorMode_), r, g, b);
    }

    // 2. Apply active PostFX Card Style (O(1) exact parity with GPU card style shaders)
    if (cardStyleId_.empty() || cardStyleId_ == "none") return;

    float u[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float p1 = 0.0f, p2 = 0.0f;
    PostFxSystem::instance().resolveCardStyleParams(cardStyleId_, cardStyleOption_, u, p1, p2);

    if (cardStyleId_ == "color_effects") {
        const int mode = static_cast<int>(std::lround(u[0]));
        applyColorModeMath(mode, r, g, b);
    } else if (cardStyleId_ == "noir_red_pop") {
        const float lum = 0.299f * r + 0.587f * g + 0.114f * b;
        const float redDelta = r - std::max(g, b);
        auto smoothstep = [](float e0, float e1, float x) noexcept {
            const float t = std::clamp((x - e0) / std::max(1e-5f, e1 - e0), 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        };
        const float redMask = smoothstep(0.08f, u[2] + 0.12f, redDelta) * smoothstep(0.10f, 0.35f, r);
        const float bwBase = (lum - 0.5f) * u[1] + 0.5f;
        const float bwR = std::clamp(bwBase + u[0] * 0.08f, 0.0f, 1.0f);
        const float bwG = std::clamp(bwBase + u[0] * 0.02f, 0.0f, 1.0f);
        const float bwB = std::clamp(bwBase - u[0] * 0.08f, 0.0f, 1.0f);
        const float popR = std::clamp(r * 1.08f, 0.0f, 1.0f);
        const float popG = g * 0.92f;
        const float popB = b * 0.92f;
        r = bwR + (popR - bwR) * redMask;
        g = bwG + (popG - bwG) * redMask;
        b = bwB + (popB - bwB) * redMask;
    } else if (cardStyleId_ == "filmic_grade") {
        auto smoothstep = [](float e0, float e1, float x) noexcept {
            const float t = std::clamp((x - e0) / std::max(1e-5f, e1 - e0), 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        };
        float kr = (r / (1.0f + r * 0.22f)) * 1.18f;
        float kg = (g / (1.0f + g * 0.22f)) * 1.18f;
        float kb = (b / (1.0f + b * 0.22f)) * 1.18f;
        kr = std::clamp((kr - 0.45f) * u[3] + 0.45f, 0.0f, 1.0f);
        kg = std::clamp((kg - 0.45f) * u[3] + 0.45f, 0.0f, 1.0f);
        kb = std::clamp((kb - 0.45f) * u[3] + 0.45f, 0.0f, 1.0f);
        const float lum = 0.299f * kr + 0.587f * kg + 0.114f * kb;
        const float hi = smoothstep(0.45f, 0.95f, lum);
        const float lo = 1.0f - smoothstep(0.05f, 0.45f, lum);
        r = std::clamp(kr * u[1] + hi * u[0] * 0.08f - lo * u[0] * 0.04f, 0.0f, 1.0f);
        g = std::clamp(kg + hi * u[0] * 0.03f, 0.0f, 1.0f);
        b = std::clamp(kb * u[2] - hi * u[0] * 0.06f + lo * 0.03f, 0.0f, 1.0f);
    } else if (cardStyleId_ == "pencil") {
        const float lum = 0.299f * r + 0.587f * g + 0.114f * b;
        const bool highKey = (u[2] > 0.5f);
        const float pr = highKey ? 0.96f : 0.90f;
        const float pg = highKey ? 0.94f : 0.88f;
        const float pb = highKey ? 0.89f : 0.84f;
        const float tone = std::clamp(0.45f + lum * 0.55f, 0.25f, 1.0f);
        r = pr * tone;
        g = pg * tone;
        b = pb * tone;
    } else if (cardStyleId_ == "dither") {
        const float levels = (p1 >= 2.0f) ? std::clamp(p1, 2.0f, 32.0f) : 4.0f;
        const float denom = std::max(levels - 1.0f, 1.0f);
        r = std::clamp(std::floor(r * denom + 0.5f) / denom, 0.0f, 1.0f);
        g = std::clamp(std::floor(g * denom + 0.5f) / denom, 0.0f, 1.0f);
        b = std::clamp(std::floor(b * denom + 0.5f) / denom, 0.0f, 1.0f);
    }
}

void CardTextureCache::applyConditioningAndSync(CardWearLevel wear, CardStock stock, CardColorMode colorMode) {
    if (pixelArtDeck_) {
        wear = CardWearLevel::Pristine;
        stock = CardStock::None;
    }
    wearLevel_ = wear;
    cardStock_ = stock;
    colorMode_ = colorMode;
    if (gpuCardPipelineActive_ && hasGpuAtlas_) {
        // Instant GPU conditioning pass (<1 ms) — no CPU conditioning or atlas re-upload needed!
        previewDeckTheme_ = currentTheme_;
        previewWear_ = wearLevel_;
        previewStock_ = cardStock_;
        previewColorMode_ = colorMode_;
        atlasConditioningDirty_ = true;
        return;
    }
    ensureCardBackVariantsPopulated(baseTextures_);
    applyCardConditioning(baseTextures_, textures_, wear, stock, nullptr, colorMode);
    syncArgb32AndMips(textures_);
    updateSampledEdgeColors();
    previewFaceTexture_ = textures_[cardIndex(Suit::Spades, Rank::Queen)];
    previewDeckTheme_ = currentTheme_;
    previewWear_ = wearLevel_;
    previewStock_ = cardStock_;
    previewColorMode_ = colorMode_;
    if (hasGpuAtlas_) {
        atlasDirty_ = true;
    }
}

void CardTextureCache::applyConditioningAndSync(CardWearLevel wear) {
    applyConditioningAndSync(wear, cardStock_, colorMode_);
}

void CardTextureCache::setCardStock(CardStock stock) {
    if (cardStock_ == stock && isLoaded_) return;
    cardStock_ = stock;
    if (isLoaded_) {
        applyConditioningAndSync(wearLevel_, cardStock_, colorMode_);
    }
}

void CardTextureCache::setCardColorMode(CardColorMode mode) {
    if (colorMode_ == mode && isLoaded_) return;
    colorMode_ = mode;
    if (isLoaded_) {
        applyConditioningAndSync(wearLevel_, cardStock_, colorMode_);
    }
}

void CardTextureCache::setCardStyle(const std::string& styleId, const std::string& optionId) {
    std::string normId = styleId.empty() ? "none" : styleId;
    if (cardStyleId_ == normId && cardStyleOption_ == optionId && isLoaded_) return;
    cardStyleId_ = normId;
    cardStyleOption_ = optionId;
    previewStyleId_ = cardStyleId_;
    previewStyleOption_ = cardStyleOption_;
    if (isLoaded_ && hasGpuAtlas_) {
        atlasConditioningDirty_ = true;
        atlasPreviewDirty_ = true;
    }
}

void CardTextureCache::setPreviewCardStyle(const std::string& styleId, const std::string& optionId) {
    std::string normId = styleId.empty() ? "none" : styleId;
    if (previewStyleId_ == normId && previewStyleOption_ == optionId) return;
    previewStyleId_ = normId;
    previewStyleOption_ = optionId;
    if (hasGpuAtlas_) {
        atlasPreviewDirty_ = true;
    }
}

void CardTextureCache::setCardWearLevel(CardWearLevel level) {
    if (wearLevel_ == level && isLoaded_) return;
    wearLevel_ = level;
    if (isLoaded_) {
        applyConditioningAndSync(wearLevel_, cardStock_, colorMode_);
    }
}

bool CardTextureCache::initialize(int cardW, int cardH) {
    CardBackRegistry::instance().initialize(cardW, cardH);
    CardBackRegistry::instance().scanScriptBacks("card_backs", cardW, cardH);
    CardBackRegistry::instance().scanCompanionBacks("decks", cardW, cardH);
    if (isLoaded_ && cardW_ == cardW && cardH_ == cardH) {
        return true;
    }
    return loadDeckTheme(currentTheme_, cardW, cardH);
}

static void saveBinaryCache(const std::string& binPath, int cardW, int cardH,
                            const std::array<CardTexture, CardTextureCache::kTotalTextures>& textures);

static bool tryLoadBinaryCache(const std::string& binPath, const std::string& srcPath,
                               int cardW, int cardH,
                               std::array<CardTexture, CardTextureCache::kTotalTextures>& textures) {
    bool cacheFresh = false;
    std::error_code ec;
    if (std::filesystem::exists(binPath, ec) && std::filesystem::exists(srcPath, ec)) {
        auto binTime = std::filesystem::last_write_time(binPath, ec);
        auto srcTime = std::filesystem::last_write_time(srcPath, ec);
        if (!ec && binTime >= srcTime) {
            cacheFresh = true;
        } else {
            std::cout << "[SolEngine] Source deck is newer than binary cache (" << binPath << "), reloading...\n";
        }
    } else if (std::filesystem::exists(binPath, ec)) {
        cacheFresh = true;
    }

    if (!cacheFresh) return false;

    FILE* fp = fopen(binPath.c_str(), "rb");
    if (!fp) return false;

    uint32_t header[4] = {0};
    if (fread(header, sizeof(uint32_t), 4, fp) == 4) {
        const uint32_t kMagicRaw  = 0x4344434B; // 'CDCK' (legacy uncompressed ~38.4 MB)
        const uint32_t kMagicJpg  = 0x43444A50; // 'CDJP' (4:4:4 JPEG per-card compressed ~3-5 MB)
        const uint32_t kMagicZlib = 0x43445A4C; // 'CDZL' (lossless Deflate per-card compressed)

        if (header[1] == static_cast<uint32_t>(cardW) &&
            header[2] == static_cast<uint32_t>(cardH) &&
            header[3] == static_cast<uint32_t>(CardTextureCache::kTotalTextures)) {

            if (header[0] == kMagicJpg) {
                bool readOk = true;
                const size_t byteCount = static_cast<size_t>(cardW * cardH * 4);
                std::vector<uint8_t> compBuf;
                for (size_t i = 0; i < CardTextureCache::kTotalTextures; ++i) {
                    uint32_t chunkLen = 0;
                    if (fread(&chunkLen, sizeof(uint32_t), 1, fp) != 1 || chunkLen == 0 || chunkLen > 16 * 1024 * 1024) {
                        readOk = false;
                        break;
                    }
                    compBuf.resize(chunkLen);
                    if (fread(compBuf.data(), 1, chunkLen, fp) != chunkLen) {
                        readOk = false;
                        break;
                    }
                    int decW = 0, decH = 0, comp = 0;
                    stbi_uc* decoded = stbi_load_from_memory(compBuf.data(), static_cast<int>(chunkLen), &decW, &decH, &comp, 4);
                    if (!decoded || decW != cardW || decH != cardH) {
                        if (decoded) stbi_image_free(decoded);
                        readOk = false;
                        break;
                    }
                    textures[i].width = cardW;
                    textures[i].height = cardH;
                    textures[i].rgba.assign(decoded, decoded + byteCount);
                    stbi_image_free(decoded);
                }
                fclose(fp);
                if (readOk) {
                    std::cout << "[SolEngine] Loaded compressed JPG deck cache from " << binPath << " (" << cardW << "x" << cardH << ")\n";
                    return true;
                }
                return false;
            } else if (header[0] == kMagicZlib) {
                bool readOk = true;
                const size_t byteCount = static_cast<size_t>(cardW * cardH * 4);
                std::vector<uint8_t> compBuf;
                for (size_t i = 0; i < CardTextureCache::kTotalTextures; ++i) {
                    uint32_t chunkLen = 0;
                    if (fread(&chunkLen, sizeof(uint32_t), 1, fp) != 1 || chunkLen == 0 || chunkLen > 32 * 1024 * 1024) {
                        readOk = false;
                        break;
                    }
                    compBuf.resize(chunkLen);
                    if (fread(compBuf.data(), 1, chunkLen, fp) != chunkLen) {
                        readOk = false;
                        break;
                    }
                    int outLen = 0;
                    char* decomp = stbi_zlib_decode_malloc(reinterpret_cast<const char*>(compBuf.data()), static_cast<int>(chunkLen), &outLen);
                    if (!decomp || static_cast<size_t>(outLen) != byteCount) {
                        if (decomp) free(decomp);
                        readOk = false;
                        break;
                    }
                    textures[i].width = cardW;
                    textures[i].height = cardH;
                    textures[i].rgba.assign(reinterpret_cast<const uint8_t*>(decomp), reinterpret_cast<const uint8_t*>(decomp) + byteCount);
                    free(decomp);
                }
                fclose(fp);
                if (readOk) {
                    std::cout << "[SolEngine] Loaded compressed Zlib deck cache from " << binPath << " (" << cardW << "x" << cardH << ")\n";
                    return true;
                }
                return false;
            } else if (header[0] == kMagicRaw) {
                bool readOk = true;
                const size_t byteCount = static_cast<size_t>(cardW * cardH * 4);
                for (size_t i = 0; i < CardTextureCache::kTotalTextures; ++i) {
                    textures[i].width = cardW;
                    textures[i].height = cardH;
                    textures[i].rgba.resize(byteCount);
                    if (fread(textures[i].rgba.data(), 1, byteCount, fp) != byteCount) {
                        readOk = false;
                        break;
                    }
                }
                fclose(fp);
                if (readOk) {
                    std::cout << "[SolEngine] Loaded legacy raw deck binary cache from " << binPath << " (" << cardW << "x" << cardH << "); upgrading to compact JPG cache...\n";
                    saveBinaryCache(binPath, cardW, cardH, textures);
                    return true;
                }
                return false;
            }
        }
    }
    fclose(fp);
    return false;
}

static void saveBinaryCache(const std::string& binPath, int cardW, int cardH,
                            const std::array<CardTexture, CardTextureCache::kTotalTextures>& textures) {
#if defined(__EMSCRIPTEN__)
    (void)binPath;
    (void)cardW;
    (void)cardH;
    (void)textures;
    return;
#else
    FILE* outFp = fopen(binPath.c_str(), "wb");
    if (!outFp) return;

    // 'CDJP': Compact 4:4:4 JPEG-95 per-card binary container (~3-5 MB instead of 38.5 MB)
    const uint32_t kMagicJpg = 0x43444A50; // 'CDJP'
    uint32_t header[4] = {
        kMagicJpg,
        static_cast<uint32_t>(cardW),
        static_cast<uint32_t>(cardH),
        static_cast<uint32_t>(CardTextureCache::kTotalTextures)
    };
    fwrite(header, sizeof(uint32_t), 4, outFp);

    std::vector<uint8_t> jpgBuf;
    jpgBuf.reserve(256 * 1024);

    auto writeCallback = [](void* context, void* data, int size) {
        if (size <= 0 || !data || !context) return;
        auto* vec = static_cast<std::vector<uint8_t>*>(context);
        const auto* bytes = static_cast<const uint8_t*>(data);
        vec->insert(vec->end(), bytes, bytes + size);
    };

    for (size_t i = 0; i < CardTextureCache::kTotalTextures; ++i) {
        jpgBuf.clear();
        stbi_write_jpg_to_func(writeCallback, &jpgBuf, cardW, cardH, 4, textures[i].rgba.data(), 95);
        uint32_t chunkLen = static_cast<uint32_t>(jpgBuf.size());
        fwrite(&chunkLen, sizeof(uint32_t), 1, outFp);
        if (chunkLen > 0) {
            fwrite(jpgBuf.data(), 1, chunkLen, outFp);
        }
    }
    fclose(outFp);
    std::cout << "[SolEngine] Saved compact JPG-compressed deck cache to " << binPath << "\n";
#endif
}

struct SheetCellMapping {
    size_t cell;
    size_t destIdx;
};

static std::array<SheetCellMapping, 54> buildSheetCellMappings() noexcept {
    std::array<SheetCellMapping, 54> mappings{};
    size_t idx = 0;
    const Suit suits[4] = { Suit::Spades, Suit::Hearts, Suit::Diamonds, Suit::Clubs };
    for (Suit s : suits) {
        for (uint8_t r = 1; r <= 13; ++r) {
            Rank rank = static_cast<Rank>(r);
            mappings[idx++] = { svgCellIndexForCard(s, rank), CardTextureCache::cardIndex(s, rank) };
        }
    }
    mappings[idx++] = { 52, CardTextureCache::kJokerBlackIndex };
    mappings[idx++] = { 53, CardTextureCache::kJokerRedIndex };
    return mappings;
}

static bool sliceSheetRgbaToTextures(const std::vector<uint8_t>& sheetRgba, int cardW, int cardH, int totalW,
                                       std::array<CardTexture, CardTextureCache::kTotalTextures>& textures,
                                       DeckThemeId currentTheme,
                                       const std::string& binPath) {
    const int totalH = 6 * cardH;
    // Extract and composite each card face (52 standard + 2 Jokers) onto background color
    for (const auto& m : buildSheetCellMappings()) {
        size_t cell = m.cell;
        size_t destIdx = m.destIdx;

            int col = static_cast<int>(cell % 9);
            int row = static_cast<int>(cell / 9);
            int cellX = col * cardW;
            int cellY = row * cardH;

            CardTexture& tex = textures[destIdx];
            tex.width = cardW;
            tex.height = cardH;
            tex.rgba.resize(static_cast<size_t>(cardW * cardH * 4));

            int sampleX = std::clamp(cellX + cardW / 6, 0, totalW - 1);
            int sampleY = std::clamp(cellY + cardH / 6, 0, totalH - 1);
            const uint8_t* marginPixel = &sheetRgba[static_cast<size_t>(sampleY * totalW + sampleX) * 4];
            const uint8_t bgR = (marginPixel[3] > 0) ? marginPixel[0] : 255;
            const uint8_t bgG = (marginPixel[3] > 0) ? marginPixel[1] : 255;
            const uint8_t bgB = (marginPixel[3] > 0) ? marginPixel[2] : 255;

            for (int y = 0; y < cardH; ++y) {
                const uint8_t* src = &sheetRgba[static_cast<size_t>((cellY + y) * totalW + cellX) * 4];
                uint8_t* dst = &tex.rgba[static_cast<size_t>(y * cardW) * 4];
                for (int x = 0; x < cardW; ++x) {
                    uint8_t sa = src[3];
                    if (sa == 255) {
                        dst[0] = src[0];
                        dst[1] = src[1];
                        dst[2] = src[2];
                        dst[3] = 255;
                    } else if (sa == 0) {
                        dst[0] = bgR;
                        dst[1] = bgG;
                        dst[2] = bgB;
                        dst[3] = 255;
                    } else {
                        uint32_t invA = 255 - sa;
                        dst[0] = static_cast<uint8_t>((src[0] * sa + bgR * invA) / 255);
                        dst[1] = static_cast<uint8_t>((src[1] * sa + bgG * invA) / 255);
                        dst[2] = static_cast<uint8_t>((src[2] * sa + bgB * invA) / 255);
                        dst[3] = 255;
                    }
                    src += 4;
                    dst += 4;
                }
            }
    }

    bakeThemeCardBack(textures[CardTextureCache::kCardBackIndex], currentTheme, cardW, cardH);
    ensureCardBackVariantsPopulated(textures);

    if (!binPath.empty()) {
        saveBinaryCache(binPath, cardW, cardH, textures);
    }
    return true;
}

static bool isNineBySevenSheet(int sheetW, int sheetH) noexcept {
    if (sheetW <= 0 || sheetH <= 0) return false;
    const float aspect = static_cast<float>(sheetW) / static_cast<float>(sheetH);
    // 9x6 (5:7 cells) has aspect ~1.071; 9x7 (5:7 cells) has aspect ~0.918
    return aspect < 0.99f;
}

static void extractSheetCellRgba(
    const uint8_t* sheetData,
    int sheetW,
    int cellSrcW,
    int cellSrcH,
    int col,
    int row,
    int cardW,
    int cardH,
    CardTexture& tex
) {
    const int srcStartX = col * cellSrcW;
    const int srcStartY = row * cellSrcH;
    tex.width = cardW;
    tex.height = cardH;
    tex.rgba.resize(static_cast<size_t>(cardW * cardH * 4));

    if (cellSrcW == cardW && cellSrcH == cardH) {
        for (int y = 0; y < cardH; ++y) {
            const uint8_t* src = &sheetData[static_cast<size_t>((srcStartY + y) * sheetW + srcStartX) * 4];
            uint8_t* dst = &tex.rgba[static_cast<size_t>(y * cardW) * 4];
            std::memcpy(dst, src, static_cast<size_t>(cardW * 4));
        }
    } else {
        for (int y = 0; y < cardH; ++y) {
            float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(cardH) * static_cast<float>(cellSrcH) - 0.5f;
            int y0 = std::clamp(static_cast<int>(std::floor(v)), 0, cellSrcH - 1);
            int y1 = std::clamp(y0 + 1, 0, cellSrcH - 1);
            float fy = v - std::floor(v);

            uint8_t* dst = &tex.rgba[static_cast<size_t>(y * cardW) * 4];
            for (int x = 0; x < cardW; ++x) {
                float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(cardW) * static_cast<float>(cellSrcW) - 0.5f;
                int x0 = std::clamp(static_cast<int>(std::floor(u)), 0, cellSrcW - 1);
                int x1 = std::clamp(x0 + 1, 0, cellSrcW - 1);
                float fx = u - std::floor(u);

                const uint8_t* p00 = &sheetData[static_cast<size_t>((srcStartY + y0) * sheetW + srcStartX + x0) * 4];
                const uint8_t* p10 = &sheetData[static_cast<size_t>((srcStartY + y0) * sheetW + srcStartX + x1) * 4];
                const uint8_t* p01 = &sheetData[static_cast<size_t>((srcStartY + y1) * sheetW + srcStartX + x0) * 4];
                const uint8_t* p11 = &sheetData[static_cast<size_t>((srcStartY + y1) * sheetW + srcStartX + x1) * 4];

                for (int c = 0; c < 4; ++c) {
                    float top = p00[c] * (1.0f - fx) + p10[c] * fx;
                    float bot = p01[c] * (1.0f - fx) + p11[c] * fx;
                    dst[x * 4 + c] = static_cast<uint8_t>(std::clamp(std::round(top * (1.0f - fy) + bot * fy), 0.0f, 255.0f));
                }
            }
        }
    }
}

static bool isCellPopulated(const CardTexture& tex) noexcept {
    if (tex.width <= 0 || tex.height <= 0 || tex.rgba.size() < static_cast<size_t>(tex.width * tex.height * 4)) {
        return false;
    }
    uint8_t maxA = 0;
    int minL = 255, maxL = 0;
    int minR = 255, maxR = 0, minG = 255, maxG = 0, minB = 255, maxB = 0;
    const int stepY = std::max(1, tex.height / 32);
    const int stepX = std::max(1, tex.width / 24);
    for (int y = stepY; y < tex.height - stepY; y += stepY) {
        for (int x = stepX; x < tex.width - stepX; x += stepX) {
            const uint8_t* p = &tex.rgba[static_cast<size_t>(y * tex.width + x) * 4];
            if (p[3] > maxA) maxA = p[3];
            if (p[3] >= 16) {
                int lum = (p[0] * 77 + p[1] * 150 + p[2] * 29) >> 8;
                minL = std::min(minL, lum);
                maxL = std::max(maxL, lum);
                minR = std::min<int>(minR, p[0]); maxR = std::max<int>(maxR, p[0]);
                minG = std::min<int>(minG, p[1]); maxG = std::max<int>(maxG, p[1]);
                minB = std::min<int>(minB, p[2]); maxB = std::max<int>(maxB, p[2]);
            }
        }
    }
    if (maxA < 16) return false;
    // Reject solid flat blank placeholder cells
    if ((maxL - minL) < 8 && (maxR - minR) < 8 && (maxG - minG) < 8 && (maxB - minB) < 8) {
        return false;
    }
    return true;
}

static void registerEmbeddedDeckBacks(const std::string& deckSlug, const std::vector<CardTexture>& embeddedBacks) {
    if (deckSlug.empty() || embeddedBacks.empty()) return;
    auto& reg = CardBackRegistry::instance();
    reg.clearDeckBacks(deckSlug);
    for (size_t i = 0; i < embeddedBacks.size(); ++i) {
        CardBackDescriptor desc;
        desc.id = deckSlug + "_back_" + std::to_string(i + 1);
        desc.displayName = "Deck Back " + std::to_string(i + 1);
        desc.deckOrigin = deckSlug;
        desc.type = CardBackType::Bitmap;
        desc.baseTexture = embeddedBacks[i];
        reg.registerDeckBack(desc);
    }
    std::cout << "[SolEngine] Registered " << embeddedBacks.size()
              << " embedded row-7 card back(s) for deck '" << deckSlug << "'.\n";
}

static bool processDecodedSheet(const uint8_t* sheetData, int sheetW, int sheetH,
                                int cardW, int cardH,
                                std::array<CardTexture, CardTextureCache::kTotalTextures>& textures,
                                DeckThemeId currentTheme,
                                const std::string& binPath,
                                std::vector<CardTexture>* outEmbeddedBacks = nullptr) {
    constexpr int cols = 9;
    const bool hasBackRow = isNineBySevenSheet(sheetW, sheetH);
    const int rows = hasBackRow ? 7 : 6;
    const int cellSrcW = sheetW / cols;
    const int cellSrcH = sheetH / rows;

    for (const auto& m : buildSheetCellMappings()) {
        int col = static_cast<int>(m.cell % cols);
        int row = static_cast<int>(m.cell / cols);
        extractSheetCellRgba(sheetData, sheetW, cellSrcW, cellSrcH, col, row, cardW, cardH, textures[m.destIdx]);
    }

    if (outEmbeddedBacks) {
        outEmbeddedBacks->clear();
    }
    bool foundEmbeddedBack = false;
    if (hasBackRow) {
        for (int col = 0; col < cols; ++col) {
            CardTexture backTex;
            extractSheetCellRgba(sheetData, sheetW, cellSrcW, cellSrcH, col, 6, cardW, cardH, backTex);
            if (isCellPopulated(backTex)) {
                if (!foundEmbeddedBack) {
                    textures[CardTextureCache::kCardBackIndex] = backTex;
                    foundEmbeddedBack = true;
                }
                if (outEmbeddedBacks) {
                    outEmbeddedBacks->push_back(std::move(backTex));
                }
            }
        }
    }

    if (!foundEmbeddedBack) {
        bakeThemeCardBack(textures[CardTextureCache::kCardBackIndex], currentTheme, cardW, cardH);
    }
    ensureCardBackVariantsPopulated(textures);

    if (!binPath.empty() && !hasBackRow) {
        saveBinaryCache(binPath, cardW, cardH, textures);
    }
    return true;
}

static bool rasterizeVectorMeshToTextures(const VectorMesh& mesh, int cardW, int cardH,
                                          std::array<CardTexture, CardTextureCache::kTotalTextures>& textures,
                                          DeckThemeId /*currentTheme*/) {
    if (mesh.empty() || mesh.cells.size() < 52) return false;
    #pragma omp parallel for schedule(static)
    for (int s = 0; s < 4; ++s) {
        Suit suit = static_cast<Suit>(s);
        for (int r = 1; r <= 13; ++r) {
            Rank rank = static_cast<Rank>(r);
            size_t cellIdx = svgCellIndexForCard(suit, rank);
            size_t dstIdx = CardTextureCache::cardIndex(suit, rank);
            if (cellIdx >= mesh.cells.size()) continue;
            auto& tex = textures[dstIdx];
            tex.width = cardW;
            tex.height = cardH;
            tex.rgba.assign(static_cast<size_t>(cardW) * cardH * 4, 0);
            mesh.rasterizeCellToRgba(cellIdx, tex.rgba.data(), cardW, cardH);
        }
    }
    for (int j = 0; j < 2; ++j) {
        size_t cellIdx = 52 + static_cast<size_t>(j);
        size_t dstIdx = (j == 0) ? CardTextureCache::kJokerBlackIndex : CardTextureCache::kJokerRedIndex;
        if (cellIdx >= mesh.cells.size()) continue;
        auto& tex = textures[dstIdx];
        tex.width = cardW;
        tex.height = cardH;
        tex.rgba.assign(static_cast<size_t>(cardW) * cardH * 4, 0);
        mesh.rasterizeCellToRgba(cellIdx, tex.rgba.data(), cardW, cardH);
    }
    return true;
}

static bool rasterizeVectorToTextures(const VectorImage& image, int cardW, int cardH,
                                      std::array<CardTexture, CardTextureCache::kTotalTextures>& textures,
                                      DeckThemeId currentTheme,
                                      const std::string& binPath) {
    const int cols = 9;
    const int rows = 6;
    const int totalW = cols * cardW;
    const int totalH = rows * cardH;

    std::cout << "[SolEngine] Rasterizing EVEC binary vector deck sheet (" << totalW << "x" << totalH << ") ...\n";

    std::vector<uint8_t> sheetRgba(static_cast<size_t>(totalW * totalH * 4), 0);
    VectorRasterizer::rasterizeToRgba(image, sheetRgba.data(), totalW, totalH,
                                      0.0f, 0.0f, static_cast<float>(totalW), static_cast<float>(totalH), false);

    return sliceSheetRgbaToTextures(sheetRgba, cardW, cardH, totalW, textures, currentTheme, binPath);
}

static void bakeBaseProceduralDeck(
    int cardW,
    int cardH,
    std::array<CardTexture, CardTextureCache::kTotalTextures>& outBase,
    const CardTextureCache::ProgressCallback& onProgress = nullptr
) {
    const std::string rankNames[] = {
        "A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"
    };
    const char* suitDisplayNames[4] = { "Spades", "Hearts", "Diamonds", "Clubs" };

    for (size_t sIdx = 0; sIdx < 4; ++sIdx) {
        Suit s = static_cast<Suit>(sIdx);
        for (size_t rIdx = 1; rIdx <= 13; ++rIdx) {
            size_t cardNum = sIdx * 13 + rIdx;
            if (onProgress) {
                float frac = static_cast<float>(cardNum - 1) / static_cast<float>(CardTextureCache::kTotalTextures);
                std::string msg = "Synthesizing Card " + std::to_string(cardNum) + "/53 (" +
                                  rankNames[rIdx - 1] + " of " + suitDisplayNames[sIdx] + ")...";
                if (!onProgress(frac, msg)) return;
            }
            size_t idx = CardTextureCache::cardIndex(s, static_cast<Rank>(rIdx));
            CardCanvas canvas(cardW, cardH);
            canvas.drawCardFace(rankNames[rIdx - 1], s, static_cast<float>(cardW), static_cast<float>(cardH));
            outBase[idx].width = cardW;
            outBase[idx].height = cardH;
            outBase[idx].rgba = std::move(canvas.rgba());
        }
    }

    if (onProgress) {
        onProgress(52.0f / 53.0f, "Synthesizing Card 53/53 (Card Back)...");
    }
    bakeThemeCardBack(outBase[CardTextureCache::kCardBackIndex], DeckThemeId::SolEngineClassic, cardW, cardH);
    for (size_t v = 1; v < CardTextureCache::kCardBackVariants; ++v) {
        outBase[CardTextureCache::kCardBackIndex + v] = outBase[CardTextureCache::kCardBackIndex];
    }
}

static bool loadBaseFromMemory(
    const uint8_t* data,
    size_t size,
    const std::string& format,
    int cardW,
    int cardH,
    DeckThemeId theme,
    const std::string& cacheKey,
    std::array<CardTexture, CardTextureCache::kTotalTextures>& outBase,
    const CardTextureCache::ProgressCallback& onProgress = nullptr,
    std::vector<CardTexture>* outEmbeddedBacks = nullptr
) {
    if (!data || size == 0) return false;

    bool skipBinCache = false;
    if (outEmbeddedBacks && (format == "png" || format == "bitmap" || format == "jpg" || format == "jpeg")) {
        int infoW = 0, infoH = 0, infoC = 0;
        if (stbi_info_from_memory(reinterpret_cast<const stbi_uc*>(data), static_cast<int>(size), &infoW, &infoH, &infoC)) {
            if (isNineBySevenSheet(infoW, infoH)) {
                skipBinCache = true;
            }
        }
    }

    std::string binPath;
    if (!cacheKey.empty()) {
        binPath = cacheKey;
        size_t dotPos = binPath.rfind('.');
        if (dotPos != std::string::npos) {
            binPath.replace(dotPos, binPath.size() - dotPos, ".bin");
        } else {
            binPath += ".bin";
        }
        if (!skipBinCache && tryLoadBinaryCache(binPath, cacheKey, cardW, cardH, outBase)) {
            CardTextureCache::instance().setActiveGpuVectorMesh(nullptr);
            if (onProgress && !onProgress(1.0f, "Loaded cached deck artwork.")) return false;
            return true;
        }
    }

    if (format == "emsh" || format == "emshz" || format == "emsh_zlib" || format == "emsh_deflate") {
        if (onProgress && !onProgress(0.25f, "Decoding pre-tessellated GPU vector mesh...")) return false;
        auto mesh = std::make_shared<VectorMesh>();
        if (!VectorMesh::parseAuto(reinterpret_cast<const uint8_t*>(data), size, *mesh)) {
            std::cerr << "[SolEngine] Failed to parse EMSH binary vector mesh deck\n";
            return false;
        }
        CardTextureCache::instance().setActiveGpuVectorMesh(mesh);
        if (CardTextureCache::instance().isGpuCardPipelineActive()) {
            // GPU pipeline will bake all 54 cards via 4x MSAA directly into the card atlas;
            // only mark dimensions and rasterize Q♠ for preview thumbnail if needed.
            for (size_t i = 0; i < CardTextureCache::kCardBackIndex; ++i) {
                outBase[i].width = cardW;
                outBase[i].height = cardH;
                outBase[i].rgba.clear();
            }
            const size_t qIdx = CardTextureCache::cardIndex(Suit::Spades, Rank::Queen);
            const size_t qCell = svgCellIndexForCard(Suit::Spades, Rank::Queen);
            if (qCell < mesh->cells.size()) {
                outBase[qIdx].rgba.assign(static_cast<size_t>(cardW) * cardH * 4, 0);
                mesh->rasterizeCellToRgba(qCell, outBase[qIdx].rgba.data(), cardW, cardH);
            }
            if (onProgress && !onProgress(1.0f, "GPU vector mesh ready for 4x MSAA bake.")) return false;
            return true;
        }
        if (onProgress && !onProgress(0.60f, "Rasterizing pre-tessellated vector mesh (CPU fallback)...")) return false;
        bool ok = rasterizeVectorMeshToTextures(*mesh, cardW, cardH, outBase, theme);
        if (ok && onProgress && !onProgress(1.0f, "Vector mesh card sheet ready.")) return false;
        return ok;
    }

    // Non-EMSH deck: clear any previous GPU vector mesh
    CardTextureCache::instance().setActiveGpuVectorMesh(nullptr);

    if (format == "evec" || format == "evecz" || format == "evec_zlib" || format == "evec_deflate") {
        if (onProgress && !onProgress(0.20f, "Decoding binary vector deck payload...")) return false;
        VectorImage vecImg;
        if (!VectorImage::parseAuto(reinterpret_cast<const uint8_t*>(data), size, vecImg)) {
            std::cerr << "[SolEngine] Failed to parse EVEC binary vector deck\n";
            return false;
        }
        if (onProgress && !onProgress(0.60f, "Rasterizing high-DPI binary vector card sheet...")) return false;
        bool ok = rasterizeVectorToTextures(vecImg, cardW, cardH, outBase, theme, binPath);
        if (ok && onProgress && !onProgress(1.0f, "Binary vector card sheet rasterized.")) return false;
        return ok;
    }

    if (format == "svgz" || format == "svg_zlib" || format == "svg_deflate" || format == "svg") {
        std::cerr << "[SolEngine] Raw SVG/SVGZ deck loading (nanosvg) has been removed. "
                     "Convert your SVG deck to pre-tessellated EMSHZ with: "
                     "python tools/svg_to_evec.py <input.svg> --mesh --compress --update-eats <deck.eats>\n";
        return false;
    } else if (format == "png" || format == "bitmap" || format == "jpg" || format == "jpeg") {
        if (onProgress && !onProgress(0.25f, "Decoding master card sheet bitmap...")) return false;
        int sheetW = 0, sheetH = 0, channels = 0;
        stbi_uc* sheetData = stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(data),
                                                   static_cast<int>(size),
                                                   &sheetW, &sheetH, &channels, 4);
        if (!sheetData) {
            std::cerr << "[SolEngine] Failed to decode image deck (" << format << "): " << stbi_failure_reason() << "\n";
            return false;
        }

        if (onProgress && !onProgress(0.65f, "Extracting 52 card faces & card back...")) {
            stbi_image_free(sheetData);
            return false;
        }
        bool ok = processDecodedSheet(sheetData, sheetW, sheetH, cardW, cardH, outBase, theme, binPath, outEmbeddedBacks);
        stbi_image_free(sheetData);
        if (ok) {
        CardTextureCache::instance().setActiveGpuVectorMesh(nullptr);
    }
    if (ok && onProgress && !onProgress(1.0f, "Bitmap card sheet extracted.")) return false;
        return ok;
    }

    std::cerr << "[SolEngine] Unknown deck format: " << format << "\n";
    return false;
}

static bool loadBaseFromBitmap(
    const std::string& bitmapFilePath,
    int cardW,
    int cardH,
    DeckThemeId& inOutTheme,
    std::array<CardTexture, CardTextureCache::kTotalTextures>& outBase,
    const CardTextureCache::ProgressCallback& onProgress = nullptr,
    std::vector<CardTexture>* outEmbeddedBacks = nullptr
) {
    if (inOutTheme != DeckThemeId::Custom) {
        if (bitmapFilePath.find("baroque_light") != std::string::npos || bitmapFilePath.find("baroque_alabaster") != std::string::npos) {
            inOutTheme = DeckThemeId::BaroqueLight;
        } else if (bitmapFilePath.find("baroque_dark") != std::string::npos) {
            inOutTheme = DeckThemeId::BaroqueDark;
        } else if (bitmapFilePath.find("baroque_noir") != std::string::npos || bitmapFilePath.find("baroque") != std::string::npos) {
            inOutTheme = DeckThemeId::BaroqueNoir;
        }
    }

    std::string binPath = bitmapFilePath;
    size_t dotPos = binPath.rfind('.');
    if (dotPos != std::string::npos) {
        binPath.replace(dotPos, binPath.size() - dotPos, ".bin");
    } else {
        binPath += ".bin";
    }

    bool skipBinCache = false;
    if (outEmbeddedBacks) {
        int infoW = 0, infoH = 0, infoC = 0;
        if (stbi_info(bitmapFilePath.c_str(), &infoW, &infoH, &infoC) && isNineBySevenSheet(infoW, infoH)) {
            skipBinCache = true;
        }
    }

    if (!skipBinCache && tryLoadBinaryCache(binPath, bitmapFilePath, cardW, cardH, outBase)) {
        CardTextureCache::instance().setActiveGpuVectorMesh(nullptr);
        if (onProgress && !onProgress(1.0f, "Loaded cached deck artwork.")) return false;
        return true;
    }

    std::error_code ec;
    if (!std::filesystem::exists(bitmapFilePath, ec)) {
        return false;
    }

    if (onProgress && !onProgress(0.25f, "Decoding bitmap card sheet...")) return false;
    std::cout << "[SolEngine] Loading bitmap deck sheet: " << bitmapFilePath << " ...\n";
    int sheetW = 0, sheetH = 0, channels = 0;
    stbi_uc* sheetData = stbi_load(bitmapFilePath.c_str(), &sheetW, &sheetH, &channels, 4);
    if (!sheetData) {
        std::cerr << "[SolEngine] Failed to load bitmap deck: " << bitmapFilePath << " (" << stbi_failure_reason() << ")\n";
        return false;
    }

    if (onProgress && !onProgress(0.65f, "Extracting 52 card faces & card back...")) {
        stbi_image_free(sheetData);
        return false;
    }
    bool ok = processDecodedSheet(sheetData, sheetW, sheetH, cardW, cardH, outBase, inOutTheme, binPath, outEmbeddedBacks);
    stbi_image_free(sheetData);
    if (ok) {
        CardTextureCache::instance().setActiveGpuVectorMesh(nullptr);
    }
    if (ok && onProgress && !onProgress(1.0f, "Bitmap card sheet extracted.")) return false;
    return ok;
}

static bool loadBaseFromSvg(
    const std::string& svgFilePath,
    int cardW,
    int cardH,
    DeckThemeId /*theme*/,
    std::array<CardTexture, CardTextureCache::kTotalTextures>& outBase,
    const CardTextureCache::ProgressCallback& onProgress = nullptr
) {
    std::string binPath = svgFilePath;
    if (binPath.size() > 4 && binPath.substr(binPath.size() - 4) == ".svg") {
        binPath.replace(binPath.size() - 4, 4, ".bin");
    } else {
        binPath += ".bin";
    }

    if (tryLoadBinaryCache(binPath, svgFilePath, cardW, cardH, outBase)) {
        CardTextureCache::instance().setActiveGpuVectorMesh(nullptr);
        if (onProgress && !onProgress(1.0f, "Loaded cached deck artwork.")) return false;
        return true;
    }

    std::error_code ec;
    if (!std::filesystem::exists(svgFilePath, ec)) {
        return false;
    }

    std::cerr << "[SolEngine] Raw SVG deck loading ('" << svgFilePath
              << "') has been removed with nanosvg. Convert to pre-tessellated EMSHZ with: "
                 "python tools/svg_to_evec.py " << svgFilePath << " --mesh --compress -o <out.emshz>\n";
    return false;
}

static bool loadBaseFromEats(
    const std::string& eatsFilePath,
    int& inOutCardW,
    int& inOutCardH,
    DeckThemeId& outTheme,
    float& outCornerRadius,
    std::array<CardTexture, CardTextureCache::kTotalTextures>& outBase,
    const CardTextureCache::ProgressCallback& onProgress = nullptr,
    std::vector<CardTexture>* outEmbeddedBacks = nullptr,
    int singleCardIndex = -1,
    bool* outPixelArt = nullptr,
    bool* outResponsivePixelArt = nullptr
) {
    int cardW = inOutCardW;
    int cardH = inOutCardH;
    int definedCardW = 0;
    int definedCardH = 0;
    bool isPixelArt = false;
    bool isResponsivePixelArt = false;

    if (eatsFilePath.find("solengine") != std::string::npos || eatsFilePath.find("solenshade") != std::string::npos) {
        outTheme = DeckThemeId::SolEngineClassic;
    } else if (eatsFilePath.find("cyberpunk") != std::string::npos) {
        outTheme = DeckThemeId::Cyberpunk;
    } else if (eatsFilePath.find("anime") != std::string::npos) {
        outTheme = DeckThemeId::Anime;
    } else if (eatsFilePath.find("lowpoly") != std::string::npos) {
        outTheme = DeckThemeId::Custom;
    } else if (eatsFilePath.find("steampunk") != std::string::npos) {
        outTheme = DeckThemeId::SteampunkAi;
    } else if (eatsFilePath.find("sol_classic.eats") != std::string::npos || eatsFilePath.find("classic.eats") != std::string::npos) {
        outTheme = DeckThemeId::ClassicVector;
    } else if (eatsFilePath.find("baroque_light") != std::string::npos || eatsFilePath.find("baroque_alabaster") != std::string::npos) {
        outTheme = DeckThemeId::BaroqueLight;
    } else if (eatsFilePath.find("baroque_dark") != std::string::npos) {
        outTheme = DeckThemeId::BaroqueDark;
    } else if (eatsFilePath.find("baroque_cell_shaded") != std::string::npos || eatsFilePath.find("imperial_baroque") != std::string::npos) {
        outTheme = DeckThemeId::BaroqueCellShaded;
    } else if (eatsFilePath.find("shader_stained_glass") != std::string::npos) {
        outTheme = DeckThemeId::StainedGlass;
    } else if (eatsFilePath.find("shader_holo_synthwave") != std::string::npos) {
        outTheme = DeckThemeId::PolychromeCrt;
    } else if (eatsFilePath.find("shader_watercolor_sketch") != std::string::npos) {
        outTheme = DeckThemeId::WatercolorSketch;
    } else if (eatsFilePath.find("baroque_noir") != std::string::npos || eatsFilePath.find("baroque") != std::string::npos) {
        outTheme = DeckThemeId::BaroqueNoir;
    } else {
        outTheme = DeckThemeId::Custom;
    }

    std::string binPath = eatsFilePath;
    size_t dotPos = binPath.rfind('.');
    if (dotPos != std::string::npos) {
        binPath.replace(dotPos, binPath.size() - dotPos, ".bin");
    } else {
        binPath += ".bin";
    }

    bool skipBinCache = (singleCardIndex >= 0);
    if (!skipBinCache) {
        std::ifstream hdrFile(eatsFilePath, std::ios::binary);
        if (hdrFile.is_open()) {
            std::string hdr(2048, '\0');
            hdrFile.read(&hdr[0], 2048);
            hdr.resize(static_cast<size_t>(hdrFile.gcount()));
            if (hdr.find("pixel_art") != std::string::npos) {
                skipBinCache = true;
            }
        }
    }

    if (!skipBinCache && tryLoadBinaryCache(binPath, eatsFilePath, cardW, cardH, outBase)) {
        CardTextureCache::instance().setActiveGpuVectorMesh(nullptr);
        if (onProgress && !onProgress(1.0f, "Loaded cached deck artwork.")) return false;
        return true;
    }

    std::ifstream file(eatsFilePath, std::ios::binary);
    if (!file.is_open()) {
        return false;
    }
    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    file.close();

    if (onProgress && !onProgress(0.04f, "Evaluating Eatscript deck recipe...")) {
        return false;
    }
    std::cout << "[SolEngine] Parsing Eatscript deck recipe: " << eatsFilePath << " ...\n";

    std::string scriptPart = content;
    std::string blobPart;
    size_t markerPos = content.find("__BLOB__");
    if (markerPos == std::string::npos) {
        markerPos = content.find("__DATA__");
    }
    if (markerPos != std::string::npos) {
        scriptPart = content.substr(0, markerPos);
        size_t nextLine = content.find('\n', markerPos);
        if (nextLine != std::string::npos) {
            blobPart = content.substr(nextLine + 1);
        }
    }

    eatsbits::eatscript::Evaluator evaluator;
    bool apiCalled = false;
    std::vector<uint8_t> apiBlob;
    std::string apiFormat = "svgz";
    int apiCardW = cardW;
    int apiCardH = cardH;

    auto setDeckFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                         const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        apiCalled = true;
        std::string rawStr;
        if (!args.empty() && args[0].isString()) {
            rawStr = args[0].asString();
        } else if (kwargs.find("blob") != kwargs.end()) {
            rawStr = kwargs.at("blob").asString();
        }

        if (rawStr.rfind("data:", 0) == 0) {
            auto parsed = eatsbits::ui::parseDataUri(rawStr);
            if (parsed && !parsed->data.empty()) {
                apiBlob = std::move(parsed->data);
                if (parsed->mimeType.find("svg") != std::string::npos) apiFormat = "svg";
                else if (parsed->mimeType.find("png") != std::string::npos) apiFormat = "png";
                else if (parsed->mimeType.find("jpeg") != std::string::npos || parsed->mimeType.find("jpg") != std::string::npos) apiFormat = "jpg";
            }
        }
        if (apiBlob.empty() && !rawStr.empty()) {
            apiBlob = eatsbits::ui::base64Decode(rawStr);
            if (apiBlob.empty()) {
                apiBlob.assign(rawStr.begin(), rawStr.end());
            }
        }

        const eatsbits::eatscript::Value* optsDict = nullptr;
        if (args.size() > 1 && args[1].isDict()) {
            optsDict = &args[1];
        }

        auto getOptString = [&](const std::string& key, const std::string& defVal) {
            if (kwargs.find(key) != kwargs.end()) return kwargs.at(key).asString();
            if (optsDict && optsDict->hasKey(key)) return optsDict->get(key).asString();
            return defVal;
        };
        auto getOptInt = [&](const std::string& key, int defVal) {
            if (kwargs.find(key) != kwargs.end()) return kwargs.at(key).asInt(defVal);
            if (optsDict && optsDict->hasKey(key)) return optsDict->get(key).asInt(defVal);
            return defVal;
        };
        auto getOptFloat = [&](const std::string& key, float defVal) {
            if (kwargs.find(key) != kwargs.end()) return kwargs.at(key).asFloat(defVal);
            if (optsDict && optsDict->hasKey(key)) return optsDict->get(key).asFloat(defVal);
            return defVal;
        };

        apiFormat = getOptString("format", apiFormat);
        apiCardW = getOptInt("card_w", apiCardW);
        apiCardH = getOptInt("card_h", apiCardH);

        auto getOptBool = [&](const std::string& key, bool defVal) {
            if (kwargs.find(key) != kwargs.end()) return kwargs.at(key).asBoolean(defVal);
            if (optsDict && optsDict->hasKey(key)) return optsDict->get(key).asBoolean(defVal);
            return defVal;
        };
        if (getOptBool("pixel_art", false)) {
            isPixelArt = true;
        }
        if (getOptBool("responsive", false) ||
            (optsDict && optsDict->hasKey("tiers") && optsDict->get("tiers").isList() && !optsDict->get("tiers").asList().empty())) {
            isResponsivePixelArt = true;
        }
        int dw = getOptInt("card_w", 0);
        int dh = getOptInt("card_h", 0);
        if (dw > 0) definedCardW = dw;
        if (dh > 0) definedCardH = dh;
        float cr = getOptFloat("corner_radius", -1.0f);
        if (cr >= 0.0f) {
            outCornerRadius = cr;
        }

        std::string tId = getOptString("theme_id", getOptString("theme", ""));
        if (!tId.empty()) {
            if (tId == "solengine" || tId == "solenshade") outTheme = DeckThemeId::SolEngineClassic;
            else if (tId == "sol_classic" || tId == "classic") outTheme = DeckThemeId::ClassicVector;
            else if (tId == "steampunk") outTheme = DeckThemeId::SteampunkAi;
            else if (tId == "anime") outTheme = DeckThemeId::Anime;
            else if (tId == "cyberpunk") outTheme = DeckThemeId::Cyberpunk;
            else if (tId == "baroque_light" || tId == "baroque_alabaster") outTheme = DeckThemeId::BaroqueLight;
            else if (tId == "baroque_dark") outTheme = DeckThemeId::BaroqueDark;
            else if (tId == "baroque_cell_shaded" || tId == "imperial_baroque") outTheme = DeckThemeId::BaroqueCellShaded;
            else if (tId == "shader_stained_glass") outTheme = DeckThemeId::StainedGlass;
            else if (tId == "shader_holo_synthwave") outTheme = DeckThemeId::PolychromeCrt;
            else if (tId == "shader_watercolor_sketch") outTheme = DeckThemeId::WatercolorSketch;
            else if (tId == "baroque_noir" || tId == "baroque_relief" || tId == "baroque_arches" || tId == "baroque") outTheme = DeckThemeId::BaroqueNoir;
        }

        return eatsbits::eatscript::Value(true);
    };

    std::filesystem::path eatsPathObj(eatsFilePath);
    std::string deckOriginSlug = eatsPathObj.stem().string();

    struct DeclaredBack {
        std::string id;
        std::string name;
        std::string func;
        std::string blob;
        std::string format;
        std::string svg;
    };
    std::vector<DeclaredBack> declaredBacks;

    auto parseBackDict = [](const eatsbits::eatscript::Value& dictVal) -> DeclaredBack {
        DeclaredBack db;
        if (!dictVal.isDict()) return db;
        if (dictVal.hasKey("id")) db.id = dictVal.get("id").asString();
        if (dictVal.hasKey("name")) db.name = dictVal.get("name").asString();
        if (dictVal.hasKey("func")) db.func = dictVal.get("func").asString();
        if (dictVal.hasKey("blob")) db.blob = dictVal.get("blob").asString();
        if (dictVal.hasKey("format")) db.format = dictVal.get("format").asString();
        if (dictVal.hasKey("svg")) db.svg = dictVal.get("svg").asString();
        return db;
    };

    auto themeFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                       const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        const auto* optsDict = (!args.empty() && args[0].isDict()) ? &args[0] : nullptr;
        auto getOptString = [&](const std::string& key, const std::string& defVal) {
            if (kwargs.find(key) != kwargs.end()) return kwargs.at(key).asString();
            if (optsDict && optsDict->hasKey(key)) return optsDict->get(key).asString();
            return defVal;
        };
        auto getOptFloat = [&](const std::string& key, float defVal) {
            if (kwargs.find(key) != kwargs.end()) return kwargs.at(key).asFloat(defVal);
            if (optsDict && optsDict->hasKey(key)) return optsDict->get(key).asFloat(defVal);
            return defVal;
        };
        std::string themeId = getOptString("id", getOptString("theme_id", ""));
        if (!themeId.empty()) {
            if (themeId == "solengine" || themeId == "solenshade") outTheme = DeckThemeId::SolEngineClassic;
            else if (themeId == "sol_classic" || themeId == "classic") outTheme = DeckThemeId::ClassicVector;
            else if (themeId == "steampunk") outTheme = DeckThemeId::SteampunkAi;
            else if (themeId == "anime") outTheme = DeckThemeId::Anime;
            else if (themeId == "cyberpunk") outTheme = DeckThemeId::Cyberpunk;
            else if (themeId == "baroque_light" || themeId == "baroque_alabaster") outTheme = DeckThemeId::BaroqueLight;
            else if (themeId == "baroque_dark") outTheme = DeckThemeId::BaroqueDark;
            else if (themeId == "baroque_cell_shaded" || themeId == "imperial_baroque") outTheme = DeckThemeId::BaroqueCellShaded;
            else if (themeId == "shader_stained_glass") outTheme = DeckThemeId::StainedGlass;
            else if (themeId == "shader_holo_synthwave") outTheme = DeckThemeId::PolychromeCrt;
            else if (themeId == "shader_watercolor_sketch") outTheme = DeckThemeId::WatercolorSketch;
            else if (themeId == "baroque_noir" || themeId == "baroque_relief" || themeId == "baroque_arches" || themeId == "baroque") outTheme = DeckThemeId::BaroqueNoir;
        }
        auto getOptInt = [&](const std::string& key, int defVal) {
            if (kwargs.find(key) != kwargs.end()) return kwargs.at(key).asInt(defVal);
            if (optsDict && optsDict->hasKey(key)) return optsDict->get(key).asInt(defVal);
            return defVal;
        };
        auto getOptBool = [&](const std::string& key, bool defVal) {
            if (kwargs.find(key) != kwargs.end()) return kwargs.at(key).asBoolean(defVal);
            if (optsDict && optsDict->hasKey(key)) return optsDict->get(key).asBoolean(defVal);
            return defVal;
        };
        if (getOptBool("pixel_art", false)) {
            isPixelArt = true;
        }
        if (getOptBool("responsive", false) ||
            (optsDict && optsDict->hasKey("tiers") && optsDict->get("tiers").isList() && !optsDict->get("tiers").asList().empty())) {
            isResponsivePixelArt = true;
        }
        int dw = getOptInt("card_w", 0);
        int dh = getOptInt("card_h", 0);
        if (dw > 0) definedCardW = dw;
        if (dh > 0) definedCardH = dh;
        float cr = getOptFloat("corner_radius", -1.0f);
        if (cr >= 0.0f) {
            outCornerRadius = cr;
        }

        if (optsDict && optsDict->hasKey("card_backs")) {
            const auto& cbs = optsDict->get("card_backs");
            if (cbs.isList()) {
                for (const auto& item : cbs.asList()) {
                    declaredBacks.push_back(parseBackDict(item));
                }
            }
        }
        return eatsbits::eatscript::Value(true);
    };

    auto addCardBackFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                            const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        if (!args.empty() && args[0].isDict()) {
            declaredBacks.push_back(parseBackDict(args[0]));
        } else if (!kwargs.empty()) {
            DeclaredBack db;
            if (kwargs.find("id") != kwargs.end()) db.id = kwargs.at("id").asString();
            if (kwargs.find("name") != kwargs.end()) db.name = kwargs.at("name").asString();
            if (kwargs.find("func") != kwargs.end()) db.func = kwargs.at("func").asString();
            if (kwargs.find("blob") != kwargs.end()) db.blob = kwargs.at("blob").asString();
            if (kwargs.find("format") != kwargs.end()) db.format = kwargs.at("format").asString();
            if (kwargs.find("svg") != kwargs.end()) db.svg = kwargs.at("svg").asString();
            declaredBacks.push_back(db);
        }
        return eatsbits::eatscript::Value(true);
    };

    auto setCornerRadiusFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                                 const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        float r = eatsbits::eatscript::resolveArg(args, kwargs, 0, "radius", eatsbits::eatscript::Value(24.0)).asFloat(24.0f);
        outCornerRadius = r;
        return eatsbits::eatscript::Value(true);
    };

    std::shared_ptr<VectorMesh> dynamicEmshMesh;
    auto parseHexRgba32 = [](const std::string& s, uint32_t& outRgba) -> bool {
        if (s.empty()) return false;
        size_t off = (s[0] == '#') ? 1u : 0u;
        const size_t hexLen = s.size() - off;
        if (hexLen != 6u && hexLen != 8u) return false;
        auto hexVal = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
            if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
            return -1;
        };
        auto readByte = [&](size_t idx) -> int {
            int hi = hexVal(s[off + idx]);
            int lo = hexVal(s[off + idx + 1]);
            if (hi < 0 || lo < 0) return -1;
            return (hi << 4) | lo;
        };
        int r = readByte(0), g = readByte(2), b = readByte(4);
        int a = (hexLen == 8u) ? readByte(6) : 255;
        if (r < 0 || g < 0 || b < 0 || a < 0) return false;
        outRgba = (static_cast<uint32_t>(a) << 24) |
                  (static_cast<uint32_t>(b) << 16) |
                  (static_cast<uint32_t>(g) << 8) |
                  static_cast<uint32_t>(r);
        return true;
    };
    auto parsePaletteOverrides = [&](const eatsbits::eatscript::Value& val,
                                     std::vector<std::pair<uint8_t, uint32_t>>& outOverrides) {
        if (val.isDict()) {
            for (const auto& kv : val.asDict()) {
                int slot = -1;
                try { slot = std::stoi(kv.first); } catch (...) { slot = -1; }
                if (slot < 0 || slot >= 255) continue;
                uint32_t rgba = 0;
                if (kv.second.isString() && parseHexRgba32(kv.second.asString(), rgba)) {
                    outOverrides.emplace_back(static_cast<uint8_t>(slot), rgba);
                }
            }
        } else if (val.isList()) {
            const auto& lst = val.asList();
            for (size_t i = 0; i < lst.size() && i < 255; ++i) {
                uint32_t rgba = 0;
                if (lst[i].isString() && parseHexRgba32(lst[i].asString(), rgba)) {
                    outOverrides.emplace_back(static_cast<uint8_t>(i), rgba);
                }
            }
        }
    };

    auto setEmshDeckFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                             const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        std::string rawStr;
        if (!args.empty() && args[0].isString()) {
            rawStr = args[0].asString();
        } else if (kwargs.find("blob") != kwargs.end()) {
            rawStr = kwargs.at("blob").asString();
        }
        std::vector<uint8_t> libBytes;
        if (rawStr.rfind("data:", 0) == 0) {
            auto parsed = eatsbits::ui::parseDataUri(rawStr);
            if (parsed && !parsed->data.empty()) libBytes = std::move(parsed->data);
        }
        if (libBytes.empty() && !rawStr.empty()) {
            libBytes = eatsbits::ui::base64Decode(rawStr);
            if (libBytes.empty()) libBytes.assign(rawStr.begin(), rawStr.end());
        }
        if (libBytes.empty()) return eatsbits::eatscript::Value(false);

        const eatsbits::eatscript::Value* cellsVal = nullptr;
        if (args.size() > 1 && args[1].isList()) cellsVal = &args[1];
        else if (kwargs.find("cells") != kwargs.end() && kwargs.at("cells").isList()) cellsVal = &kwargs.at("cells");
        if (!cellsVal) return eatsbits::eatscript::Value(false);

        const eatsbits::eatscript::Value* optsDict = nullptr;
        if (args.size() > 2 && args[2].isDict()) optsDict = &args[2];

        auto getOptInt = [&](const std::string& key, int defVal) {
            if (kwargs.find(key) != kwargs.end()) return kwargs.at(key).asInt(defVal);
            if (optsDict && optsDict->hasKey(key)) return optsDict->get(key).asInt(defVal);
            return defVal;
        };
        auto getOptFloat = [&](const std::string& key, float defVal) {
            if (kwargs.find(key) != kwargs.end()) return kwargs.at(key).asFloat(defVal);
            if (optsDict && optsDict->hasKey(key)) return optsDict->get(key).asFloat(defVal);
            return defVal;
        };

        apiCardW = getOptInt("card_w", apiCardW);
        apiCardH = getOptInt("card_h", apiCardH);
        float cr = getOptFloat("corner_radius", -1.0f);
        if (cr >= 0.0f) outCornerRadius = cr;

        VectorMeshSymbolLibrary lib;
        if (!VectorMeshSymbolLibrary::parseAuto(libBytes.data(), libBytes.size(), lib)) {
            std::cerr << "[SolEngine] sol.set_emsh_deck: failed to parse EMSH symbol library\n";
            return eatsbits::eatscript::Value(false);
        }

        std::vector<std::pair<uint8_t, uint32_t>> deckPalOverrides;
        if (optsDict && optsDict->hasKey("palette")) {
            parsePaletteOverrides(optsDict->get("palette"), deckPalOverrides);
        } else if (kwargs.find("palette") != kwargs.end()) {
            parsePaletteOverrides(kwargs.at("palette"), deckPalOverrides);
        }

        const float defaultW = static_cast<float>(apiCardW);
        const float defaultH = static_cast<float>(apiCardH);
        constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;

        auto parseInst = [&](const eatsbits::eatscript::Value& iv, VectorMeshInstanceSpec& spec) -> bool {
            if (iv.isDict()) {
                int symId = iv.hasKey("sym") ? iv.get("sym").asInt(-1) : -1;
                if (symId < 0) return false;
                spec.symIdx = static_cast<uint16_t>(symId);
                spec.colOverride = static_cast<uint8_t>(iv.hasKey("col") ? iv.get("col").asInt(255) : 255);
                uint8_t fl = static_cast<uint8_t>(iv.hasKey("flags") ? iv.get("flags").asInt(0) : 0);
                if (iv.hasKey("flip_x") && iv.get("flip_x").asBoolean()) fl |= 1u;
                if (iv.hasKey("flip_y") && iv.get("flip_y").asBoolean()) fl |= 2u;
                if (iv.hasKey("rot180") && iv.get("rot180").asBoolean()) fl |= 4u;
                spec.instFlags = fl;
                spec.tx = iv.hasKey("tx") ? iv.get("tx").asFloat(0.0f) : 0.0f;
                spec.ty = iv.hasKey("ty") ? iv.get("ty").asFloat(0.0f) : 0.0f;
                spec.sx = iv.hasKey("sx") ? iv.get("sx").asFloat(1.0f) : 1.0f;
                spec.sy = iv.hasKey("sy") ? iv.get("sy").asFloat(1.0f) : 1.0f;
                if (iv.hasKey("rot")) spec.rot = iv.get("rot").asFloat(0.0f);
                else if (iv.hasKey("rot_deg")) spec.rot = iv.get("rot_deg").asFloat(0.0f) * kDegToRad;
                else spec.rot = 0.0f;
                return true;
            }
            if (iv.isList()) {
                const auto& l = iv.asList();
                if (l.empty()) return false;
                int symId = l[0].asInt(-1);
                if (symId < 0) return false;
                spec.symIdx = static_cast<uint16_t>(symId);
                spec.tx = (l.size() > 1) ? l[1].asFloat(0.0f) : 0.0f;
                spec.ty = (l.size() > 2) ? l[2].asFloat(0.0f) : 0.0f;
                spec.sx = (l.size() > 3) ? l[3].asFloat(1.0f) : 1.0f;
                spec.sy = (l.size() > 4) ? l[4].asFloat(1.0f) : 1.0f;
                spec.rot = (l.size() > 5) ? (l[5].asFloat(0.0f) * kDegToRad) : 0.0f;
                spec.instFlags = static_cast<uint8_t>((l.size() > 6) ? l[6].asInt(0) : 0);
                spec.colOverride = static_cast<uint8_t>((l.size() > 7) ? l[7].asInt(255) : 255);
                return true;
            }
            return false;
        };

        const auto& cellList = cellsVal->asList();
        std::vector<VectorMeshDynamicCell> dynCells;
        dynCells.reserve(cellList.size());
        for (const auto& cv : cellList) {
            VectorMeshDynamicCell dc;
            dc.minX = 0.0f;
            dc.minY = 0.0f;
            dc.maxX = defaultW;
            dc.maxY = defaultH;
            eatsbits::eatscript::Value instListOwned;
            const eatsbits::eatscript::Value* instListVal = nullptr;
            if (cv.isDict()) {
                if (cv.hasKey("min_x")) dc.minX = cv.get("min_x").asFloat(0.0f);
                if (cv.hasKey("min_y")) dc.minY = cv.get("min_y").asFloat(0.0f);
                if (cv.hasKey("max_x")) dc.maxX = cv.get("max_x").asFloat(defaultW);
                if (cv.hasKey("max_y")) dc.maxY = cv.get("max_y").asFloat(defaultH);
                if (cv.hasKey("palette")) parsePaletteOverrides(cv.get("palette"), dc.paletteOverrides);
                if (cv.hasKey("instances")) {
                    instListOwned = cv.get("instances");
                    if (instListOwned.isList()) instListVal = &instListOwned;
                }
            } else if (cv.isList()) {
                instListVal = &cv;
            }
            if (instListVal) {
                const auto& il = instListVal->asList();
                dc.instances.reserve(il.size());
                for (const auto& iv : il) {
                    VectorMeshInstanceSpec spec;
                    if (parseInst(iv, spec)) dc.instances.push_back(spec);
                }
            }
            dynCells.push_back(std::move(dc));
        }

        auto assembled = std::make_shared<VectorMesh>();
        if (!lib.assemble(dynCells, *assembled, deckPalOverrides)) {
            std::cerr << "[SolEngine] sol.set_emsh_deck: failed to assemble dynamic EMSH cells\n";
            return eatsbits::eatscript::Value(false);
        }
        dynamicEmshMesh = std::move(assembled);
        apiCalled = true;
        return eatsbits::eatscript::Value(true);
    };

    evaluator.setVariable("seed", eatsbits::eatscript::Value(static_cast<double>(CardTextureCache::instance().lowPolySeed())));
    evaluator.setVariable("sol", eatsbits::eatscript::Value(std::map<std::string, eatsbits::eatscript::Value>{}));
    evaluator.registerMemberFunction("sol", "create_theme", themeFn);
    evaluator.registerMemberFunction("sol", "set_theme", themeFn);
    evaluator.registerMemberFunction("sol", "define_deck", themeFn);
    evaluator.registerMemberFunction("sol", "set_deck", setDeckFn);
    evaluator.registerMemberFunction("sol", "set_emsh_deck", setEmshDeckFn);
    evaluator.registerMemberFunction("sol", "add_card_back", addCardBackFn);
    evaluator.registerMemberFunction("sol", "set_corner_radius", setCornerRadiusFn);
    evaluator.registerFunction("create_theme", themeFn);
    evaluator.registerFunction("set_theme", themeFn);
    evaluator.registerFunction("set_deck", setDeckFn);
    evaluator.registerFunction("set_emsh_deck", setEmshDeckFn);
    evaluator.registerFunction("add_card_back", addCardBackFn);
    evaluator.registerFunction("set_corner_radius", setCornerRadiusFn);

    CardCanvas::bindToEvaluator(evaluator, nullptr);
    evaluator.evaluateSource(scriptPart);

    if (!evaluator.getLastError().empty()) {
        std::cerr << "[SolEngine] Eatscript deck parse/eval error in " << eatsFilePath << ":\n"
                  << "              " << evaluator.getLastError() << "\n";
    }

    if (outPixelArt) *outPixelArt = isPixelArt;
    if (outResponsivePixelArt) *outResponsivePixelArt = isResponsivePixelArt;

    if (evaluator.hasFunction("on_draw_card_face") || evaluator.hasFunction("on_draw_card_back")) {
        const bool callerUsedDefault = (inOutCardW == CardTextureCache::kDefaultCardW && inOutCardH == CardTextureCache::kDefaultCardH);
        if (callerUsedDefault) {
            if (definedCardW > 0 && definedCardH > 0) {
                cardW = definedCardW;
                cardH = definedCardH;
            } else if (definedCardW > 0) {
                cardW = definedCardW;
                cardH = static_cast<int>(std::round(static_cast<float>(definedCardW) * 1.40f));
            } else if (isPixelArt) {
                cardW = 70;
                cardH = 98;
            }
        }
        std::cout << "[SolEngine] Generating procedural card deck via Eatscript drawing API ("
                  << cardW << "x" << cardH << (isPixelArt ? ", pixel-art" : "") << ")...\n";

        const Suit suits[4] = { Suit::Spades, Suit::Hearts, Suit::Diamonds, Suit::Clubs };
        const char* suitNames[4] = { "spades", "hearts", "diamonds", "clubs" };
        const char* suitDisplayNames[4] = { "Spades", "Hearts", "Diamonds", "Clubs" };
        const char* rankNames[13] = { "A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K" };

        CardCanvas canvas(cardW, cardH);
        CardCanvas::bindToEvaluator(evaluator, &canvas);

        for (int sIdx = 0; sIdx < 4; ++sIdx) {
            Suit s = suits[sIdx];
            for (int rIdx = 1; rIdx <= 13; ++rIdx) {
                Rank r = static_cast<Rank>(rIdx);
                size_t destIdx = CardTextureCache::cardIndex(s, r);
                if (singleCardIndex >= 0 && static_cast<int>(destIdx) != singleCardIndex) {
                    continue;
                }
                int cardNum = sIdx * 13 + rIdx;
                if (onProgress) {
                    float frac = 0.05f + 0.88f * (static_cast<float>(cardNum - 1) / static_cast<float>(CardTextureCache::kTotalTextures));
                    std::string msg = "Synthesizing Card " + std::to_string(cardNum) + "/53 (" +
                                      std::string(rankNames[rIdx - 1]) + " of " + std::string(suitDisplayNames[sIdx]) + ")...";
                    if (!onProgress(frac, msg)) {
                        return false;
                    }
                }

                CardTexture& tex = outBase[destIdx];
                tex.width = cardW;
                tex.height = cardH;

                canvas.clear(0x00000000);
                if (evaluator.hasFunction("on_draw_card_face")) {
                    evaluator.callFunction("on_draw_card_face", {
                        eatsbits::eatscript::Value("ctx"),
                        eatsbits::eatscript::Value(rankNames[rIdx - 1]),
                        eatsbits::eatscript::Value(suitNames[sIdx]),
                        eatsbits::eatscript::Value(static_cast<double>(cardW)),
                        eatsbits::eatscript::Value(static_cast<double>(cardH))
                    });
                    if (!evaluator.getLastError().empty()) {
                        std::cerr << "[SolEngine] on_draw_card_face error (" << rankNames[rIdx - 1] << " of " << suitNames[sIdx] << "): "
                                  << evaluator.getLastError() << "\n";
                    }
                } else {
                    canvas.drawCardFace(rankNames[rIdx - 1], s, static_cast<float>(cardW), static_cast<float>(cardH));
                }
                tex.rgba = canvas.rgba();
            }
        }

        if (singleCardIndex >= 0) {
            inOutCardW = cardW;
            inOutCardH = cardH;
            return true;
        }

        if (onProgress && !onProgress(0.93f, "Synthesizing Card 53/53 (Card Back)...")) {
            return false;
        }

        // Card Backs: Discover all on_draw_card_back* functions defined in the recipe
        for (const auto& fnName : evaluator.getFunctionNames()) {
            if (fnName.rfind("on_draw_card_back", 0) == 0) {
                std::string backId = (fnName == "on_draw_card_back") ? "default" : fnName.substr(17);
                if (!backId.empty() && backId[0] == '_') backId = backId.substr(1);
                if (backId.empty()) backId = "default";

                bool exists = false;
                for (const auto& db : declaredBacks) {
                    if (db.func == fnName || db.id == backId) { exists = true; break; }
                }
                if (!exists) {
                    DeclaredBack db;
                    db.id = backId;
                    db.name = (backId == "default") ? (deckOriginSlug + " Default") : backId;
                    db.func = fnName;
                    declaredBacks.push_back(db);
                }
            }
        }

        // Synthesize and register each card back into CardBackRegistry
        CardBackDescriptor primaryDesc;
        bool hasPrimary = false;

        for (const auto& db : declaredBacks) {
            CardBackDescriptor desc;
            desc.id = db.id;
            desc.displayName = db.name.empty() ? db.id : db.name;
            desc.deckOrigin = deckOriginSlug;
            desc.type = CardBackType::Eatscript;

            if (!db.func.empty() && evaluator.hasFunction(db.func)) {
                canvas.clear(0x00000000);
                evaluator.callFunction(db.func, {
                    eatsbits::eatscript::Value("ctx"),
                    eatsbits::eatscript::Value(static_cast<double>(cardW)),
                    eatsbits::eatscript::Value(static_cast<double>(cardH))
                });
                desc.baseTexture.width = cardW;
                desc.baseTexture.height = cardH;
                desc.baseTexture.rgba = canvas.rgba();
                CardBackRegistry::instance().registerDeckBack(desc);
                if (!hasPrimary || db.id == "default" || db.func == "on_draw_card_back") {
                    primaryDesc = desc;
                    hasPrimary = true;
                }
            } else if (!db.blob.empty()) {
                desc.type = (db.format == "svg") ? CardBackType::Vector : CardBackType::Bitmap;
                std::vector<uint8_t> blobData;
                if (db.blob.rfind("data:", 0) == 0) {
                    auto p = eatsbits::ui::parseDataUri(db.blob);
                    if (p) blobData = std::move(p->data);
                } else {
                    blobData = eatsbits::ui::base64Decode(db.blob);
                }
                if (blobData.empty()) blobData.assign(db.blob.begin(), db.blob.end());
                if (CardBackRegistry::loadMemoryBack(desc.baseTexture, blobData.data(), blobData.size(), db.format, cardW, cardH)) {
                    CardBackRegistry::instance().registerDeckBack(desc);
                    if (!hasPrimary) { primaryDesc = desc; hasPrimary = true; }
                }
            } else if (!db.svg.empty()) {
                desc.type = CardBackType::Vector;
                if (CardBackRegistry::loadVectorBack(desc.baseTexture, db.svg, cardW, cardH)) {
                    CardBackRegistry::instance().registerDeckBack(desc);
                    if (!hasPrimary) { primaryDesc = desc; hasPrimary = true; }
                }
            }
        }

        // Card Back
        size_t backIdx = CardTextureCache::kCardBackIndex;
        CardTexture& backTex = outBase[backIdx];
        backTex.width = cardW;
        backTex.height = cardH;

        if (hasPrimary) {
            backTex = primaryDesc.baseTexture;
        } else if (evaluator.hasFunction("on_draw_card_back")) {
            canvas.clear(0x00000000);
            evaluator.callFunction("on_draw_card_back", {
                eatsbits::eatscript::Value("ctx"),
                eatsbits::eatscript::Value(static_cast<double>(cardW)),
                eatsbits::eatscript::Value(static_cast<double>(cardH))
            });
            backTex.rgba = canvas.rgba();
        } else {
            canvas.clear(0x00000000);
            canvas.fillRoundedRect(0, 0, static_cast<float>(cardW), static_cast<float>(cardH), 8.0f, 0xFF1B365D);
            canvas.strokeRoundedRect(cardW * 0.05f, cardH * 0.04f, cardW * 0.90f, cardH * 0.92f, 6.0f, 0xFFD4AF37, 1.5f);
            backTex.rgba = canvas.rgba();
        }

        for (size_t v = 1; v < CardTextureCache::kCardBackVariants; ++v) {
            outBase[CardTextureCache::kCardBackIndex + v] = outBase[CardTextureCache::kCardBackIndex];
        }

        if (onProgress && !onProgress(0.97f, "Saving compressed deck cache...")) {
            return false;
        }
        if (!isPixelArt && !binPath.empty()) {
            saveBinaryCache(binPath, cardW, cardH, outBase);
        }
        if (onProgress && !onProgress(1.0f, "Procedural deck synthesis complete.")) {
            return false;
        }
        inOutCardW = cardW;
        inOutCardH = cardH;
        return true;
    }

    if (dynamicEmshMesh && !dynamicEmshMesh->empty()) {
        cardW = apiCardW;
        cardH = apiCardH;
        inOutCardW = cardW;
        inOutCardH = cardH;
        if (singleCardIndex >= 0 && static_cast<size_t>(singleCardIndex) < CardTextureCache::kCardBackIndex) {
            // Preview-only single card rasterization: NEVER clobber activeGpuVectorMesh_!
            size_t cellIdx = static_cast<size_t>(singleCardIndex);
            if (singleCardIndex < 52) {
                Suit s = static_cast<Suit>(singleCardIndex / 13);
                Rank r = static_cast<Rank>((singleCardIndex % 13) + 1);
                cellIdx = svgCellIndexForCard(s, r);
            }
            if (cellIdx < dynamicEmshMesh->cells.size()) {
                outBase[singleCardIndex].width = cardW;
                outBase[singleCardIndex].height = cardH;
                outBase[singleCardIndex].rgba.assign(static_cast<size_t>(cardW) * cardH * 4, 0);
                dynamicEmshMesh->rasterizeCellToRgba(cellIdx, outBase[singleCardIndex].rgba.data(), cardW, cardH);
                return true;
            }
            return false;
        }
        CardTextureCache::instance().setActiveGpuVectorMesh(dynamicEmshMesh);
        if (CardTextureCache::instance().isGpuCardPipelineActive()) {
            for (size_t i = 0; i < CardTextureCache::kCardBackIndex; ++i) {
                outBase[i].width = cardW;
                outBase[i].height = cardH;
                outBase[i].rgba.clear();
            }
            const size_t qIdx = CardTextureCache::cardIndex(Suit::Spades, Rank::Queen);
            const size_t qCell = svgCellIndexForCard(Suit::Spades, Rank::Queen);
            if (qCell < dynamicEmshMesh->cells.size()) {
                outBase[qIdx].rgba.assign(static_cast<size_t>(cardW) * cardH * 4, 0);
                dynamicEmshMesh->rasterizeCellToRgba(qCell, outBase[qIdx].rgba.data(), cardW, cardH);
            }
            if (onProgress && !onProgress(1.0f, "Dynamic EMSH vector mesh ready for 4x MSAA bake.")) return false;
            return true;
        }
        if (onProgress && !onProgress(0.60f, "Rasterizing dynamic EMSH vector mesh (CPU fallback)...")) return false;
        bool ok = rasterizeVectorMeshToTextures(*dynamicEmshMesh, cardW, cardH, outBase, outTheme);
        if (ok && onProgress && !onProgress(1.0f, "Dynamic EMSH card sheet ready.")) return false;
        return ok;
    }

    std::vector<uint8_t> rawBytes;
    std::string format = "svgz";

    if (apiCalled && !apiBlob.empty()) {
        rawBytes = std::move(apiBlob);
        format = apiFormat;
        cardW = apiCardW;
        cardH = apiCardH;
    } else {
        if (evaluator.hasVariable("format")) {
            format = evaluator.getVariable("format").asString();
        } else if (evaluator.hasVariable("deck_format")) {
            format = evaluator.getVariable("deck_format").asString();
        }

        if (evaluator.hasVariable("card_w")) {
            cardW = static_cast<int>(evaluator.getVariable("card_w").asNumber());
        }
        if (evaluator.hasVariable("card_h")) {
            cardH = static_cast<int>(evaluator.getVariable("card_h").asNumber());
        }

        if (!blobPart.empty()) {
            rawBytes.assign(blobPart.begin(), blobPart.end());
        } else {
            std::string blobStr;
            if (evaluator.hasVariable("deck_blob")) {
                blobStr = evaluator.getVariable("deck_blob").asString();
            } else if (evaluator.hasVariable("blob")) {
                blobStr = evaluator.getVariable("blob").asString();
            }
            if (!blobStr.empty()) {
                rawBytes = eatsbits::ui::base64Decode(blobStr);
                if (rawBytes.empty() && format == "svg") {
                    rawBytes.assign(blobStr.begin(), blobStr.end());
                }
            }
        }
    }

    if (rawBytes.empty()) {
        std::cerr << "[SolEngine] No deck payload found in Eatscript deck: " << eatsFilePath << "\n";
        return false;
    }

    inOutCardW = cardW;
    inOutCardH = cardH;
    bool loaded = loadBaseFromMemory(rawBytes.data(), rawBytes.size(), format, cardW, cardH, outTheme, eatsFilePath, outBase, onProgress, outEmbeddedBacks);
    if (loaded && (evaluator.hasFunction("on_draw_card_watermark") || evaluator.hasFunction("on_post_process_card"))) {
        const std::string hookName = evaluator.hasFunction("on_draw_card_watermark")
            ? "on_draw_card_watermark" : "on_post_process_card";
        const Suit suits[4] = { Suit::Spades, Suit::Hearts, Suit::Diamonds, Suit::Clubs };
        const char* suitNames[4] = { "spades", "hearts", "diamonds", "clubs" };
        const char* rankNames[13] = { "A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K" };

        CardCanvas wmCanvas(cardW, cardH);
        CardCanvas::bindToEvaluator(evaluator, &wmCanvas);
        for (int sIdx = 0; sIdx < 4; ++sIdx) {
            for (int rIdx = 1; rIdx <= 13; ++rIdx) {
                size_t destIdx = CardTextureCache::cardIndex(suits[sIdx], static_cast<Rank>(rIdx));
                CardTexture& tex = outBase[destIdx];
                if (tex.width != cardW || tex.height != cardH || tex.rgba.size() != static_cast<size_t>(cardW * cardH * 4)) {
                    continue;
                }
                wmCanvas.setRgba(tex.rgba);
                evaluator.callFunction(hookName, {
                    eatsbits::eatscript::Value("ctx"),
                    eatsbits::eatscript::Value(rankNames[rIdx - 1]),
                    eatsbits::eatscript::Value(suitNames[sIdx]),
                    eatsbits::eatscript::Value(static_cast<double>(cardW)),
                    eatsbits::eatscript::Value(static_cast<double>(cardH))
                });
                if (!evaluator.getLastError().empty()) {
                    std::cerr << "[SolEngine] " << hookName << " error: " << evaluator.getLastError() << "\n";
                    break;
                }
                tex.rgba = wmCanvas.rgba();
            }
        }
        if (!isPixelArt && !binPath.empty()) {
            saveBinaryCache(binPath, cardW, cardH, outBase);
        }
    }
    return loaded;
}

bool CardTextureCache::loadBaseDeckTheme(
    DeckThemeId theme,
    int cardW,
    int cardH,
    std::array<CardTexture, kTotalTextures>& outBase,
    const ProgressCallback& onProgress
) {
    const bool isLowPoly = (theme == DeckThemeId::SolPolyWhite ||
                            theme == DeckThemeId::SolPolyDark ||
                            theme == DeckThemeId::ScoundrelLowPoly ||
                            theme == DeckThemeId::MemoryLowPoly ||
                            theme == DeckThemeId::SolPolyMobile ||
                            theme == DeckThemeId::SolPolyJumbo);
    if (theme == currentTheme_ && isLoaded_ &&
        (!isLowPoly || loadedLowPolySeed_ == lowPolySeed_) &&
        &outBase != &baseTextures_ &&
        baseTextures_[0].width == cardW &&
        baseTextures_[0].height == cardH &&
        !baseTextures_[0].rgba.empty()) {
        outBase = baseTextures_;
        if (onProgress && !onProgress(1.0f, "Loaded active deck master.")) return false;
        return true;
    }

    activeGpuVectorMesh_.reset();

    if (isLowPoly) {
        LowPolyDeckOptions lpOpts{};
        lpOpts.seed = lowPolySeed_;
        if (theme == DeckThemeId::SolPolyWhite) {
            lpOpts.style = LowPolyStyle::Classic;
            lpOpts.bg = LowPolyBg::White;
            lpOpts.clearBottomRight = false;
        } else if (theme == DeckThemeId::SolPolyMobile) {
            lpOpts.style = LowPolyStyle::Mobile;
            lpOpts.bg = LowPolyBg::White;
            lpOpts.clearBottomRight = false;
        } else if (theme == DeckThemeId::SolPolyDark) {
            lpOpts.style = LowPolyStyle::Classic;
            lpOpts.bg = LowPolyBg::Dark;
            lpOpts.clearBottomRight = false;
        } else if (theme == DeckThemeId::MemoryLowPoly) {
            lpOpts.style = LowPolyStyle::Memory;
            lpOpts.bg = LowPolyBg::Dark;
            lpOpts.clearBottomRight = false;
        } else if (theme == DeckThemeId::SolPolyJumbo) {
            lpOpts.style = LowPolyStyle::Jumbo;
            lpOpts.bg = LowPolyBg::White;
            lpOpts.clearBottomRight = true;
        } else {
            lpOpts.style = LowPolyStyle::Scoundrel;
            lpOpts.bg = LowPolyBg::Dark;
            lpOpts.clearBottomRight = true;
        }
        if (LowPolyDeckGenerator::generateDeckTextures(lpOpts, cardW, cardH, outBase, onProgress)) {
            if (&outBase == &baseTextures_) {
                deckCornerRadius_ = 0.0f;
                loadedLowPolySeed_ = lowPolySeed_;
            }
            return true;
        }
        return false;
    }

    DeckThemeId loadedTheme = theme;
    float cornerRadius = -1.0f;
    int targetW = cardW;
    int targetH = cardH;

    auto tryEats = [&](const std::string& path) -> bool {
        targetW = cardW;
        targetH = cardH;
        return loadBaseFromEats(path, targetW, targetH, loadedTheme, cornerRadius, outBase, onProgress);
    };
    auto tryBitmap = [&](const std::string& path) -> bool {
        return loadBaseFromBitmap(path, cardW, cardH, loadedTheme, outBase, onProgress);
    };
    auto trySvg = [&](const std::string& path) -> bool {
        return loadBaseFromSvg(path, cardW, cardH, theme, outBase, onProgress);
    };

    if (theme == DeckThemeId::ClassicVector || theme == DeckThemeId::SolEngineClassic) {
        if (loadBaseFromMemory(kSolClassicEmshzData, kSolClassicEmshzSize, "emshz",
                               cardW, cardH, DeckThemeId::ClassicVector, "", outBase, onProgress)) {
            return true;
        }
        const std::string candidateEats[] = {
            "decks/sol_classic.eats",
            "/decks/sol_classic.eats",
            "/user/sol_classic.eats",
            "../decks/sol_classic.eats",
            "../../decks/sol_classic.eats"
        };
        for (const auto& path : candidateEats) {
            if (tryEats(path)) return true;
        }
    } else if (theme == DeckThemeId::SteampunkAi) {
        bool loaded = false;
        const std::string candidateEats[] = {
            "decks/steampunk.eats",
            "/decks/steampunk.eats",
            "/user/steampunk.eats",
            "../decks/steampunk.eats",
            "../../decks/steampunk.eats"
        };
        for (const auto& path : candidateEats) {
            if (tryEats(path)) { loaded = true; break; }
        }
        if (!loaded) {
            const std::string candidateBitmaps[] = {
                "decks/steampunk.jpg",
                "decks/steampunk.png",
                "../decks/steampunk.jpg",
                "../decks/steampunk.png",
                "../../decks/steampunk.jpg",
                "../../decks/steampunk.png"
            };
            for (const auto& path : candidateBitmaps) {
                if (tryBitmap(path)) { loaded = true; break; }
            }
        }
        if (!loaded) {
            const std::string candidateSvgs[] = {
                "decks/steampunk_svg.svg",
                "../decks/steampunk_svg.svg",
                "../../decks/steampunk_svg.svg"
            };
            for (const auto& path : candidateSvgs) {
                if (trySvg(path)) { loaded = true; break; }
            }
        }
        if (loaded) {
            bakeThemeCardBack(outBase[CardTextureCache::kCardBackIndex], DeckThemeId::SteampunkAi, cardW, cardH);
            for (size_t v = 1; v < CardTextureCache::kCardBackVariants; ++v) {
                outBase[CardTextureCache::kCardBackIndex + v] = outBase[CardTextureCache::kCardBackIndex];
            }
            return true;
        }
    } else if (theme == DeckThemeId::BaroqueNoir) {
        const std::string candidateEats[] = {
            "decks/baroque_arches.eats",
            "decks/baroque_noir.eats",
            "decks/baroque_relief.eats",
            "/decks/baroque_arches.eats",
            "/decks/baroque_noir.eats",
            "/decks/baroque_relief.eats",
            "/user/baroque_arches.eats",
            "/user/baroque_noir.eats",
            "../decks/baroque_arches.eats",
            "../decks/baroque_noir.eats",
            "../../decks/baroque_arches.eats",
            "../../decks/baroque_noir.eats"
        };
        for (const auto& path : candidateEats) {
            if (tryEats(path)) return true;
        }
        const std::string candidateBitmaps[] = {
            "decks/baroque_relief_KRITA_proc.jpg",
            "decks/baroque_noir.jpg",
            "decks/baroque_relief.jpg",
            "decks/baroque_noir.png",
            "../decks/baroque_relief_KRITA_proc.jpg",
            "../decks/baroque_noir.jpg",
            "../../decks/baroque_noir.jpg"
        };
        for (const auto& path : candidateBitmaps) {
            if (tryBitmap(path)) return true;
        }
    } else if (theme == DeckThemeId::BaroqueLight) {
        const std::string candidateEats[] = {
            "decks/baroque_light.eats",
            "decks/baroque_alabaster.eats",
            "/decks/baroque_light.eats",
            "/decks/baroque_alabaster.eats",
            "/user/baroque_light.eats",
            "../decks/baroque_light.eats",
            "../../decks/baroque_light.eats"
        };
        for (const auto& path : candidateEats) {
            if (tryEats(path)) return true;
        }
        const std::string candidateBitmaps[] = {
            "decks/baroque_light.jpg",
            "decks/baroque_alabaster.jpg",
            "decks/baroque_light.png",
            "decks/baroque_alabaster.png",
            "../decks/baroque_light.jpg",
            "../../decks/baroque_light.jpg"
        };
        for (const auto& path : candidateBitmaps) {
            if (tryBitmap(path)) return true;
        }
    } else if (theme == DeckThemeId::BaroqueDark) {
        const std::string candidateEats[] = {
            "decks/baroque_dark.eats",
            "/decks/baroque_dark.eats",
            "/user/baroque_dark.eats",
            "../decks/baroque_dark.eats",
            "../../decks/baroque_dark.eats"
        };
        for (const auto& path : candidateEats) {
            if (tryEats(path)) return true;
        }
        const std::string candidateBitmaps[] = {
            "decks/baroque_dark.jpg",
            "decks/baroque_dark.png",
            "../decks/baroque_dark.jpg",
            "../../decks/baroque_dark.jpg"
        };
        for (const auto& path : candidateBitmaps) {
            if (tryBitmap(path)) return true;
        }
    } else if (theme == DeckThemeId::BaroqueCellShaded) {
        const std::string candidateEats[] = {
            "decks/baroque_cell_shaded.eats",
            "decks/imperial_baroque.eats",
            "/decks/baroque_cell_shaded.eats",
            "/decks/imperial_baroque.eats",
            "/user/baroque_cell_shaded.eats",
            "../decks/baroque_cell_shaded.eats",
            "../decks/imperial_baroque.eats",
            "../../decks/baroque_cell_shaded.eats",
            "../../decks/imperial_baroque.eats"
        };
        for (const auto& path : candidateEats) {
            if (tryEats(path)) return true;
        }
    } else if (theme == DeckThemeId::StainedGlass) {
        for (const auto& path : {"decks/shader_stained_glass.eats", "/decks/shader_stained_glass.eats", "../decks/shader_stained_glass.eats", "../../decks/shader_stained_glass.eats"}) {
            if (tryEats(path)) return true;
        }
    } else if (theme == DeckThemeId::PolychromeCrt) {
        for (const auto& path : {"decks/shader_holo_synthwave.eats", "/decks/shader_holo_synthwave.eats", "../decks/shader_holo_synthwave.eats", "../../decks/shader_holo_synthwave.eats"}) {
            if (tryEats(path)) return true;
        }
    } else if (theme == DeckThemeId::WatercolorSketch) {
        for (const auto& path : {"decks/shader_watercolor_sketch.eats", "/decks/shader_watercolor_sketch.eats", "../decks/shader_watercolor_sketch.eats", "../../decks/shader_watercolor_sketch.eats"}) {
            if (tryEats(path)) return true;
        }
    } else if (theme == DeckThemeId::Custom) {
        const std::string candidateEats[] = {
            "decks/custom.eats",
            "/decks/custom.eats",
            "/user/custom.eats",
            "../decks/custom.eats",
            "../../decks/custom.eats"
        };
        for (const auto& path : candidateEats) {
            if (tryEats(path)) return true;
        }
        const std::string candidateBitmaps[] = {
            "decks/custom.jpg",
            "decks/custom.png",
            "../decks/custom.jpg",
            "../../decks/custom.jpg"
        };
        for (const auto& path : candidateBitmaps) {
            if (tryBitmap(path)) return true;
        }
    } else if (theme == DeckThemeId::Anime) {
        const std::string candidateEats[] = {
            "decks/anime.eats",
            "/decks/anime.eats",
            "/user/anime.eats",
            "../decks/anime.eats",
            "../../decks/anime.eats"
        };
        for (const auto& path : candidateEats) {
            if (tryEats(path)) return true;
        }
        const std::string candidateBitmaps[] = {
            "decks/anime.jpg",
            "decks/anime.png",
            "../decks/anime.jpg",
            "../../decks/anime.jpg"
        };
        for (const auto& path : candidateBitmaps) {
            if (tryBitmap(path)) return true;
        }
        const std::string candidateSvgs[] = {
            "decks/anime_svg.svg",
            "../decks/anime_svg.svg",
            "../../decks/anime_svg.svg"
        };
        for (const auto& path : candidateSvgs) {
            if (trySvg(path)) return true;
        }
    } else if (theme == DeckThemeId::Cyberpunk) {
        const std::string candidateEats[] = {
            "decks/cyberpunk.eats",
            "/decks/cyberpunk.eats",
            "/user/cyberpunk.eats",
            "../decks/cyberpunk.eats",
            "../../decks/cyberpunk.eats"
        };
        for (const auto& path : candidateEats) {
            if (tryEats(path)) return true;
        }
        const std::string candidateBitmaps[] = {
            "decks/cyberpunk.jpg",
            "decks/cyberpunk.png",
            "../decks/cyberpunk.jpg",
            "../../decks/cyberpunk.jpg"
        };
        for (const auto& path : candidateBitmaps) {
            if (tryBitmap(path)) return true;
        }
        const std::string candidateSvgs[] = {
            "decks/cyberpunk_svg.svg",
            "../decks/cyberpunk_svg.svg",
            "../../decks/cyberpunk_svg.svg"
        };
        for (const auto& path : candidateSvgs) {
            if (trySvg(path)) return true;
        }
    }

    if (theme != DeckThemeId::ClassicVector && theme != DeckThemeId::SolEngineClassic) {
        std::cout << "[SolEngine] Themed deck not found, falling back to built-in Sol Classic.\n";
        return loadBaseDeckTheme(DeckThemeId::ClassicVector, cardW, cardH, outBase, onProgress);
    }

    std::cout << "[SolEngine] Falling back to built-in procedural high-res card textures.\n";
    bakeBaseProceduralDeck(cardW, cardH, outBase, onProgress);
    return true;
}

bool CardTextureCache::loadDeckTheme(DeckThemeId theme, int cardW, int cardH) {
    CardBackRegistry::instance().initialize(cardW, cardH);
    CardBackRegistry::instance().scanScriptBacks("card_backs", cardW, cardH);
    CardBackRegistry::instance().scanCompanionBacks("decks", cardW, cardH);
    currentTheme_ = theme;
    cardW_ = cardW;
    cardH_ = cardH;

    if (!loadBaseDeckTheme(theme, cardW, cardH, baseTextures_, nullptr)) {
        return false;
    }
    if (theme != DeckThemeId::Custom) {
        currentDeckId_ = currentDeckSlug();
    }
    loadedLowPolySeed_ = lowPolySeed_;
    isLoaded_ = true;
    setActiveCardBack(activeCardBackId_, true);
    applyConditioningAndSync(wearLevel_, cardStock_, colorMode_);
    return true;
}

bool CardTextureCache::bakeStagedConditioning(
    StagingDeck& staging,
    CardWearLevel wear,
    CardStock stock,
    const ProgressCallback& onProgress,
    CardColorMode colorMode
) {
    if (!staging.hasNewBase) {
        staging.theme = currentTheme_;
        staging.cardW = cardW_;
        staging.cardH = cardH_;
        staging.pixelArt = pixelArtDeck_;
        staging.responsivePixelArt = responsivePixelArt_;
    }
    staging.wearLevel = staging.pixelArt ? CardWearLevel::Pristine : wear;
    staging.cardStock = staging.pixelArt ? CardStock::None : stock;
    staging.cardColorMode = colorMode;

    const bool hasMeshBase = (activeGpuVectorMesh_ != nullptr && !activeGpuVectorMesh_->empty());

    // If staging hasNewBase was set but staging.baseTextures is empty (e.g. moved-from),
    // clear hasNewBase so we fall back to baseTextures_ (unless a GPU EMSH vector mesh is staged).
    if (!hasMeshBase && staging.hasNewBase && (staging.baseTextures[0].width <= 0 || staging.baseTextures[0].rgba.empty())) {
        staging.hasNewBase = false;
    }
    // If baseTextures_ is empty, load it from the current deck theme
    if (!hasMeshBase && !staging.hasNewBase && (baseTextures_[0].width <= 0 || baseTextures_[0].rgba.empty())) {
        std::cout << "[SolEngine] baseTextures_ empty; reloading base deck artwork for theme " << deckThemeName(currentTheme_) << "...\n";
        loadBaseDeckTheme(currentTheme_, cardW_, cardH_, baseTextures_, nullptr);
    }

    const auto& srcBase = staging.hasNewBase ? staging.baseTextures : baseTextures_;
    if (!hasMeshBase && (srcBase[0].width <= 0 || srcBase[0].rgba.empty())) {
        std::cerr << "[SolEngine] Error: Cannot condition deck - base textures are missing/empty!\n";
        return false;
    }

    // Fast GPU path: skip CPU conditioning and CPU mipmap packing; GPU will condition the atlas in <1 ms.
    if (gpuCardPipelineActive_) {
        if (onProgress) {
            onProgress(1.0f, "GPU conditioning ready.");
        }
        return true;
    }

    bool ok = applyCardConditioning(
        srcBase,
        staging.textures,
        wear,
        stock,
        [&onProgress](float frac, const char* desc) -> bool {
            if (onProgress) {
                return onProgress(frac * 0.90f, std::string(desc));
            }
            return true;
        },
        colorMode
    );
    if (!ok) return false;

    if (onProgress && !onProgress(0.92f, "Pre-packing ARGB32 buffers & mipmaps...")) {
        return false;
    }
    syncArgb32AndMips(staging.textures);

    if (onProgress && !onProgress(1.0f, "Conditioning complete.")) {
        return false;
    }
    return true;
}

bool CardTextureCache::loadStagedDeckTheme(
    StagingDeck& staging,
    DeckThemeId theme,
    CardWearLevel wear,
    CardStock stock,
    int cardW,
    int cardH,
    const ProgressCallback& onProgress,
    CardColorMode colorMode
) {
    if (onProgress && !onProgress(0.02f, "Loading card artwork master...")) {
        return false;
    }

    staging.theme = theme;
    staging.wearLevel = staging.pixelArt ? CardWearLevel::Pristine : wear;
    staging.cardStock = staging.pixelArt ? CardStock::None : stock;
    staging.cardColorMode = colorMode;
    staging.cardW = cardW;
    staging.cardH = cardH;
    staging.hasNewBase = false;
    staging.cornerRadius = -1.0f;
    staging.hasNewBase = false;
    staging.pixelArt = false;
    staging.responsivePixelArt = false;

    auto baseProgress = [&onProgress](float p, const std::string& msg) -> bool {
        if (!onProgress) return true;
        return onProgress(0.02f + p * 0.70f, msg);
    };

    if (!loadBaseDeckTheme(theme, cardW, cardH, staging.baseTextures, baseProgress)) {
        return false;
    }
    staging.hasNewBase = true;

    auto condProgress = [&onProgress](float p, const std::string& msg) -> bool {
        if (!onProgress) return true;
        return onProgress(0.72f + p * 0.28f, msg);
    };

    return bakeStagedConditioning(staging, wear, stock, condProgress, colorMode);
}

bool CardTextureCache::loadStagedFileDeck(
    StagingDeck& staging,
    const std::string& filePath,
    CardWearLevel wear,
    CardStock stock,
    int cardW,
    int cardH,
    const ProgressCallback& onProgress,
    CardColorMode colorMode
) {
    if (onProgress && !onProgress(0.02f, "Loading custom deck file...")) {
        return false;
    }

    staging.theme = DeckThemeId::Custom;
    if (staging.deckId.empty()) {
        staging.deckId = "custom";
    }
    staging.customFilePath = filePath;
    staging.wearLevel = staging.pixelArt ? CardWearLevel::Pristine : wear;
    staging.cardStock = staging.pixelArt ? CardStock::None : stock;
    staging.cardColorMode = colorMode;
    staging.cardW = cardW;
    staging.cardH = cardH;
    staging.cornerRadius = -1.0f;
    staging.hasNewBase = false;
    staging.pixelArt = false;
    staging.responsivePixelArt = false;

    std::string ext;
    size_t dot = filePath.rfind('.');
    if (dot != std::string::npos) {
        ext = filePath.substr(dot);
        for (char& c : ext) c = static_cast<char>(std::tolower(c));
    }

    auto baseProgress = [&onProgress](float p, const std::string& msg) -> bool {
        if (!onProgress) return true;
        return onProgress(0.02f + p * 0.70f, msg);
    };

    staging.embeddedBacks.clear();
    bool loaded = false;
    if (ext == ".eats") {
        loaded = loadBaseFromEats(filePath, staging.cardW, staging.cardH, staging.theme, staging.cornerRadius, staging.baseTextures, baseProgress, &staging.embeddedBacks, -1, &staging.pixelArt, &staging.responsivePixelArt);
    } else if (ext == ".png" || ext == ".jpg" || ext == ".jpeg") {
        loaded = loadBaseFromBitmap(filePath, staging.cardW, staging.cardH, staging.theme, staging.baseTextures, baseProgress, &staging.embeddedBacks);
    } else if (ext == ".svg") {
        loaded = loadBaseFromSvg(filePath, staging.cardW, staging.cardH, staging.theme, staging.baseTextures, baseProgress);
    } else {
        loaded = loadBaseFromEats(filePath, staging.cardW, staging.cardH, staging.theme, staging.cornerRadius, staging.baseTextures, baseProgress, &staging.embeddedBacks, -1, &staging.pixelArt, &staging.responsivePixelArt);
    }

    if (!loaded) {
        return false;
    }
    staging.hasNewBase = true;

    auto condProgress = [&onProgress](float p, const std::string& msg) -> bool {
        if (!onProgress) return true;
        return onProgress(0.72f + p * 0.28f, msg);
    };

    return bakeStagedConditioning(staging, wear, stock, condProgress, colorMode);
}

bool CardTextureCache::loadStagedMemoryDeck(
    StagingDeck& staging,
    const uint8_t* data,
    size_t size,
    const std::string& format,
    DeckThemeId theme,
    const std::string& cacheKey,
    CardWearLevel wear,
    CardStock stock,
    int cardW,
    int cardH,
    const ProgressCallback& onProgress,
    CardColorMode colorMode
) {
    if (onProgress && !onProgress(0.02f, "Decoding embedded deck payload...")) {
        return false;
    }

    staging.theme = theme;
    staging.wearLevel = staging.pixelArt ? CardWearLevel::Pristine : wear;
    staging.cardStock = staging.pixelArt ? CardStock::None : stock;
    staging.cardColorMode = colorMode;
    staging.cardW = cardW;
    staging.cardH = cardH;
    staging.hasNewBase = false;

    auto baseProgress = [&onProgress](float p, const std::string& msg) -> bool {
        if (!onProgress) return true;
        return onProgress(0.02f + p * 0.70f, msg);
    };

    staging.embeddedBacks.clear();
    if (!loadBaseFromMemory(data, size, format, cardW, cardH, theme, cacheKey, staging.baseTextures, baseProgress, &staging.embeddedBacks)) {
        return false;
    }
    staging.hasNewBase = true;

    auto condProgress = [&onProgress](float p, const std::string& msg) -> bool {
        if (!onProgress) return true;
        return onProgress(0.72f + p * 0.28f, msg);
    };

    return bakeStagedConditioning(staging, wear, stock, condProgress, colorMode);
}

void CardTextureCache::commitStagedDeck(StagingDeck&& staging) {
    const bool hasCpuTextures = (staging.textures[0].width > 0 && staging.textures[0].height > 0 && !staging.textures[0].rgba.empty());
    const bool hasGpuMesh = gpuCardPipelineActive_ && activeGpuVectorMesh_ != nullptr && !activeGpuVectorMesh_->empty();
    const bool hasGpuBaseOnly = gpuCardPipelineActive_ &&
        (hasGpuMesh ||
         (staging.hasNewBase && staging.baseTextures[0].width > 0 && !staging.baseTextures[0].rgba.empty()) ||
         (!staging.hasNewBase && baseTextures_[0].width > 0 && !baseTextures_[0].rgba.empty()));
    if (!hasCpuTextures && !hasGpuBaseOnly) {
        std::cerr << "[SolEngine] Error: Refusing to commit empty/invalid staged deck!\n";
        return;
    }
    if (staging.hasNewBase) {
        if (!staging.baseTextures[0].rgba.empty()) {
            // Raster / cached / procedural deck base textures supersede any previous EMSH GPU vector mesh
            activeGpuVectorMesh_.reset();
        }
        baseTextures_ = std::move(staging.baseTextures);
        loadedLowPolySeed_ = lowPolySeed_;
    }
    if (hasCpuTextures) {
        textures_ = std::move(staging.textures);
    }
    currentTheme_ = staging.theme;
    if (!staging.deckId.empty()) {
        currentDeckId_ = staging.deckId;
    } else if (currentTheme_ != DeckThemeId::Custom) {
        currentDeckId_ = currentDeckSlug();
    } else {
        currentDeckId_ = "custom";
    }
    if (currentDeckId_ == "custom") {
        currentTheme_ = DeckThemeId::Custom;
        if (!staging.customFilePath.empty()) {
            customDeckPath_ = staging.customFilePath;
        }
        registerCustomDeck(customDeckPath_);
    }
    wearLevel_ = staging.wearLevel;
    cardStock_ = staging.cardStock;
    colorMode_ = staging.cardColorMode;
    cardW_ = staging.cardW;
    cardH_ = staging.cardH;
    if (staging.hasNewBase) {
        pixelArtDeck_ = staging.pixelArt;
        responsivePixelArt_ = staging.responsivePixelArt;
        activeEatsDeckPath_ = staging.customFilePath;
        pixelTierCache_.clear();
        if (pixelArtDeck_ && responsivePixelArt_ && cardW_ > 0 && cardH_ > 0) {
            const uint32_t key = (static_cast<uint32_t>(cardW_) << 16u) | static_cast<uint32_t>(cardH_);
            pixelTierCache_[key] = PixelTierEntry{ cardW_, cardH_, baseTextures_ };
        }
    }
    if (staging.cornerRadius >= 0.0f) {
        setDeckCornerRadius(staging.cornerRadius);
    }
    if (hasCpuTextures) {
        previewFaceTexture_ = textures_[cardIndex(Suit::Spades, Rank::Queen)];
    } else {
        previewFaceTexture_ = baseTextures_[cardIndex(Suit::Spades, Rank::Queen)];
    }
    previewDeckTheme_ = currentTheme_;
    previewDeckId_ = currentDeckId_;
    previewWear_ = wearLevel_;
    previewStock_ = cardStock_;
    previewColorMode_ = colorMode_;
    previewLowPolySeed_ = lowPolySeed_;
    if (!staging.embeddedBacks.empty()) {
        registerEmbeddedDeckBacks(currentDeckSlug(), staging.embeddedBacks);
    }
    isLoaded_ = true;
    setActiveCardBack(activeCardBackId_, true);
    if (hasCpuTextures) {
        updateSampledEdgeColors();
    } else {
        float er = 0.86f, eg = 0.84f, eb = 0.80f;
        if (sampleTextureEdgeColor(baseTextures_[cardIndex(Suit::Spades, Rank::Ace)], er, eg, eb)) {
            faceEdgeR_ = er;
            faceEdgeG_ = eg;
            faceEdgeB_ = eb;
        }
    }
    if (!staging.hasNewBase && hasGpuBaseOnly && hasGpuAtlas_) {
        atlasConditioningDirty_ = true;
    } else {
        atlasDirty_ = true;
    }
}

bool CardTextureCache::loadDeckFromMemory(
    const uint8_t* data,
    size_t size,
    const std::string& format,
    int cardW,
    int cardH,
    DeckThemeId theme,
    const std::string& cacheKey
) {
    if (!loadBaseFromMemory(data, size, format, cardW, cardH, theme, cacheKey, baseTextures_, nullptr)) {
        return false;
    }
    cardW_ = cardW;
    cardH_ = cardH;
    currentTheme_ = theme;
    applyConditioningAndSync(wearLevel_, cardStock_, colorMode_);
    isLoaded_ = true;
    return true;
}

bool CardTextureCache::loadEatsDeck(const std::string& eatsFilePath, int cardW, int cardH) {
    DeckThemeId theme = currentTheme_;
    float cornerRadius = -1.0f;
    int targetW = cardW;
    int targetH = cardH;
    std::vector<CardTexture> embeddedBacks;
    if (!loadBaseFromEats(eatsFilePath, targetW, targetH, theme, cornerRadius, baseTextures_, nullptr, &embeddedBacks, -1, &pixelArtDeck_, &responsivePixelArt_)) {
        return false;
    }
    activeEatsDeckPath_ = eatsFilePath;
    pixelTierCache_.clear();
    currentTheme_ = theme;
    if (theme != DeckThemeId::Custom) {
        currentDeckId_ = currentDeckSlug();
    }
    cardW_ = targetW;
    cardH_ = targetH;
    if (cornerRadius >= 0.0f) {
        setDeckCornerRadius(cornerRadius);
    }
    if (!embeddedBacks.empty()) {
        registerEmbeddedDeckBacks(currentDeckSlug(), embeddedBacks);
    }
    if (pixelArtDeck_ && responsivePixelArt_ && cardW_ > 0 && cardH_ > 0) {
        const uint32_t key = (static_cast<uint32_t>(cardW_) << 16u) | static_cast<uint32_t>(cardH_);
        pixelTierCache_[key] = PixelTierEntry{ cardW_, cardH_, baseTextures_ };
    }
    applyConditioningAndSync(pixelArtDeck_ ? CardWearLevel::Pristine : wearLevel_,
                             pixelArtDeck_ ? CardStock::None : cardStock_,
                             colorMode_);
    isLoaded_ = true;
    return true;
}

bool CardTextureCache::ensurePixelArtTier(int targetW, int targetH) {
    if (!pixelArtDeck_ || !responsivePixelArt_ || activeEatsDeckPath_.empty()) {
        return false;
    }
    targetW = std::clamp(targetW, 25, 280);
    targetH = std::clamp(targetH, 35, 392);
    if (cardW_ == targetW && cardH_ == targetH) {
        return false;
    }
    const uint32_t key = (static_cast<uint32_t>(targetW) << 16u) | static_cast<uint32_t>(targetH);
    auto it = pixelTierCache_.find(key);
    if (it != pixelTierCache_.end() && it->second.w == targetW && it->second.h == targetH) {
        baseTextures_ = it->second.baseTextures;
    } else {
        std::array<CardTexture, kTotalTextures> newBase{};
        DeckThemeId theme = currentTheme_;
        float cornerRadius = deckCornerRadius_;
        int w = targetW;
        int h = targetH;
        std::vector<CardTexture> embeddedBacks;
        bool isPx = pixelArtDeck_;
        bool isResp = responsivePixelArt_;
        if (!loadBaseFromEats(activeEatsDeckPath_, w, h, theme, cornerRadius, newBase, nullptr, &embeddedBacks, -1, &isPx, &isResp)) {
            return false;
        }
        targetW = w;
        targetH = h;
        const uint32_t actualKey = (static_cast<uint32_t>(targetW) << 16u) | static_cast<uint32_t>(targetH);
        if (pixelTierCache_.size() >= 6) {
            pixelTierCache_.clear();
        }
        pixelTierCache_[actualKey] = PixelTierEntry{ targetW, targetH, newBase };
        baseTextures_ = std::move(newBase);
    }
    cardW_ = targetW;
    cardH_ = targetH;
    applyConditioningAndSync(CardWearLevel::Pristine, CardStock::None, colorMode_);
    if (!gpuCardPipelineActive_) {
        previewFaceTexture_ = textures_[cardIndex(Suit::Spades, Rank::Queen)];
    } else {
        previewFaceTexture_ = baseTextures_[cardIndex(Suit::Spades, Rank::Queen)];
    }
    atlasDirty_ = true;
    return true;
}

bool CardTextureCache::loadBitmapDeck(const std::string& bitmapFilePath, int cardW, int cardH) {
    DeckThemeId theme = currentTheme_;
    std::vector<CardTexture> embeddedBacks;
    if (!loadBaseFromBitmap(bitmapFilePath, cardW, cardH, theme, baseTextures_, nullptr, &embeddedBacks)) {
        return false;
    }
    currentTheme_ = theme;
    cardW_ = cardW;
    cardH_ = cardH;
    if (!embeddedBacks.empty()) {
        registerEmbeddedDeckBacks(currentDeckSlug(), embeddedBacks);
    }
    applyConditioningAndSync(wearLevel_, cardStock_, colorMode_);
    isLoaded_ = true;
    return true;
}

bool CardTextureCache::loadVectorDeck(const std::string& svgFilePath, int cardW, int cardH) {
    if (!loadBaseFromSvg(svgFilePath, cardW, cardH, currentTheme_, baseTextures_, nullptr)) {
        return false;
    }
    cardW_ = cardW;
    cardH_ = cardH;
    applyConditioningAndSync(wearLevel_, cardStock_, colorMode_);
    isLoaded_ = true;
    return true;
}

void CardTextureCache::bakeProceduralDeck(int cardW, int cardH) {
    cardW_ = cardW;
    cardH_ = cardH;
    bakeBaseProceduralDeck(cardW, cardH, baseTextures_, nullptr);
    applyConditioningAndSync(wearLevel_, cardStock_, colorMode_);
    isLoaded_ = true;
}

const CardTexture* CardTextureCache::getCardTexture(Suit s, Rank r) const noexcept {
    size_t idx = cardIndex(s, r);
    return (idx < textures_.size() && isLoaded_) ? &textures_[idx] : nullptr;
}

const CardTexture* CardTextureCache::getJokerTexture(bool red) const noexcept {
    if (!isLoaded_) return nullptr;
    size_t idx = red ? kJokerRedIndex : kJokerBlackIndex;
    return (idx < textures_.size() && textures_[idx].width > 0) ? &textures_[idx] : nullptr;
}

const CardTexture* CardTextureCache::getCardBackTexture(uint8_t cardId) const noexcept {
    if (!isLoaded_) return nullptr;
    const size_t v = static_cast<size_t>(cardId) % kCardBackVariants;
    const CardTexture& tex = textures_[kCardBackIndex + v];
    if (tex.width > 0 && (!tex.argb32.empty() || !tex.rgba.empty())) {
        return &tex;
    }
    return &textures_[kCardBackIndex];
}

const CardTexture* CardTextureCache::getTextureByIndex(size_t index) const noexcept {
    return (index < textures_.size() && isLoaded_) ? &textures_[index] : nullptr;
}

bool CardTextureCache::buildGpuAtlas(eatsbits::ui::BatchRenderer2D& renderer) {
    if (!isLoaded_) return false;

    // 4096 x 4096 texture atlas for the GPU, holding uncompressed native full-resolution cards.
    // Stream each card slot directly to the GPU texture to avoid allocating a 64 MB CPU staging buffer.
    constexpr int kAtlasDim = 4096;
    const bool useGpuPipeline = renderer.supportsGpuCardBake();
    if (useGpuPipeline) {
        gpuCardPipelineActive_ = true;
    }
    std::vector<uint8_t> swizzleScratch;

    auto computeSlotRect = [&](int slotIdx, int srcW, int srcH, int& outX, int& outY) -> bool {
        const int slotPitchX = srcW + 4;
        const int slotPitchY = srcH + 4;
        const int cols = std::max(1, (kAtlasDim - 4) / slotPitchX);
        const int col = slotIdx % cols;
        const int row = slotIdx / cols;
        outX = 2 + col * slotPitchX;
        outY = 2 + row * slotPitchY;
        if (outX + srcW > kAtlasDim || outY + srcH > kAtlasDim) {
            std::cerr << "[SolEngine] Card texture atlas overflow at slot " << slotIdx << "!\n";
            return false;
        }
        return true;
    };

    auto setSlotUvs = [&](int slotX, int slotY, int srcW, int srcH, CardAtlasSlot& outSlot) {
        const float inset = pixelArtDeck_ ? 0.001f : 0.5f;
        outSlot.u0 = (static_cast<float>(slotX) + inset) / static_cast<float>(kAtlasDim);
        outSlot.v0 = (static_cast<float>(slotY) + inset) / static_cast<float>(kAtlasDim);
        outSlot.u1 = (static_cast<float>(slotX + srcW) - inset) / static_cast<float>(kAtlasDim);
        outSlot.v1 = (static_cast<float>(slotY + srcH) - inset) / static_cast<float>(kAtlasDim);
        outSlot.width = srcW;
        outSlot.height = srcH;
    };

    // Determine native card slot dimensions from baseTextures_ or textures_
    int refW = (baseTextures_[0].width > 0) ? baseTextures_[0].width : textures_[0].width;
    int refH = (baseTextures_[0].height > 0) ? baseTextures_[0].height : textures_[0].height;
    if (refW <= 0) refW = cardW_;
    if (refH <= 0) refH = cardH_;

    // Check if full-resolution fits in the 4096 atlas; otherwise fall back to mip1
    bool preferNative = true;
    if (refW > 0 && refH > 0) {
        int testPitchX = refW + 4;
        int testPitchY = refH + 4;
        int testCols = std::max(1, (kAtlasDim - 4) / testPitchX);
        int maxRow = static_cast<int>(kTotalTextures - 1) / testCols;
        if (2 + maxRow * testPitchY + refH > kAtlasDim) {
            preferNative = false;
        }
    }

    // GPU-accelerated Card Pipeline (GPU card back baking + GPU conditioning pass)
    if (useGpuPipeline && preferNative && refW > 0 && refH > 0) {
        using BakeSlot = eatsbits::ui::IBatchRenderBackend::CardAtlasBakeSlot;

        auto bakeCardBacksToBaseAtlas = [&](std::vector<BakeSlot>& outCondSlots) {
            const std::string slug = currentDeckSlug();
            const auto* backDesc = CardBackRegistry::instance().findBack(activeCardBackId_, slug);

            // Custom Studio GPU path: bake background theme shader on GPU + composite transparent ornament overlay
            std::string customBgWgsl;
            std::array<float, 4> customBgU{};
            std::array<float, 3> customBgBase{};
            bool canGpuBakeCustomStudio = false;
            std::vector<uint8_t> customOverlayRgba;
            if (activeCardBackId_ == "custom_studio") {
                if (ProceduralBackgroundSystem::instance().resolveThemeGpuShader(
                        customCardBackConfig_.backgroundThemeId,
                        customCardBackConfig_.backgroundOptionId,
                        customBgWgsl, customBgU, customBgBase, nullptr)) {
                    canGpuBakeCustomStudio = CardBackRegistry::bakeCustomStudioOverlay(
                        customCardBackConfig_, refW, refH, customOverlayRgba
                    );
                }
            }

            std::string backWgsl;
            const bool canGpuBakeBack = !canGpuBakeCustomStudio && (backDesc != nullptr) && resolveCardBackWgsl(*backDesc, backWgsl);
            activeBackAnimated_ = canGpuBakeBack && backDesc->supportsAnimation;
            const float bakeTimeOverride = (animateCardBacks_ && activeBackAnimated_) ? -1.0f : 0.0f;

            for (size_t v = 0; v < kCardBackVariants; ++v) {
                const size_t idx = kCardBackIndex + v;
                int slotX = 0, slotY = 0;
                if (!computeSlotRect(static_cast<int>(idx), refW, refH, slotX, slotY)) continue;

                bool baked = false;
                if (canGpuBakeCustomStudio) {
                    if (renderer.bakeRgbaAtlasShader(
                            customBgWgsl, slotX, slotY, refW, refH,
                            customBgU[0], customBgU[1], customBgU[2], customBgU[3],
                            customBgBase[0], customBgBase[1], customBgBase[2],
                            static_cast<float>(customCardBackConfig_.seed), true,
                            0.0f)) {
                        baked = renderer.compositeRgbaOntoCardBaseAtlas(
                            slotX, slotY, refW, refH, customOverlayRgba.data(),
                            static_cast<int>(customCardBackConfig_.blendMode),
                            customCardBackConfig_.fillStyle == CustomBackFillStyle::Framed
                        );
                    }
                } else if (canGpuBakeBack) {
                    baked = renderer.bakeRgbaAtlasShader(
                        backWgsl, slotX, slotY, refW, refH,
                        backDesc->gpuUniforms[0], backDesc->gpuUniforms[1],
                        backDesc->gpuUniforms[2], backDesc->gpuUniforms[3],
                        0.98f, 0.968f, 0.942f,
                        static_cast<float>(lowPolySeed_), true,
                        bakeTimeOverride
                    );
                }
                if (!baked) {
                    const CardTexture& src = !baseTextures_[idx].rgba.empty() ? baseTextures_[idx] : baseTextures_[kCardBackIndex];
                    if (src.width > 0 && src.height > 0 && src.rgba.size() >= static_cast<size_t>(src.width) * src.height * 4) {
                        renderer.updateCardBaseAtlas(slotX, slotY, src.width, src.height, src.rgba.data(), src.width, src.height);
                        baked = true;
                    }
                }
                if (baked) {
                    setSlotUvs(slotX, slotY, refW, refH, atlasSlots_[idx]);
                    outCondSlots.push_back({ slotX, slotY, refW, refH, static_cast<int>(idx) });
                }
            }
        };

        auto applyGpuSlotsConditioningAndStyle = [&](const std::vector<BakeSlot>& slots,
                                                     CardWearLevel wear, CardStock stock, CardColorMode cMode,
                                                     const std::string& styleId, const std::string& styleOpt) {
            if (slots.empty()) return;
            const bool hasStyle = (!styleId.empty() && styleId != "none");
            const PostFxDef* styleDef = hasStyle ? PostFxSystem::instance().getCardStyleById(styleId) : nullptr;
            if (!styleDef || styleDef->wgslSource.empty()) {
                renderer.applyGpuCardConditioningBatch(
                    slots, static_cast<int>(wear), static_cast<int>(stock), static_cast<int>(cMode), false
                );
                return;
            }
            float u[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            float p1 = 0.0f, p2 = 0.0f;
            PostFxSystem::instance().resolveCardStyleParams(styleId, styleOpt, u, p1, p2);
            const bool needsCond = (wear != CardWearLevel::Pristine || stock != CardStock::None || cMode != CardColorMode::None);
            if (!needsCond) {
                renderer.applyGpuCardStyleBatch(
                    slots, styleDef->id, styleDef->wgslSource, u[0], u[1], u[2], u[3], p1, p2, 1.0f, false
                );
            } else {
                renderer.applyGpuCardConditioningBatch(
                    slots, static_cast<int>(wear), static_cast<int>(stock), static_cast<int>(cMode), true
                );
                renderer.applyGpuCardStyleBatch(
                    slots, styleDef->id, styleDef->wgslSource, u[0], u[1], u[2], u[3], p1, p2, 1.0f, true
                );
            }
        };

        // Fast path: atlas already exists and only card back, conditioning, or preview changed
        if (hasGpuAtlas_ && !atlasDirty_) {
            std::vector<BakeSlot> condSlots;
            if (atlasConditioningDirty_) {
                if (atlasCardBackDirty_) {
                    std::vector<BakeSlot> tmp;
                    bakeCardBacksToBaseAtlas(tmp);
                    atlasCardBackDirty_ = false;
                }
                condSlots.reserve(kTotalTextures);
                for (size_t i = 0; i < kTotalTextures; ++i) {
                    int sx = 0, sy = 0;
                    if (computeSlotRect(static_cast<int>(i), refW, refH, sx, sy)) {
                        condSlots.push_back({ sx, sy, refW, refH, static_cast<int>(i) });
                    }
                }
                applyGpuSlotsConditioningAndStyle(
                    condSlots, wearLevel_, cardStock_, colorMode_, cardStyleId_, cardStyleOption_
                );
                atlasConditioningDirty_ = false;
            } else if (atlasCardBackDirty_) {
                bakeCardBacksToBaseAtlas(condSlots);
                if (!condSlots.empty()) {
                    applyGpuSlotsConditioningAndStyle(
                        condSlots, wearLevel_, cardStock_, colorMode_, cardStyleId_, cardStyleOption_
                    );
                }
                atlasCardBackDirty_ = false;
            }
            if (atlasPreviewDirty_) {
                const CardTexture* previewSrc = (previewFaceTexture_.width > 0 && !previewFaceTexture_.rgba.empty())
                    ? &previewFaceTexture_
                    : &baseTextures_[cardIndex(Suit::Spades, Rank::Queen)];
                int sx = 0, sy = 0;
                if (previewSrc && previewSrc->width > 0 && !previewSrc->rgba.empty() &&
                    computeSlotRect(static_cast<int>(kTotalTextures), previewSrc->width, previewSrc->height, sx, sy)) {
                    renderer.updateCardBaseAtlas(sx, sy, previewSrc->width, previewSrc->height,
                                                 previewSrc->rgba.data(), previewSrc->width, previewSrc->height);
                    setSlotUvs(sx, sy, previewSrc->width, previewSrc->height, previewFaceAtlasSlot_);
                    std::vector<BakeSlot> pSlots = {{ sx, sy, previewSrc->width, previewSrc->height,
                                                      static_cast<int>(cardIndex(Suit::Spades, Rank::Queen)) }};
                    applyGpuSlotsConditioningAndStyle(
                        pSlots,
                        previewWear_ < CardWearLevel::Count ? previewWear_ : wearLevel_,
                        previewStock_ < CardStock::Count ? previewStock_ : cardStock_,
                        previewColorMode_ < CardColorMode::Count ? previewColorMode_ : colorMode_,
                        previewStyleId_,
                        previewStyleOption_
                    );
                }
                atlasPreviewDirty_ = false;
            }
            return true;
        }

        // Full GPU atlas build: bake GPU vector mesh (if EMSH) or upload unconditioned base faces,
        // GPU-bake card backs, then run 1-pass GPU conditioning
        std::vector<BakeSlot> allSlots;
        allSlots.reserve(kTotalTextures + 1);

        bool bakedFacesFromMesh = false;
        if (activeGpuVectorMesh_ && !activeGpuVectorMesh_->empty() && activeGpuVectorMesh_->cells.size() >= 52) {
            using MeshCell = eatsbits::ui::IBatchRenderBackend::VectorMeshBakeCell;
            std::vector<MeshCell> meshCells;
            meshCells.reserve(kCardBackIndex);
            for (int s = 0; s < 4; ++s) {
                Suit suit = static_cast<Suit>(s);
                for (int r = 1; r <= 13; ++r) {
                    Rank rank = static_cast<Rank>(r);
                    const size_t cellIdx = svgCellIndexForCard(suit, rank);
                    const size_t slotIdx = cardIndex(suit, rank);
                    if (cellIdx >= activeGpuVectorMesh_->cells.size()) continue;
                    int sx = 0, sy = 0;
                    if (!computeSlotRect(static_cast<int>(slotIdx), refW, refH, sx, sy)) continue;
                    const auto& mc = activeGpuVectorMesh_->cells[cellIdx];
                    meshCells.push_back({ mc.minX, mc.minY, mc.maxX, mc.maxY,
                                          mc.firstIndex, mc.indexCount, sx, sy, refW, refH });
                    setSlotUvs(sx, sy, refW, refH, atlasSlots_[slotIdx]);
                    allSlots.push_back({ sx, sy, refW, refH, static_cast<int>(slotIdx) });
                }
            }
            for (int j = 0; j < 2; ++j) {
                const size_t cellIdx = 52 + static_cast<size_t>(j);
                const size_t slotIdx = (j == 0) ? kJokerBlackIndex : kJokerRedIndex;
                if (cellIdx >= activeGpuVectorMesh_->cells.size()) continue;
                int sx = 0, sy = 0;
                if (!computeSlotRect(static_cast<int>(slotIdx), refW, refH, sx, sy)) continue;
                const auto& mc = activeGpuVectorMesh_->cells[cellIdx];
                meshCells.push_back({ mc.minX, mc.minY, mc.maxX, mc.maxY,
                                      mc.firstIndex, mc.indexCount, sx, sy, refW, refH });
                setSlotUvs(sx, sy, refW, refH, atlasSlots_[slotIdx]);
                allSlots.push_back({ sx, sy, refW, refH, static_cast<int>(slotIdx) });
            }
            if (!meshCells.empty()) {
                bakedFacesFromMesh = renderer.bakeVectorMeshToCardBaseAtlas(
                    activeGpuVectorMesh_->vertices.data(),
                    activeGpuVectorMesh_->vertices.size(),
                    activeGpuVectorMesh_->indices.data(),
                    activeGpuVectorMesh_->indices.size(),
                    meshCells
                );
                if (!bakedFacesFromMesh) {
                    allSlots.clear();
                } else {
                    std::cout << "[SolEngine] Baked " << meshCells.size()
                              << " pre-tessellated EMSH vector cards on GPU (4x MSAA).\n";
                }
            }
        }

        if (!bakedFacesFromMesh) {
            for (size_t i = 0; i < kCardBackIndex; ++i) {
                const CardTexture& src = !baseTextures_[i].rgba.empty() ? baseTextures_[i] : textures_[i];
                if (src.width <= 0 || src.height <= 0 || src.rgba.size() < static_cast<size_t>(src.width) * src.height * 4) continue;
                int sx = 0, sy = 0;
                if (!computeSlotRect(static_cast<int>(i), src.width, src.height, sx, sy)) continue;
                renderer.updateCardBaseAtlas(sx, sy, src.width, src.height, src.rgba.data(), src.width, src.height);
                setSlotUvs(sx, sy, src.width, src.height, atlasSlots_[i]);
                allSlots.push_back({ sx, sy, src.width, src.height, static_cast<int>(i) });
            }
        }

        bakeCardBacksToBaseAtlas(allSlots);

        const CardTexture* previewSrc = (previewFaceTexture_.width > 0 && !previewFaceTexture_.rgba.empty())
            ? &previewFaceTexture_
            : &baseTextures_[cardIndex(Suit::Spades, Rank::Queen)];
        if (previewSrc && previewSrc->width > 0 && !previewSrc->rgba.empty()) {
            int sx = 0, sy = 0;
            if (computeSlotRect(static_cast<int>(kTotalTextures), previewSrc->width, previewSrc->height, sx, sy)) {
                renderer.updateCardBaseAtlas(sx, sy, previewSrc->width, previewSrc->height,
                                             previewSrc->rgba.data(), previewSrc->width, previewSrc->height);
                setSlotUvs(sx, sy, previewSrc->width, previewSrc->height, previewFaceAtlasSlot_);
                allSlots.push_back({ sx, sy, previewSrc->width, previewSrc->height,
                                     static_cast<int>(cardIndex(Suit::Spades, Rank::Queen)) });
            }
        }

        if (!allSlots.empty()) {
            applyGpuSlotsConditioningAndStyle(
                allSlots, wearLevel_, cardStock_, colorMode_, cardStyleId_, cardStyleOption_
            );
        }

        hasGpuAtlas_ = true;
        atlasDirty_ = false;
        atlasCardBackDirty_ = false;
        atlasPreviewDirty_ = false;
        atlasConditioningDirty_ = false;
        for (auto& tex : textures_) {
            std::vector<uint8_t>().swap(tex.rgba);
        }
        std::cout << "[SolEngine] GPU Card Pipeline atlas built (4096x4096 RGBA8, GPU-baked backs + 1-pass GPU conditioning, slot "
                  << refW << "x" << refH << ").\n";
        return true;
    }

    auto uploadSlot = [&](const CardTexture& tex, int slotIdx, CardAtlasSlot& outSlot, bool useMip1Fallback) -> bool {
        int srcW = 0;
        int srcH = 0;
        const uint8_t* rgbaPtr = nullptr;

        if (!useMip1Fallback && tex.rgba.size() >= static_cast<size_t>(tex.width) * tex.height * 4) {
            srcW = tex.width;
            srcH = tex.height;
            rgbaPtr = tex.rgba.data();
        } else if (useMip1Fallback && tex.mip1.size() >= static_cast<size_t>((tex.width / 2) * (tex.height / 2))) {
            srcW = tex.width / 2;
            srcH = tex.height / 2;
            const size_t pxCount = static_cast<size_t>(srcW) * srcH;
            swizzleScratch.resize(pxCount * 4);
            for (size_t p = 0; p < pxCount; ++p) {
                uint32_t c = tex.mip1[p];
                swizzleScratch[p * 4 + 0] = static_cast<uint8_t>((c >> 16) & 0xFF);
                swizzleScratch[p * 4 + 1] = static_cast<uint8_t>((c >> 8) & 0xFF);
                swizzleScratch[p * 4 + 2] = static_cast<uint8_t>(c & 0xFF);
                swizzleScratch[p * 4 + 3] = static_cast<uint8_t>((c >> 24) & 0xFF);
            }
            rgbaPtr = swizzleScratch.data();
        } else if (tex.rgba.size() >= static_cast<size_t>(tex.width) * tex.height * 4) {
            srcW = tex.width;
            srcH = tex.height;
            rgbaPtr = tex.rgba.data();
        } else if (tex.argb32.size() >= static_cast<size_t>(tex.width) * tex.height) {
            srcW = tex.width;
            srcH = tex.height;
            const size_t pxCount = static_cast<size_t>(srcW) * srcH;
            swizzleScratch.resize(pxCount * 4);
            for (size_t p = 0; p < pxCount; ++p) {
                uint32_t c = tex.argb32[p];
                swizzleScratch[p * 4 + 0] = static_cast<uint8_t>((c >> 16) & 0xFF);
                swizzleScratch[p * 4 + 1] = static_cast<uint8_t>((c >> 8) & 0xFF);
                swizzleScratch[p * 4 + 2] = static_cast<uint8_t>(c & 0xFF);
                swizzleScratch[p * 4 + 3] = static_cast<uint8_t>((c >> 24) & 0xFF);
            }
            rgbaPtr = swizzleScratch.data();
        } else {
            return false;
        }

        const int slotPitchX = srcW + 4;
        const int slotPitchY = srcH + 4;
        const int cols = std::max(1, (kAtlasDim - 4) / slotPitchX);
        const int col = slotIdx % cols;
        const int row = slotIdx / cols;

        const int slotX = 2 + col * slotPitchX;
        const int slotY = 2 + row * slotPitchY;

        if (slotX + srcW > kAtlasDim || slotY + srcH > kAtlasDim) {
            std::cerr << "[SolEngine] Card texture atlas overflow at slot " << slotIdx << "!\n";
            return false;
        }

        renderer.updateRgbaTexture(slotX, slotY, srcW, srcH, rgbaPtr, srcW, srcH);

        const float inset = pixelArtDeck_ ? 0.001f : 0.5f;
        outSlot.u0 = (static_cast<float>(slotX) + inset) / static_cast<float>(kAtlasDim);
        outSlot.v0 = (static_cast<float>(slotY) + inset) / static_cast<float>(kAtlasDim);
        outSlot.u1 = (static_cast<float>(slotX + srcW) - inset) / static_cast<float>(kAtlasDim);
        outSlot.v1 = (static_cast<float>(slotY + srcH) - inset) / static_cast<float>(kAtlasDim);
        outSlot.width = srcW;
        outSlot.height = srcH;
        return true;
    };

    // Re-check if full-resolution fits in the 4096 atlas for legacy CPU-upload fallback
    if (textures_[0].width > 0 && textures_[0].height > 0) {
        int testPitchX = textures_[0].width + 4;
        int testPitchY = textures_[0].height + 4;
        int testCols = std::max(1, (kAtlasDim - 4) / testPitchX);
        int maxRow = static_cast<int>(kTotalTextures - 1) / testCols;
        if (2 + maxRow * testPitchY + textures_[0].height > kAtlasDim) {
            preferNative = false;
        }
    }

    int reportedW = 0;
    int reportedH = 0;

    // Fast path: if the GPU atlas already exists and only the card backs or preview slot changed,
    // upload just those modified slots instead of re-uploading all 60+ card textures.
    if (hasGpuAtlas_ && !atlasDirty_) {
        if (atlasCardBackDirty_) {
            for (size_t v = 0; v < kCardBackVariants; ++v) {
                const size_t idx = kCardBackIndex + v;
                uploadSlot(textures_[idx], static_cast<int>(idx), atlasSlots_[idx], !preferNative);
            }
            atlasCardBackDirty_ = false;
        }
        if (atlasPreviewDirty_) {
            const CardTexture* previewSrc = (previewFaceTexture_.width > 0 && (!previewFaceTexture_.rgba.empty() || !previewFaceTexture_.argb32.empty()))
                ? &previewFaceTexture_
                : &textures_[cardIndex(Suit::Spades, Rank::Queen)];
            if (previewSrc && previewSrc->width > 0) {
                uploadSlot(*previewSrc, static_cast<int>(kTotalTextures), previewFaceAtlasSlot_, !preferNative);
            }
            atlasPreviewDirty_ = false;
        }
        return true;
    }

    for (size_t i = 0; i < kTotalTextures; ++i) {
        if (uploadSlot(textures_[i], static_cast<int>(i), atlasSlots_[i], !preferNative)) {
            reportedW = atlasSlots_[i].width;
            reportedH = atlasSlots_[i].height;
        }
    }

    // Dedicated Slot 53: Preview Sample Card Face (e.g. Queen of Spades for previewing uncommitted deck theme)
    const CardTexture* previewSrc = (previewFaceTexture_.width > 0 && (!previewFaceTexture_.rgba.empty() || !previewFaceTexture_.argb32.empty()))
        ? &previewFaceTexture_
        : &textures_[cardIndex(Suit::Spades, Rank::Queen)];
    if (previewSrc && previewSrc->width > 0) {
        uploadSlot(*previewSrc, static_cast<int>(kTotalTextures), previewFaceAtlasSlot_, !preferNative);
    }

    hasGpuAtlas_ = true;
    atlasDirty_ = false;
    atlasCardBackDirty_ = false;
    atlasPreviewDirty_ = false;
    // Release conditioned CPU RGBA buffers now that they are uploaded to the GPU atlas
    // (baseTextures_ is retained for re-conditioning, and argb32/mips remain for CPU fallback)
    for (auto& tex : textures_) {
        std::vector<uint8_t>().swap(tex.rgba);
    }
    std::cout << "[SolEngine] Card texture GPU atlas built successfully (4096x4096 RGBA8, 53 cards, slot size "
              << reportedW << "x" << reportedH << ").\n";
    return true;
}

const CardAtlasSlot& CardTextureCache::getAtlasSlot(Suit s, Rank r) const noexcept {
    size_t idx = cardIndex(s, r);
    return atlasSlots_[idx];
}

const CardAtlasSlot& CardTextureCache::getJokerAtlasSlot(bool red) const noexcept {
    return atlasSlots_[red ? kJokerRedIndex : kJokerBlackIndex];
}

const CardAtlasSlot& CardTextureCache::getBackAtlasSlot(uint8_t cardId) const noexcept {
    if (animateCardBacks_ && activeBackAnimated_) {
        return atlasSlots_[kCardBackIndex];
    }
    const size_t v = static_cast<size_t>(cardId) % kCardBackVariants;
    const CardAtlasSlot& slot = atlasSlots_[kCardBackIndex + v];
    if (slot.width > 0 && slot.height > 0) {
        return slot;
    }
    return atlasSlots_[kCardBackIndex];
}

void CardTextureCache::updateAnimatedCardBack(eatsbits::ui::BatchRenderer2D& renderer, float timeSeconds) {
    if (!animateCardBacks_ || !activeBackAnimated_ || !hasGpuAtlas_ || !gpuCardPipelineActive_ || !isLoaded_) {
        return;
    }
    if (!renderer.supportsGpuCardBake()) return;

    // Avoid redundant re-bakes if time hasn't meaningfully advanced
    if (lastAnimatedBackTime_ >= 0.0f && std::abs(timeSeconds - lastAnimatedBackTime_) < 0.008f) {
        return;
    }

    const std::string slug = currentDeckSlug();
    const auto* backDesc = CardBackRegistry::instance().findBack(activeCardBackId_, slug);
    if (!backDesc || !backDesc->supportsAnimation || backDesc->gpuShaderSource.empty()) {
        activeBackAnimated_ = false;
        return;
    }

    std::string backWgsl;
    if (!resolveCardBackWgsl(*backDesc, backWgsl)) {
        activeBackAnimated_ = false;
        return;
    }

    constexpr int kAtlasDim = 4096;
    const CardAtlasSlot& slot = atlasSlots_[kCardBackIndex];
    if (slot.width <= 0 || slot.height <= 0) return;

    const int refW = slot.width;
    const int refH = slot.height;
    const int slotPitchX = refW + 4;
    const int slotPitchY = refH + 4;
    const int cols = std::max(1, (kAtlasDim - 4) / slotPitchX);
    const int col = static_cast<int>(kCardBackIndex) % cols;
    const int row = static_cast<int>(kCardBackIndex) / cols;
    const int slotX = 2 + col * slotPitchX;
    const int slotY = 2 + row * slotPitchY;
    if (slotX + refW > kAtlasDim || slotY + refH > kAtlasDim) return;

    const bool baked = renderer.bakeRgbaAtlasShader(
        backWgsl, slotX, slotY, refW, refH,
        backDesc->gpuUniforms[0], backDesc->gpuUniforms[1],
        backDesc->gpuUniforms[2], backDesc->gpuUniforms[3],
        0.98f, 0.968f, 0.942f,
        static_cast<float>(lowPolySeed_), true,
        timeSeconds
    );
    if (!baked) return;

    using BakeSlot = eatsbits::ui::IBatchRenderBackend::CardAtlasBakeSlot;
    std::vector<BakeSlot> slots = {{ slotX, slotY, refW, refH, static_cast<int>(kCardBackIndex) }};

    const bool hasStyle = (!cardStyleId_.empty() && cardStyleId_ != "none");
    const PostFxDef* styleDef = hasStyle ? PostFxSystem::instance().getCardStyleById(cardStyleId_) : nullptr;
    if (!styleDef || styleDef->wgslSource.empty()) {
        renderer.applyGpuCardConditioningBatch(
            slots, static_cast<int>(wearLevel_), static_cast<int>(cardStock_), static_cast<int>(colorMode_), false
        );
    } else {
        float u[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        float p1 = 0.0f, p2 = 0.0f;
        PostFxSystem::instance().resolveCardStyleParams(cardStyleId_, cardStyleOption_, u, p1, p2);
        const bool needsCond = (wearLevel_ != CardWearLevel::Pristine || cardStock_ != CardStock::None || colorMode_ != CardColorMode::None);
        if (!needsCond) {
            renderer.applyGpuCardStyleBatch(
                slots, styleDef->id, styleDef->wgslSource, u[0], u[1], u[2], u[3], p1, p2, 1.0f, false,
                (animateCardStyles_ && styleDef->supportsAnimation) ? timeSeconds : 0.0f
            );
        } else {
            renderer.applyGpuCardConditioningBatch(
                slots, static_cast<int>(wearLevel_), static_cast<int>(cardStock_), static_cast<int>(colorMode_), true
            );
            renderer.applyGpuCardStyleBatch(
                slots, styleDef->id, styleDef->wgslSource, u[0], u[1], u[2], u[3], p1, p2, 1.0f, true,
                (animateCardStyles_ && styleDef->supportsAnimation) ? timeSeconds : 0.0f
            );
        }
    }

    lastAnimatedBackTime_ = timeSeconds;
}

void CardTextureCache::updateAnimatedCardStyle(eatsbits::ui::BatchRenderer2D& renderer,
                                               const std::vector<size_t>& visibleSlotIndices,
                                               bool includePreviewSlot,
                                               float timeSeconds) {
    if (!animateCardStyles_ || !hasGpuAtlas_ || !gpuCardPipelineActive_ || !isLoaded_) {
        return;
    }
    if (!renderer.supportsGpuCardBake()) return;

    // Throttle animated card-style re-bakes to ~35 Hz (smooth organic motion without saturating the GPU)
    if (lastAnimatedStyleTime_ >= 0.0f && std::abs(timeSeconds - lastAnimatedStyleTime_) < 0.028f) {
        return;
    }

    constexpr int kAtlasDim = 4096;
    const CardAtlasSlot& refSlot = atlasSlots_[0];
    if (refSlot.width <= 0 || refSlot.height <= 0) return;

    const int refW = refSlot.width;
    const int refH = refSlot.height;
    const int slotPitchX = refW + 4;
    const int slotPitchY = refH + 4;
    const int cols = std::max(1, (kAtlasDim - 4) / slotPitchX);

    auto computeRect = [&](int slotIdx, int& outX, int& outY) -> bool {
        const int col = slotIdx % cols;
        const int row = slotIdx / cols;
        outX = 2 + col * slotPitchX;
        outY = 2 + row * slotPitchY;
        return (outX + refW <= kAtlasDim && outY + refH <= kAtlasDim);
    };

    using BakeSlot = eatsbits::ui::IBatchRenderBackend::CardAtlasBakeSlot;
    bool updatedAny = false;
    bool previewMerged = false;

    const std::string& pStyleId = (!previewStyleId_.empty() && previewStyleId_ != "none") ? previewStyleId_ : cardStyleId_;
    const std::string& pStyleOpt = (!previewStyleId_.empty() && previewStyleId_ != "none") ? previewStyleOption_ : cardStyleOption_;
    const CardWearLevel effPreviewWear = (previewWear_ < CardWearLevel::Count) ? previewWear_ : wearLevel_;
    const CardStock effPreviewStock = (previewStock_ < CardStock::Count) ? previewStock_ : cardStock_;
    const CardColorMode effPreviewColor = (previewColorMode_ < CardColorMode::Count) ? previewColorMode_ : colorMode_;
    const bool previewNeedsCond = (effPreviewWear != CardWearLevel::Pristine || effPreviewStock != CardStock::None || effPreviewColor != CardColorMode::None);

    // 1. Time-sliced round-robin update of visible face-up board slots (constant flat GPU budget even with 52 cards face-up!)
    if (!visibleSlotIndices.empty() && cardStyleSupportsAnimation(cardStyleId_)) {
        const PostFxDef* styleDef = PostFxSystem::instance().getCardStyleById(cardStyleId_);
        if (styleDef && !styleDef->wgslSource.empty()) {
            std::array<bool, kTotalTextures> seen{};
            std::vector<BakeSlot> allVisible;
            allVisible.reserve(std::min<size_t>(visibleSlotIndices.size(), kTotalTextures));

            for (size_t idx : visibleSlotIndices) {
                if (idx >= kTotalTextures || seen[idx]) continue;
                seen[idx] = true;
                int sx = 0, sy = 0;
                if (computeRect(static_cast<int>(idx), sx, sy)) {
                    allVisible.push_back({ sx, sy, refW, refH, static_cast<int>(idx) });
                }
            }

            if (!allVisible.empty()) {
                constexpr size_t kMaxCardsPerFrame = 10u;
                std::vector<BakeSlot> slots;
                if (allVisible.size() <= kMaxCardsPerFrame) {
                    slots = std::move(allVisible);
                } else {
                    slots.reserve(kMaxCardsPerFrame + 1u);
                    const size_t total = allVisible.size();
                    const size_t start = animatedStyleCursor_ % total;
                    for (size_t i = 0; i < kMaxCardsPerFrame; ++i) {
                        slots.push_back(allVisible[(start + i) % total]);
                    }
                    animatedStyleCursor_ = (start + kMaxCardsPerFrame) % total;
                }

                const bool needsCond = (wearLevel_ != CardWearLevel::Pristine || cardStock_ != CardStock::None || colorMode_ != CardColorMode::None);
                // If Settings preview uses the exact same style, option, and scratch source, merge it into this single render pass!
                if (includePreviewSlot && previewFaceAtlasSlot_.width > 0 && previewFaceAtlasSlot_.height > 0 &&
                    pStyleId == cardStyleId_ && pStyleOpt == cardStyleOption_ && previewNeedsCond == needsCond) {
                    int psx = 0, psy = 0;
                    if (computeRect(static_cast<int>(kTotalTextures), psx, psy)) {
                        slots.push_back({ psx, psy, previewFaceAtlasSlot_.width, previewFaceAtlasSlot_.height,
                                          static_cast<int>(cardIndex(Suit::Spades, Rank::Queen)) });
                        previewMerged = true;
                    }
                }

                float u[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
                float p1 = 0.0f, p2 = 0.0f;
                PostFxSystem::instance().resolveCardStyleParams(cardStyleId_, cardStyleOption_, u, p1, p2);
                renderer.applyGpuCardStyleBatch(
                    slots, styleDef->id, styleDef->wgslSource,
                    u[0], u[1], u[2], u[3], p1, p2, 1.0f,
                    needsCond, timeSeconds
                );
                updatedAny = true;
            }
        }
    }

    // 2. Update the Settings Dialog preview card slot separately only if it wasn't merged above
    if (includePreviewSlot && !previewMerged && previewFaceAtlasSlot_.width > 0 && previewFaceAtlasSlot_.height > 0) {
        if (cardStyleSupportsAnimation(pStyleId)) {
            const PostFxDef* styleDef = PostFxSystem::instance().getCardStyleById(pStyleId);
            if (styleDef && !styleDef->wgslSource.empty()) {
                int sx = 0, sy = 0;
                const int pw = previewFaceAtlasSlot_.width;
                const int ph = previewFaceAtlasSlot_.height;
                if (computeRect(static_cast<int>(kTotalTextures), sx, sy)) {
                    std::vector<BakeSlot> pSlots = {{ sx, sy, pw, ph, static_cast<int>(cardIndex(Suit::Spades, Rank::Queen)) }};
                    float u[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
                    float p1 = 0.0f, p2 = 0.0f;
                    PostFxSystem::instance().resolveCardStyleParams(pStyleId, pStyleOpt, u, p1, p2);
                    renderer.applyGpuCardStyleBatch(
                        pSlots, styleDef->id, styleDef->wgslSource,
                        u[0], u[1], u[2], u[3], p1, p2, 1.0f,
                        previewNeedsCond, timeSeconds
                    );
                    updatedAny = true;
                }
            }
        }
    }

    if (updatedAny) {
        lastAnimatedStyleTime_ = timeSeconds;
    }
}

const CardAtlasSlot& CardTextureCache::getAtlasSlotByIndex(size_t index) const noexcept {
    return atlasSlots_[std::min(index, kTotalTextures - 1)];
}

void CardTextureCache::setLowPolySeed(uint32_t seed) {
    const uint32_t normalized = (seed == 0 ? 1u : seed);
    if (normalized == lowPolySeed_) return;
    lowPolySeed_ = normalized;
    sampleCardCache_.erase(DeckThemeId::SolPolyWhite);
    sampleCardCache_.erase(DeckThemeId::SolPolyDark);
    sampleCardCache_.erase(DeckThemeId::ScoundrelLowPoly);
    sampleCardCache_.erase(DeckThemeId::MemoryLowPoly);
    sampleCardCache_.erase(DeckThemeId::SolPolyMobile);
    sampleCardCache_.erase(DeckThemeId::SolPolyJumbo);
    sampleDeckCardCache_.erase("solpoly");
    sampleDeckCardCache_.erase("solpoly_obsidian");
    sampleDeckCardCache_.erase("solpoly_dark");
    sampleDeckCardCache_.erase("solpoly_scoundrel");
    sampleDeckCardCache_.erase("scoundrel_lowpoly");
    sampleDeckCardCache_.erase("solpoly_memory");
    sampleDeckCardCache_.erase("memory_lowpoly");
    sampleDeckCardCache_.erase("solpoly_mobile");
    sampleDeckCardCache_.erase("solpoly_jumbo");
    // Re-bake active card back immediately so seed-randomized low-poly backs update live
    if (isLoaded_) {
        setActiveCardBack(activeCardBackId_, true);
    }
}

void CardTextureCache::updatePreviewCard(DeckThemeId theme, CardWearLevel wear, CardStock stock, CardColorMode colorMode) {
    if (previewFaceTexture_.width > 0 &&
        previewDeckTheme_ == theme &&
        previewWear_ == wear &&
        previewStock_ == stock &&
        previewColorMode_ == colorMode &&
        previewLowPolySeed_ == lowPolySeed_) {
        return;
    }
    previewDeckTheme_ = theme;
    previewWear_ = wear;
    previewStock_ = stock;
    previewColorMode_ = colorMode;
    previewLowPolySeed_ = lowPolySeed_;
    size_t qIdx = cardIndex(Suit::Spades, Rank::Queen);

    const CardTexture* pristineSrc = nullptr;
    if (theme == currentTheme_) {
        if (!baseTextures_[qIdx].rgba.empty()) {
            pristineSrc = &baseTextures_[qIdx];
        } else if (!textures_[qIdx].rgba.empty()) {
            pristineSrc = &textures_[qIdx];
        }
    } else {
        auto it = sampleCardCache_.find(theme);
        if (it != sampleCardCache_.end()) {
            pristineSrc = &it->second;
        } else {
            std::array<CardTexture, kTotalTextures> tempBase;
            if (loadBaseDeckTheme(theme, cardW_, cardH_, tempBase, nullptr)) {
                sampleCardCache_[theme] = std::move(tempBase[qIdx]);
                pristineSrc = &sampleCardCache_[theme];
            }
        }
    }

    if (!pristineSrc || pristineSrc->rgba.empty()) {
        return;
    }

    WearParams wp = getWearParams(wear, stock);
    conditionSingleCard(*pristineSrc, previewFaceTexture_, qIdx, wear, stock, wp, colorMode);
    syncArgb32AndMipsSingle(previewFaceTexture_);

    if (hasGpuAtlas_) {
        atlasPreviewDirty_ = true;
    }
}

void CardTextureCache::setPreviewDeckTheme(DeckThemeId theme) {
    updatePreviewCard(theme, wearLevel_, cardStock_, colorMode_);
}

const CardAtlasSlot& CardTextureCache::getPreviewFaceAtlasSlot() const noexcept {
    if (previewFaceAtlasSlot_.width > 0 && previewFaceTexture_.width > 0) {
        return previewFaceAtlasSlot_;
    }
    return getAtlasSlot(Suit::Spades, Rank::Queen);
}

const CardTexture* CardTextureCache::getPreviewFaceTexture() const noexcept {
    if (previewFaceTexture_.width > 0 && (!previewFaceTexture_.rgba.empty() || !previewFaceTexture_.argb32.empty())) {
        return &previewFaceTexture_;
    }
    return getCardTexture(Suit::Spades, Rank::Queen);
}

static std::string toLowerCopy(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

static std::string extractEatsMetaField(const std::string& header, const char* key) {
    // Match `key: "..."` or `key = "..."` in the first ~4KB of an .eats deck file
    const std::string k1 = std::string(key) + ":";
    const std::string k2 = std::string(key) + " =";
    size_t pos = header.find(k1);
    if (pos == std::string::npos) pos = header.find(k2);
    if (pos == std::string::npos) return "";
    size_t q1 = header.find('"', pos);
    if (q1 == std::string::npos) return "";
    size_t q2 = header.find('"', q1 + 1);
    if (q2 == std::string::npos) return "";
    return header.substr(q1 + 1, q2 - q1 - 1);
}

static bool extractEatsBoolMetaField(const std::string& header, const char* key) {
    const std::string k1 = std::string(key) + ":";
    const std::string k2 = std::string(key) + " =";
    size_t pos = header.find(k1);
    if (pos == std::string::npos) pos = header.find(k2);
    if (pos == std::string::npos) return false;
    pos += (header.compare(pos, k1.size(), k1) == 0) ? k1.size() : k2.size();
    while (pos < header.size() && (header[pos] == ' ' || header[pos] == '\t')) ++pos;
    return header.compare(pos, 4, "true") == 0;
}

static std::string canonicalizeDeckSlug(const std::string& slug) {
    std::string low = toLowerCopy(slug);
    if (low == "classic" || low == "solengine" || low == "solenshade" || low == "solengine_classic") {
        return "sol_classic";
    }
    if (low == "solpoly_classic" || low == "low_poly_war") {
        return "solpoly";
    }
    if (low == "solpoly_dark") {
        return "solpoly_obsidian";
    }
    if (low == "scoundrel_lowpoly") {
        return "solpoly_scoundrel";
    }
    if (low == "memory_lowpoly") {
        return "solpoly_memory";
    }
    return low;
}

static DeckThemeId mapDeckSlugToLegacyId(const std::string& id) {
    std::string low = canonicalizeDeckSlug(id);
    if (low == "sol_classic") return DeckThemeId::ClassicVector;
    if (low == "anime") return DeckThemeId::Anime;
    if (low == "cyberpunk") return DeckThemeId::Cyberpunk;
    if (low == "baroque_arches" || low == "baroque_noir" || low == "baroque") return DeckThemeId::BaroqueNoir;
    if (low == "baroque_light" || low == "baroque_alabaster") return DeckThemeId::BaroqueLight;
    if (low == "baroque_dark") return DeckThemeId::BaroqueDark;
    if (low == "baroque_cell_shaded" || low == "imperial_baroque") return DeckThemeId::BaroqueCellShaded;
    if (low == "shader_stained_glass") return DeckThemeId::StainedGlass;
    if (low == "shader_holo_synthwave") return DeckThemeId::PolychromeCrt;
    if (low == "shader_watercolor_sketch") return DeckThemeId::WatercolorSketch;
    if (low == "solpoly") return DeckThemeId::SolPolyWhite;
    if (low == "solpoly_obsidian") return DeckThemeId::SolPolyDark;
    if (low == "solpoly_scoundrel") return DeckThemeId::ScoundrelLowPoly;
    if (low == "solpoly_memory") return DeckThemeId::MemoryLowPoly;
    if (low == "solpoly_mobile") return DeckThemeId::SolPolyMobile;
    if (low == "solpoly_jumbo") return DeckThemeId::SolPolyJumbo;
    return DeckThemeId::Custom;
}

static int deckSortPriority(const std::string& id) {
    if (id == "sol_classic")          return 0;
    if (id == "sol_classic_obsidian") return 1;
    if (id == "solpoly")              return 2;
    if (id == "solpoly_obsidian")     return 3;
    if (id == "solpoly_jumbo")        return 4;
    if (id == "solpoly_mobile")       return 5;
    if (id == "solpoly_scoundrel")    return 6;
    if (id == "solpoly_memory")       return 7;
    if (id == "retro_pixel")          return 8;
    return 100;
}

void CardTextureCache::scanDecksFolder(const std::string& decksDir) {
    scannedDecks_.clear();
    scannedDecks_.push_back(DeckDef{ "sol_classic",       "Sol Classic",       "", DeckThemeId::ClassicVector });
    scannedDecks_.push_back(DeckDef{ "solpoly",           "SolPoly",           "", DeckThemeId::SolPolyWhite });
    scannedDecks_.push_back(DeckDef{ "solpoly_obsidian",  "SolPoly Obsidian",  "", DeckThemeId::SolPolyDark });
    scannedDecks_.push_back(DeckDef{ "solpoly_jumbo",     "SolPoly Jumbo",     "", DeckThemeId::SolPolyJumbo });
    scannedDecks_.push_back(DeckDef{ "solpoly_mobile",    "SolPoly Mobile",    "", DeckThemeId::SolPolyMobile });
    scannedDecks_.push_back(DeckDef{ "solpoly_scoundrel", "SolPoly Scoundrel", "", DeckThemeId::ScoundrelLowPoly });
    scannedDecks_.push_back(DeckDef{ "solpoly_memory",    "SolPoly Memory",    "", DeckThemeId::MemoryLowPoly });

    std::error_code ec;
    const std::string searchPaths[] = {
        decksDir,
        "/" + decksDir,
        "../" + decksDir,
        "../../" + decksDir,
        "../../../" + decksDir,
        "assets/" + decksDir,
        "../assets/" + decksDir,
        "./" + decksDir
    };

    std::string targetDir;
    for (const auto& sp : searchPaths) {
        if (std::filesystem::exists(sp, ec) && std::filesystem::is_directory(sp, ec)) {
            targetDir = sp;
            break;
        }
    }

    std::unordered_map<std::string, size_t> idToIndex;
    for (size_t i = 0; i < scannedDecks_.size(); ++i) {
        idToIndex[scannedDecks_[i].id] = i;
    }
    idToIndex["solengine"] = 0;
    idToIndex["solenshade"] = 0;
    idToIndex["classic"] = 0;

    if (!targetDir.empty()) {
        std::vector<DeckDef> discovered;
        for (const auto& entry : std::filesystem::directory_iterator(targetDir, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            std::string ext = toLowerCopy(entry.path().extension().string());
            if (ext != ".eats") continue;

            std::string filePath = entry.path().string();
            std::string stem = entry.path().stem().string();
            if (toLowerCopy(stem) == "custom") continue;

            std::string header;
            std::ifstream f(filePath, std::ios::binary);
            if (f.is_open()) {
                header.resize(4096, '\0');
                f.read(&header[0], 4096);
                header.resize(static_cast<size_t>(f.gcount()));
            }

            std::string id = extractEatsMetaField(header, "id");
            if (id.empty()) id = toLowerCopy(stem);
            std::string name = extractEatsMetaField(header, "name");
            if (name.empty()) name = stem;

            DeckDef def;
            def.id = canonicalizeDeckSlug(id);
            def.name = name;
            def.filePath = filePath;
            def.legacyId = mapDeckSlugToLegacyId(def.id);
            def.supportsSeed = extractEatsBoolMetaField(header, "seeded") ||
                               extractEatsBoolMetaField(header, "supports_seed");
            def.pixelArt = extractEatsBoolMetaField(header, "pixel_art");
            def.responsivePixelArt = extractEatsBoolMetaField(header, "responsive") ||
                                     (header.find("tiers") != std::string::npos);
            discovered.push_back(std::move(def));
        }

        for (auto& d : discovered) {
            if (idToIndex.find(d.id) == idToIndex.end()) {
                idToIndex[d.id] = scannedDecks_.size();
                scannedDecks_.push_back(std::move(d));
            }
        }
    }

    std::stable_sort(scannedDecks_.begin(), scannedDecks_.end(), [](const DeckDef& a, const DeckDef& b) {
        const int pa = deckSortPriority(a.id);
        const int pb = deckSortPriority(b.id);
        if (pa != pb) return pa < pb;
        return toLowerCopy(a.name) < toLowerCopy(b.name);
    });

    decksScanned_ = true;
}

const std::vector<CardTextureCache::DeckDef>& CardTextureCache::availableDecks() {
    if (!decksScanned_) {
        scanDecksFolder("decks");
    }
    return scannedDecks_;
}

void CardTextureCache::registerDeck(const DeckDef& def) {
    if (def.id.empty()) return;
    if (!decksScanned_) {
        scanDecksFolder("decks");
    }
    for (auto& d : scannedDecks_) {
        if (d.id == def.id) {
            d = def;
            return;
        }
    }
    scannedDecks_.push_back(def);
}

void CardTextureCache::registerCustomDeck(const std::string& filePath, const std::string& displayName) {
    if (!filePath.empty()) {
        customDeckPath_ = filePath;
    }
    DeckDef def;
    def.id = "custom";
    def.name = displayName.empty() ? "CUSTOM" : displayName;
    def.filePath = customDeckPath_;
    def.legacyId = DeckThemeId::Custom;
    registerDeck(def);
}

size_t CardTextureCache::findDeckIndex(const std::string& slug, DeckThemeId legacyFallback) const {
    const auto& decks = scannedDecks_;
    std::string canon = canonicalizeDeckSlug(slug);
    if (!canon.empty()) {
        for (size_t i = 0; i < decks.size(); ++i) {
            if (decks[i].id == canon) return i;
        }
    }
    DeckThemeId effLegacy = legacyFallback;
    const uint8_t rawLegacy = static_cast<uint8_t>(effLegacy);
    if (rawLegacy == 16u || rawLegacy == 19u) {
        effLegacy = DeckThemeId::SolPolyWhite;
    } else if (effLegacy == DeckThemeId::SolEngineClassic) {
        effLegacy = DeckThemeId::ClassicVector;
    }
    for (size_t i = 0; i < decks.size(); ++i) {
        if (decks[i].legacyId == effLegacy) return i;
    }
    return 0;
}

const CardTextureCache::DeckDef* CardTextureCache::getDeckDef(size_t index) const {
    if (index < scannedDecks_.size()) return &scannedDecks_[index];
    return nullptr;
}

bool CardTextureCache::loadDeckByDef(const DeckDef& def, int cardW, int cardH) {
    const std::string prevDeckId = currentDeckId_;
    const DeckThemeId prevTheme = currentTheme_;
    currentDeckId_ = def.id;
    currentTheme_ = def.legacyId;
    bool ok = false;
    if (!def.filePath.empty()) {
        std::string ext;
        size_t dot = def.filePath.rfind('.');
        if (dot != std::string::npos) {
            ext = toLowerCopy(def.filePath.substr(dot));
        }
        if (ext == ".png" || ext == ".jpg" || ext == ".jpeg") {
            ok = loadBitmapDeck(def.filePath, cardW, cardH);
        } else if (ext == ".svg") {
            ok = loadVectorDeck(def.filePath, cardW, cardH);
        } else {
            ok = loadEatsDeck(def.filePath, cardW, cardH);
        }
    } else if (def.id == "custom" && prevDeckId == "custom" && isLoaded_) {
        ok = true;
    } else {
        ok = loadDeckTheme(def.legacyId, cardW, cardH);
    }
    if (!ok) {
        currentDeckId_ = prevDeckId;
        currentTheme_ = prevTheme;
        return false;
    }
    currentDeckId_ = def.id;
    if (def.id == "custom") {
        currentTheme_ = DeckThemeId::Custom;
        if (!def.filePath.empty()) {
            customDeckPath_ = def.filePath;
        }
    } else if (def.legacyId != DeckThemeId::Custom) {
        currentTheme_ = def.legacyId;
    }
    return true;
}

bool CardTextureCache::loadStagedDeckByDef(
    StagingDeck& staging,
    const DeckDef& def,
    CardWearLevel wear,
    CardStock stock,
    int cardW,
    int cardH,
    const ProgressCallback& onProgress,
    CardColorMode colorMode
) {
    staging.deckId = def.id;
    if (!def.blobBase64.empty()) {
        std::vector<uint8_t> deckBytes = eatsbits::ui::base64Decode(def.blobBase64);
        if (!deckBytes.empty()) {
            if (def.cornerRadius >= 0.0f) staging.cornerRadius = def.cornerRadius;
            bool ok = loadStagedMemoryDeck(
                staging,
                deckBytes.data(),
                deckBytes.size(),
                def.format.empty() ? "evecz" : def.format,
                def.legacyId,
                def.id,
                wear,
                stock,
                cardW,
                cardH,
                onProgress,
                colorMode
            );
            if (ok && def.legacyId != DeckThemeId::Custom) {
                staging.theme = def.legacyId;
            }
            return ok;
        }
    }
    if (!def.filePath.empty()) {
        bool ok = loadStagedFileDeck(staging, def.filePath, wear, stock, cardW, cardH, onProgress, colorMode);
        if (ok && def.legacyId != DeckThemeId::Custom) {
            staging.theme = def.legacyId;
        }
        return ok;
    }
    if (def.id == "custom" && currentDeckId_ == "custom" && isLoaded_) {
        staging.theme = DeckThemeId::Custom;
        staging.customFilePath = customDeckPath_;
        staging.cardW = cardW_;
        staging.cardH = cardH_;
        staging.baseTextures = baseTextures_;
        staging.hasNewBase = false;
        return bakeStagedConditioning(staging, wear, stock, onProgress, colorMode);
    }
    return loadStagedDeckTheme(staging, def.legacyId, wear, stock, cardW, cardH, onProgress, colorMode);
}

void CardTextureCache::updatePreviewCardByDef(const DeckDef& def, CardWearLevel wear, CardStock stock, CardColorMode colorMode) {
    if (previewFaceTexture_.width > 0 &&
        previewDeckId_ == def.id &&
        previewDeckTheme_ == def.legacyId &&
        previewWear_ == wear &&
        previewStock_ == stock &&
        previewColorMode_ == colorMode &&
        previewLowPolySeed_ == lowPolySeed_) {
        return;
    }
    previewDeckTheme_ = def.legacyId;
    previewDeckId_ = def.id;
    previewWear_ = wear;
    previewStock_ = stock;
    previewColorMode_ = colorMode;
    previewLowPolySeed_ = lowPolySeed_;
    size_t qIdx = cardIndex(Suit::Spades, Rank::Queen);

    const CardTexture* pristineSrc = nullptr;
    const bool useCurrentLoadedBase = (def.id == currentDeckId_) &&
                                      (!def.supportsSeed || loadedLowPolySeed_ == lowPolySeed_);
    const std::string previewCacheKey = def.supportsSeed
        ? (def.id + "#" + std::to_string(lowPolySeed_))
        : def.id;
    if (useCurrentLoadedBase) {
        if (!baseTextures_[qIdx].rgba.empty()) {
            pristineSrc = &baseTextures_[qIdx];
        } else if (!textures_[qIdx].rgba.empty()) {
            pristineSrc = &textures_[qIdx];
        }
    } else if (!def.blobBase64.empty()) {
        auto it = sampleDeckCardCache_.find(previewCacheKey);
        if (it != sampleDeckCardCache_.end()) {
            pristineSrc = &it->second;
        } else {
            std::vector<uint8_t> deckBytes = eatsbits::ui::base64Decode(def.blobBase64);
            if (!deckBytes.empty()) {
                std::array<CardTexture, kTotalTextures> tempBase;
                if (loadBaseFromMemory(
                        deckBytes.data(),
                        deckBytes.size(),
                        def.format.empty() ? "evecz" : def.format,
                        cardW_,
                        cardH_,
                        def.legacyId,
                        def.id,
                        tempBase)) {
                    sampleDeckCardCache_[previewCacheKey] = std::move(tempBase[qIdx]);
                    pristineSrc = &sampleDeckCardCache_[previewCacheKey];
                }
            }
        }
    } else if (!def.filePath.empty()) {
        auto it = sampleDeckCardCache_.find(previewCacheKey);
        if (it != sampleDeckCardCache_.end()) {
            pristineSrc = &it->second;
        } else {
            std::array<CardTexture, kTotalTextures> tempBase;
            DeckThemeId dummyTheme = def.legacyId;
            float dummyRadius = -1.0f;
            int w = cardW_, h = cardH_;
            if (loadBaseFromEats(def.filePath, w, h, dummyTheme, dummyRadius, tempBase, nullptr, nullptr, static_cast<int>(qIdx))) {
                sampleDeckCardCache_[previewCacheKey] = std::move(tempBase[qIdx]);
                pristineSrc = &sampleDeckCardCache_[previewCacheKey];
            }
        }
    } else {
        previewWear_ = CardWearLevel::Count; // Allow updatePreviewCard to run
        updatePreviewCard(def.legacyId, wear, stock, colorMode);
        return;
    }

    if (!pristineSrc || pristineSrc->rgba.empty()) {
        return;
    }

    const CardWearLevel effPreviewWear = def.pixelArt ? CardWearLevel::Pristine : wear;
    const CardStock effPreviewStock = def.pixelArt ? CardStock::None : stock;
    WearParams wp = getWearParams(effPreviewWear, effPreviewStock);
    conditionSingleCard(*pristineSrc, previewFaceTexture_, qIdx, effPreviewWear, effPreviewStock, wp, colorMode);
    syncArgb32AndMipsSingle(previewFaceTexture_);

    if (hasGpuAtlas_) {
        atlasPreviewDirty_ = true;
    }
}

} // namespace solengine

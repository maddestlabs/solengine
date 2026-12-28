#include "solengine/card_canvas.hpp"
#include "solengine/card_texture_cache.hpp"
#include "solengine/classic_deck_symbols.hpp"
#include "solengine/classic_minimal_courts.hpp"
#include "solengine/vector_binary.hpp"
#include "eatstextures/field_ops.hpp"
#include "eatsbits/eatscript/evaluator.hpp"
#include "eatsbits/eatscript/vm.hpp"
#include "eatsbits/ui/glyph/terminus_aa_font.hpp"
#include "eatsbits/ui/blit_fonts.hpp"
#include "stb_image.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <list>
#include <memory>
#include <mutex>
#include <sstream>
#include <unordered_map>
#include <vector>

namespace solengine {

namespace {

constexpr float kPi = 3.14159265358979323846f;

std::string formatColorHex(uint32_t c) {
    uint8_t a = static_cast<uint8_t>((c >> 24) & 0xFF);
    uint8_t r = static_cast<uint8_t>((c >> 16) & 0xFF);
    uint8_t g = static_cast<uint8_t>((c >> 8) & 0xFF);
    uint8_t b = static_cast<uint8_t>(c & 0xFF);
    char buf[32];
    if (a == 255) {
        std::snprintf(buf, sizeof(buf), "#%02x%02x%02x", r, g, b);
    } else {
        std::snprintf(buf, sizeof(buf), "rgba(%d,%d,%d,%.3f)", r, g, b, static_cast<float>(a) / 255.0f);
    }
    return std::string(buf);
}

/**
 * Resolves and caches SVG/EVEC file contents per-thread to avoid repeated disk I/O across 52 cards.
 */
const std::string* getCachedVectorFileData(const std::filesystem::path& resolved) {
    constexpr size_t kMaxCachedFiles = 32;
    struct FileCacheState {
        std::list<std::string> lru;
        std::unordered_map<std::string, std::pair<std::string, std::list<std::string>::iterator>> map;
    };
    thread_local static FileCacheState sFileCache;

    std::string key = resolved.string();
    auto it = sFileCache.map.find(key);
    if (it != sFileCache.map.end()) {
        sFileCache.lru.splice(sFileCache.lru.begin(), sFileCache.lru, it->second.second);
        return &it->second.first;
    }

    std::ifstream ifs(resolved, std::ios::binary);
    if (!ifs) return nullptr;
    std::ostringstream ss;
    ss << ifs.rdbuf();
    std::string contents = ss.str();
    if (contents.empty()) return nullptr;

    if (sFileCache.map.size() >= kMaxCachedFiles && !sFileCache.lru.empty()) {
        const std::string& oldest = sFileCache.lru.back();
        sFileCache.map.erase(oldest);
        sFileCache.lru.pop_back();
    }

    sFileCache.lru.push_front(key);
    auto [insertedIt, _] = sFileCache.map.emplace(sFileCache.lru.front(), std::make_pair(std::move(contents), sFileCache.lru.begin()));
    return &insertedIt->second.first;
}

} // namespace

CardCanvas::CardCanvas(int width, int height)
    : width_(std::max(16, width)), height_(std::max(16, height)) {
    const size_t totalPixels = static_cast<size_t>(width_ * height_);
    rgba_.assign(totalPixels * 4, 0);
    reliefMask_.assign(totalPixels, 0.0f);
    reliefLobeMask_.assign(totalPixels, 0.0f);
    reliefDetail_.assign(totalPixels, 0.0f);
    reliefElevation_.assign(totalPixels, 0.0f);
    reliefBulge_.assign(totalPixels, 0.0f);
    reliefMaterial_.assign(totalPixels, 0);
}

CardCanvas::~CardCanvas() = default;

void CardCanvas::clear(uint32_t color) {
    uint8_t a = static_cast<uint8_t>((color >> 24) & 0xFF);
    uint8_t r = static_cast<uint8_t>((color >> 16) & 0xFF);
    uint8_t g = static_cast<uint8_t>((color >> 8) & 0xFF);
    uint8_t b = static_cast<uint8_t>(color & 0xFF);

    const size_t totalPixels = static_cast<size_t>(width_ * height_);
    for (size_t i = 0; i < totalPixels; ++i) {
        rgba_[i * 4 + 0] = r;
        rgba_[i * 4 + 1] = g;
        rgba_[i * 4 + 2] = b;
        rgba_[i * 4 + 3] = a;
    }
    std::fill(reliefMask_.begin(), reliefMask_.end(), 0.0f);
    std::fill(reliefLobeMask_.begin(), reliefLobeMask_.end(), 0.0f);
    std::fill(reliefDetail_.begin(), reliefDetail_.end(), 0.0f);
    std::fill(reliefElevation_.begin(), reliefElevation_.end(), 0.0f);
    std::fill(reliefBulge_.begin(), reliefBulge_.end(), 0.0f);
    std::fill(reliefMaterial_.begin(), reliefMaterial_.end(), static_cast<uint8_t>(0));
    currentElevation_ = 0.75f;
    currentBulge_ = 1.0f;
    currentMaterial_ = 0;
}

void CardCanvas::setElevation(float zBase, float bulge) noexcept {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, zBase, bulge]() {
            setElevation(zBase, bulge);
        });
    }
    currentElevation_ = std::clamp(zBase, 0.0f, 2.5f);
    currentBulge_ = std::clamp(bulge, 0.0f, 3.0f);
}

void CardCanvas::setMaterial(const std::string& matName) noexcept {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, matName]() {
            setMaterial(matName);
        });
    }
    if (matName == "gem_cabochon" || matName == "cabochon_gem" || matName == "ruby_cabochon") {
        currentMaterial_ = 1;
    } else if (matName == "gem_faceted" || matName == "faceted_gem" || matName == "diamond_gem") {
        currentMaterial_ = 2;
    } else if (matName == "gold" || matName == "brass" || matName == "bronze") {
        currentMaterial_ = 3;
    } else if (matName == "onyx" || matName == "obsidian" || matName == "cloisonne_onyx") {
        currentMaterial_ = 4;
    } else {
        currentMaterial_ = 0;
    }
}

void CardCanvas::push() {
    stateStack_.push_back(state_);
}

void CardCanvas::pop() {
    if (!stateStack_.empty()) {
        state_ = stateStack_.back();
        stateStack_.pop_back();
    }
}

void CardCanvas::translate(float dx, float dy) {
    state_.tx += state_.a * dx + state_.c * dy;
    state_.ty += state_.b * dx + state_.d * dy;
}

void CardCanvas::rotate(float angleRad) {
    float cosA = std::cos(angleRad);
    float sinA = std::sin(angleRad);

    float a = state_.a * cosA + state_.c * sinA;
    float c = state_.a * (-sinA) + state_.c * cosA;
    float b = state_.b * cosA + state_.d * sinA;
    float d = state_.b * (-sinA) + state_.d * cosA;

    state_.a = a;
    state_.c = c;
    state_.b = b;
    state_.d = d;
}

void CardCanvas::rotateDegrees(float angleDeg) {
    rotate(angleDeg * (kPi / 180.0f));
}

void CardCanvas::scale(float sx, float sy) {
    state_.a *= sx;
    state_.b *= sx;
    state_.c *= sy;
    state_.d *= sy;
}

void CardCanvas::rotate180() {
    scale(-1.0f, -1.0f);
}

void CardCanvas::flipX() {
    scale(-1.0f, 1.0f);
}

void CardCanvas::flipY() {
    scale(1.0f, -1.0f);
}

void CardCanvas::setOpacity(float alpha) {
    state_.opacity = std::clamp(alpha, 0.0f, 1.0f);
}

void CardCanvas::setTint(uint32_t color) {
    state_.tint = color;
}

void CardCanvas::compositeBuffer(const uint8_t* srcRgba, int srcW, int srcH, float dstX, float dstY, float dstW, float dstH) {
    if (!srcRgba || srcW <= 0 || srcH <= 0 || dstW <= 0.0f || dstH <= 0.0f) return;

    const float globalAlpha = state_.opacity;
    bool hasTint = ((state_.tint >> 24) & 0xFF) > 0;
    float tintR = static_cast<float>((state_.tint >> 16) & 0xFF);
    float tintG = static_cast<float>((state_.tint >> 8) & 0xFF);
    float tintB = static_cast<float>(state_.tint & 0xFF);
    float tintA = static_cast<float>((state_.tint >> 24) & 0xFF) / 255.0f;

    const size_t totalCanvasPixels = static_cast<size_t>(width_ * height_);
    if (reliefMask_.size() < totalCanvasPixels) {
        reliefMask_.assign(totalCanvasPixels, 0.0f);
        reliefLobeMask_.assign(totalCanvasPixels, 0.0f);
        reliefDetail_.assign(totalCanvasPixels, 0.0f);
        reliefElevation_.assign(totalCanvasPixels, 0.0f);
        reliefBulge_.assign(totalCanvasPixels, 0.0f);
        reliefMaterial_.assign(totalCanvasPixels, 0);
    }

    // Measure internal luminance span of the primitive so dark shapes with internal
    // filigree or multi-tone baroque ornaments record accurate 3D creases and ridges.
    float minLum = 1.0f;
    float maxLum = 0.0f;
    float sumLum = 0.0f;
    size_t opaqueCount = 0;
    if (reliefRole_ == 1) {
        const size_t srcTotal = static_cast<size_t>(srcW * srcH);
        const size_t step = (srcTotal > 16384) ? 2 : 1;
        for (size_t i = 0; i < srcTotal; i += step) {
            uint8_t a = srcRgba[i * 4 + 3];
            if (a > 160) {
                float l = (0.299f * srcRgba[i * 4 + 0] + 0.587f * srcRgba[i * 4 + 1] + 0.114f * srcRgba[i * 4 + 2]) / 255.0f;
                minLum = std::min(minLum, l);
                maxLum = std::max(maxLum, l);
                sumLum += l;
                ++opaqueCount;
            }
        }
    }
    const float lumSpan = (opaqueCount > 0) ? (maxLum - minLum) : 0.0f;
    const float meanLum = (opaqueCount > 0) ? (sumLum / static_cast<float>(opaqueCount)) : 0.5f;

    auto updateReliefPixel = [&](size_t dstIdx, float sr, float sg, float sb, float sa) {
        if (reliefRole_ == 0) {
            return;
        }
        if (reliefRole_ == 2) {
            // Recessed medallion well: indent elevation to a sunken basin floor (z = 0.16)
            // so the surrounding high-elevation cartouche casts a deep shadow into the basin
            // and the center Spade sits visibly lower than the surrounding gold scrollwork.
            reliefMask_[dstIdx] = reliefMask_[dstIdx] * (1.0f - sa * 0.88f) + 0.16f * sa;
            reliefLobeMask_[dstIdx] *= (1.0f - sa * 0.94f);
            reliefDetail_[dstIdx] = reliefDetail_[dstIdx] * (1.0f - sa) - 0.24f * sa;
            reliefElevation_[dstIdx] = reliefElevation_[dstIdx] * (1.0f - sa) + 0.16f * sa;
            reliefBulge_[dstIdx] = reliefBulge_[dstIdx] * (1.0f - sa) + 0.18f * sa;
            return;
        }
        float prevMask = reliefMask_[dstIdx];
        float prevElev = reliefElevation_[dstIdx];
        reliefMask_[dstIdx] = std::max(prevMask, sa);

        float zTier = currentElevation_;
        float bulgeTier = currentBulge_;

        // If a higher-elevation layer overlaps an existing foreground layer, create a clean
        // Z-step boundary at the anti-aliased transition so the upper scroll domes independently.
        bool isOverlapStep = (prevMask > 0.25f) && (std::abs(zTier - prevElev) > 0.14f);
        float stackBoost = (prevMask > 0.20f) ? (prevMask * 0.14f) : 0.0f;
        float internalDetail = 0.15f;
        float lobeVal = sa;
        if (lumSpan > 0.015f) {
            float pixLum = (0.299f * sr + 0.587f * sg + 0.114f * sb) / 255.0f;
            float relTone = std::clamp((pixLum - minLum) / lumSpan, 0.0f, 1.0f);
            if (meanLum < 0.26f) {
                // Predominantly dark primitive (e.g. black onyx spade with carved/gold filigree):
                // base basin sits recessed while outer rim and internal scrolls dome individually.
                internalDetail = -0.20f + std::pow(relTone, 0.70f) * 1.15f;
                lobeVal = std::clamp((relTone - 0.15f) / 0.30f, 0.0f, 1.0f) * sa;
            } else {
                // Multi-tone ornament: dark undercut creases (relTone < 0.25) drop lobeVal to 0
                // so every individual leaf lobe and scroll inflates into a distinct 3D cushion.
                internalDetail = (relTone - 0.36f) * 1.05f;
                lobeVal = std::clamp((relTone - 0.22f) / 0.28f, 0.0f, 1.0f) * sa;
            }
        }
        if (isOverlapStep && sa < 0.82f) {
            lobeVal = 0.0f;
        }
        reliefLobeMask_[dstIdx] = reliefLobeMask_[dstIdx] * (1.0f - sa * 0.88f) + lobeVal * 0.88f;
        reliefDetail_[dstIdx] = reliefDetail_[dstIdx] * (1.0f - sa * 0.80f) + (stackBoost + internalDetail) * (0.65f + 0.35f * bulgeTier) * sa;
        reliefElevation_[dstIdx] = reliefElevation_[dstIdx] * (1.0f - sa) + zTier * sa;
        reliefBulge_[dstIdx] = reliefBulge_[dstIdx] * (1.0f - sa) + bulgeTier * sa;
        if (sa > 0.35f) {
            reliefMaterial_[dstIdx] = currentMaterial_;
        }
    };

    // Fast direct 1:1 composite for full-size fragments
    if (srcW == width_ && srcH == height_ && dstX == 0.0f && dstY == 0.0f &&
        dstW == static_cast<float>(width_) && dstH == static_cast<float>(height_) &&
        globalAlpha >= 0.999f && !hasTint) {
        const uint8_t* s = srcRgba;
        uint8_t* d = rgba_.data();
        for (size_t i = 0; i < totalCanvasPixels; ++i, s += 4, d += 4) {
            uint8_t sa = s[3];
            if (sa == 0) continue;
            float a = static_cast<float>(sa) / 255.0f;
            updateReliefPixel(i, static_cast<float>(s[0]), static_cast<float>(s[1]), static_cast<float>(s[2]), a);
            if (sa == 255) {
                d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = 255;
            } else {
                float invA = 1.0f - a;
                d[0] = static_cast<uint8_t>(s[0] * a + d[0] * invA);
                d[1] = static_cast<uint8_t>(s[1] * a + d[1] * invA);
                d[2] = static_cast<uint8_t>(s[2] * a + d[2] * invA);
                d[3] = static_cast<uint8_t>(std::clamp(static_cast<float>(d[3]) + static_cast<float>(sa) * invA, 0.0f, 255.0f));
            }
        }
        return;
    }

    int minX = std::max(0, static_cast<int>(std::floor(dstX)));
    int minY = std::max(0, static_cast<int>(std::floor(dstY)));
    int maxX = std::min(width_, static_cast<int>(std::ceil(dstX + dstW)));
    int maxY = std::min(height_, static_cast<int>(std::ceil(dstY + dstH)));

    float invDstW = 1.0f / dstW;
    float invDstH = 1.0f / dstH;

    for (int y = minY; y < maxY; ++y) {
        float srcYF = (static_cast<float>(y) - dstY) * invDstH * static_cast<float>(srcH);
        int srcY = std::clamp(static_cast<int>(srcYF), 0, srcH - 1);

        size_t rowBase = static_cast<size_t>(y * width_);
        uint8_t* dstRow = &rgba_[(rowBase + minX) * 4];
        for (int x = minX; x < maxX; ++x) {
            float srcXF = (static_cast<float>(x) - dstX) * invDstW * static_cast<float>(srcW);
            int srcX = std::clamp(static_cast<int>(srcXF), 0, srcW - 1);

            const uint8_t* srcPixel = &srcRgba[static_cast<size_t>(srcY * srcW + srcX) * 4];
            float sa = (static_cast<float>(srcPixel[3]) / 255.0f) * globalAlpha;

            if (sa > 0.001f) {
                float sr = static_cast<float>(srcPixel[0]);
                float sg = static_cast<float>(srcPixel[1]);
                float sb = static_cast<float>(srcPixel[2]);

                if (hasTint) {
                    sr = sr * (1.0f - tintA) + tintR * tintA;
                    sg = sg * (1.0f - tintA) + tintG * tintA;
                    sb = sb * (1.0f - tintA) + tintB * tintA;
                }

                updateReliefPixel(rowBase + x, sr, sg, sb, sa);

                float da = static_cast<float>(dstRow[3]) / 255.0f;
                float outA = sa + da * (1.0f - sa);

                if (outA > 0.0001f) {
                    float outR = (sr * sa + static_cast<float>(dstRow[0]) * da * (1.0f - sa)) / outA;
                    float outG = (sg * sa + static_cast<float>(dstRow[1]) * da * (1.0f - sa)) / outA;
                    float outB = (sb * sa + static_cast<float>(dstRow[2]) * da * (1.0f - sa)) / outA;

                    dstRow[0] = static_cast<uint8_t>(std::clamp(outR, 0.0f, 255.0f));
                    dstRow[1] = static_cast<uint8_t>(std::clamp(outG, 0.0f, 255.0f));
                    dstRow[2] = static_cast<uint8_t>(std::clamp(outB, 0.0f, 255.0f));
                    dstRow[3] = static_cast<uint8_t>(std::clamp(outA * 255.0f, 0.0f, 255.0f));
                }
            }
            dstRow += 4;
        }
    }
}

void CardCanvas::rasterizeVectorFragment(const std::string& svgXml, float x, float y, float w, float h, bool cover) {
    if (svgXml.empty()) return;
    // 1. Native EVEC/EVECZ binary vector fast path
    if (VectorImage::parseCached(svgXml) != nullptr) {
        drawVector(svgXml, x, y, w, h, cover);
        return;
    }
    // 2. Native zero-nanosvg inline vector fragment parser -> VectorRasterizer (tight-bounds scanline)
    VectorImage img;
    if (!VectorImage::parseInlineVector(svgXml, img)) return;

    int renderW = (w > 0.0f) ? static_cast<int>(std::ceil(w)) : static_cast<int>(std::ceil(img.width));
    int renderH = (h > 0.0f) ? static_cast<int>(std::ceil(h)) : static_cast<int>(std::ceil(img.height));
    renderW = std::clamp(renderW, 1, 4096);
    renderH = std::clamp(renderH, 1, 4096);

    thread_local static std::vector<uint8_t> sTmpBuf;
    const size_t needed = static_cast<size_t>(renderW) * static_cast<size_t>(renderH) * 4u;
    if (sTmpBuf.size() < needed) sTmpBuf.resize(needed);
    std::memset(sTmpBuf.data(), 0, needed);

    VectorRasterizer::rasterizeToRgba(img, sTmpBuf.data(), renderW, renderH,
                                      0.0f, 0.0f, static_cast<float>(renderW), static_cast<float>(renderH), cover);
    compositeBuffer(sTmpBuf.data(), renderW, renderH, x, y, static_cast<float>(renderW), static_cast<float>(renderH));
}

struct SolidPainter {
    static void ensureReliefBuffers(CardCanvas& c) {
        const size_t total = static_cast<size_t>(c.width_ * c.height_);
        if (c.reliefMask_.size() < total) {
            c.reliefMask_.assign(total, 0.0f);
            c.reliefLobeMask_.assign(total, 0.0f);
            c.reliefDetail_.assign(total, 0.0f);
            c.reliefElevation_.assign(total, 0.0f);
            c.reliefBulge_.assign(total, 0.0f);
            c.reliefMaterial_.assign(total, 0);
        }
    }

    static void transformLocalBounds(const CanvasTransformState& s,
                                     float lx0, float ly0, float lx1, float ly1,
                                     int canvasW, int canvasH,
                                     int& outMinX, int& outMinY, int& outMaxX, int& outMaxY) {
        const float xs[4] = {
            s.tx + s.a * lx0 + s.c * ly0,
            s.tx + s.a * lx1 + s.c * ly0,
            s.tx + s.a * lx0 + s.c * ly1,
            s.tx + s.a * lx1 + s.c * ly1
        };
        const float ys[4] = {
            s.ty + s.b * lx0 + s.d * ly0,
            s.ty + s.b * lx1 + s.d * ly0,
            s.ty + s.b * lx0 + s.d * ly1,
            s.ty + s.b * lx1 + s.d * ly1
        };
        float minXf = std::min({xs[0], xs[1], xs[2], xs[3]});
        float maxXf = std::max({xs[0], xs[1], xs[2], xs[3]});
        float minYf = std::min({ys[0], ys[1], ys[2], ys[3]});
        float maxYf = std::max({ys[0], ys[1], ys[2], ys[3]});
        outMinX = std::max(0, static_cast<int>(std::floor(minXf)) - 1);
        outMinY = std::max(0, static_cast<int>(std::floor(minYf)) - 1);
        outMaxX = std::min(canvasW, static_cast<int>(std::ceil(maxXf)) + 1);
        outMaxY = std::min(canvasH, static_cast<int>(std::ceil(maxYf)) + 1);
    }

    static bool makeInverse(const CanvasTransformState& s,
                            float& ia, float& ib, float& ic, float& id, float& itx, float& ity,
                            float& pixScale) {
        float det = s.a * s.d - s.b * s.c;
        if (std::abs(det) < 1e-8f) return false;
        float invDet = 1.0f / det;
        ia = s.d * invDet;
        ib = -s.b * invDet;
        ic = -s.c * invDet;
        id = s.a * invDet;
        itx = -(ia * s.tx + ic * s.ty);
        ity = -(ib * s.tx + id * s.ty);
        float sx = std::hypot(s.a, s.b);
        float sy = std::hypot(s.c, s.d);
        pixScale = 0.5f * (sx + sy);
        return pixScale > 1e-6f;
    }

    template <typename CoverageFn>
    static void paintBounds(CardCanvas& c, int minX, int minY, int maxX, int maxY,
                            uint32_t color, CoverageFn&& covFn) {
        if (minX >= maxX || minY >= maxY) return;
        const uint8_t ca = static_cast<uint8_t>((color >> 24) & 0xFF);
        const float baseAlpha = (static_cast<float>(ca) / 255.0f) * c.state_.opacity;
        if (baseAlpha <= 0.001f) return;

        float sr = static_cast<float>((color >> 16) & 0xFF);
        float sg = static_cast<float>((color >> 8) & 0xFF);
        float sb = static_cast<float>(color & 0xFF);
        if (((c.state_.tint >> 24) & 0xFF) > 0) {
            float tintA = static_cast<float>((c.state_.tint >> 24) & 0xFF) / 255.0f;
            float tintR = static_cast<float>((c.state_.tint >> 16) & 0xFF);
            float tintG = static_cast<float>((c.state_.tint >> 8) & 0xFF);
            float tintB = static_cast<float>(c.state_.tint & 0xFF);
            sr = sr * (1.0f - tintA) + tintR * tintA;
            sg = sg * (1.0f - tintA) + tintG * tintA;
            sb = sb * (1.0f - tintA) + tintB * tintA;
        }

        ensureReliefBuffers(c);
        const int role = c.reliefRole_;
        const float zTier = c.currentElevation_;
        const float bulgeTier = c.currentBulge_;
        const uint8_t mat = c.currentMaterial_;
        const float detailScale = 0.15f * (0.65f + 0.35f * bulgeTier);

        for (int y = minY; y < maxY; ++y) {
            const float py = static_cast<float>(y) + 0.5f;
            const size_t rowBase = static_cast<size_t>(y * c.width_);
            uint8_t* dstRow = &c.rgba_[(rowBase + static_cast<size_t>(minX)) * 4];
            for (int x = minX; x < maxX; ++x, dstRow += 4) {
                const float cov = covFn(static_cast<float>(x) + 0.5f, py);
                if (cov <= 0.001f) continue;
                const float sa = baseAlpha * cov;
                if (sa <= 0.001f) continue;

                const size_t dstIdx = rowBase + static_cast<size_t>(x);
                if (role == 2) {
                    c.reliefMask_[dstIdx] = c.reliefMask_[dstIdx] * (1.0f - sa * 0.88f) + 0.16f * sa;
                    c.reliefLobeMask_[dstIdx] *= (1.0f - sa * 0.94f);
                    c.reliefDetail_[dstIdx] = c.reliefDetail_[dstIdx] * (1.0f - sa) - 0.24f * sa;
                    c.reliefElevation_[dstIdx] = c.reliefElevation_[dstIdx] * (1.0f - sa) + 0.16f * sa;
                    c.reliefBulge_[dstIdx] = c.reliefBulge_[dstIdx] * (1.0f - sa) + 0.18f * sa;
                } else if (role == 1) {
                    const float prevMask = c.reliefMask_[dstIdx];
                    const float prevElev = c.reliefElevation_[dstIdx];
                    c.reliefMask_[dstIdx] = std::max(prevMask, sa);
                    const bool isOverlapStep = (prevMask > 0.25f) && (std::abs(zTier - prevElev) > 0.14f);
                    const float stackBoost = (prevMask > 0.20f) ? (prevMask * 0.14f) : 0.0f;
                    const float lobeVal = (isOverlapStep && sa < 0.82f) ? 0.0f : sa;
                    c.reliefLobeMask_[dstIdx] = c.reliefLobeMask_[dstIdx] * (1.0f - sa * 0.88f) + lobeVal * 0.88f;
                    c.reliefDetail_[dstIdx] = c.reliefDetail_[dstIdx] * (1.0f - sa * 0.80f) +
                                              (stackBoost * (0.65f + 0.35f * bulgeTier) + detailScale) * sa;
                    c.reliefElevation_[dstIdx] = c.reliefElevation_[dstIdx] * (1.0f - sa) + zTier * sa;
                    c.reliefBulge_[dstIdx] = c.reliefBulge_[dstIdx] * (1.0f - sa) + bulgeTier * sa;
                    if (sa > 0.35f) {
                        c.reliefMaterial_[dstIdx] = mat;
                    }
                }

                if (sa >= 0.999f) {
                    dstRow[0] = static_cast<uint8_t>(std::clamp(sr, 0.0f, 255.0f));
                    dstRow[1] = static_cast<uint8_t>(std::clamp(sg, 0.0f, 255.0f));
                    dstRow[2] = static_cast<uint8_t>(std::clamp(sb, 0.0f, 255.0f));
                    dstRow[3] = 255;
                } else {
                    const float da = static_cast<float>(dstRow[3]) / 255.0f;
                    const float outA = sa + da * (1.0f - sa);
                    if (outA > 0.0001f) {
                        const float invOutA = 1.0f / outA;
                        const float daInvSa = da * (1.0f - sa);
                        dstRow[0] = static_cast<uint8_t>(std::clamp((sr * sa + static_cast<float>(dstRow[0]) * daInvSa) * invOutA, 0.0f, 255.0f));
                        dstRow[1] = static_cast<uint8_t>(std::clamp((sg * sa + static_cast<float>(dstRow[1]) * daInvSa) * invOutA, 0.0f, 255.0f));
                        dstRow[2] = static_cast<uint8_t>(std::clamp((sb * sa + static_cast<float>(dstRow[2]) * daInvSa) * invOutA, 0.0f, 255.0f));
                        dstRow[3] = static_cast<uint8_t>(std::clamp(outA * 255.0f, 0.0f, 255.0f));
                    }
                }
            }
        }
    }
};

void CardCanvas::fillRect(float x, float y, float w, float h, uint32_t color) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, x, y, w, h, color]() { fillRect(x, y, w, h, color); });
    }
    if (w <= 0.0f || h <= 0.0f) return;

    float dstW = w * std::abs(state_.a);
    float dstH = h * std::abs(state_.d);
    int prevRole = reliefRole_;
    if (dstW >= static_cast<float>(width_) * 0.88f && dstH >= static_cast<float>(height_) * 0.88f) {
        reliefRole_ = 0;
    }

    if (state_.b == 0.0f && state_.c == 0.0f) {
        float x0 = state_.tx + state_.a * x;
        float x1 = state_.tx + state_.a * (x + w);
        float y0 = state_.ty + state_.d * y;
        float y1 = state_.ty + state_.d * (y + h);
        if (x0 > x1) std::swap(x0, x1);
        if (y0 > y1) std::swap(y0, y1);
        int minX = std::max(0, static_cast<int>(std::floor(x0)));
        int minY = std::max(0, static_cast<int>(std::floor(y0)));
        int maxX = std::min(width_, static_cast<int>(std::ceil(x1)));
        int maxY = std::min(height_, static_cast<int>(std::ceil(y1)));
        SolidPainter::paintBounds(*this, minX, minY, maxX, maxY, color,
            [x0, y0, x1, y1](float px, float py) noexcept {
                float cx = std::clamp(std::min(px + 0.5f, x1) - std::max(px - 0.5f, x0), 0.0f, 1.0f);
                float cy = std::clamp(std::min(py + 0.5f, y1) - std::max(py - 0.5f, y0), 0.0f, 1.0f);
                return cx * cy;
            });
    } else {
        float ia, ib, ic, id, itx, ity, pixScale;
        if (SolidPainter::makeInverse(state_, ia, ib, ic, id, itx, ity, pixScale)) {
            int minX, minY, maxX, maxY;
            SolidPainter::transformLocalBounds(state_, x, y, x + w, y + h, width_, height_, minX, minY, maxX, maxY);
            const float hx = w * 0.5f;
            const float hy = h * 0.5f;
            const float cx = x + hx;
            const float cy = y + hy;
            SolidPainter::paintBounds(*this, minX, minY, maxX, maxY, color,
                [ia, ib, ic, id, itx, ity, pixScale, cx, cy, hx, hy](float px, float py) noexcept {
                    float lx = ia * px + ic * py + itx - cx;
                    float ly = ib * px + id * py + ity - cy;
                    float sdf = std::max(std::abs(lx) - hx, std::abs(ly) - hy);
                    return std::clamp(0.5f - sdf * pixScale, 0.0f, 1.0f);
                });
        }
    }
    reliefRole_ = prevRole;
}

void CardCanvas::strokeRect(float x, float y, float w, float h, uint32_t color, float lineWidth) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, x, y, w, h, color, lineWidth]() { strokeRect(x, y, w, h, color, lineWidth); });
    }
    if (w <= 0.0f || h <= 0.0f || lineWidth <= 0.0f) return;
    float ia, ib, ic, id, itx, ity, pixScale;
    if (!SolidPainter::makeInverse(state_, ia, ib, ic, id, itx, ity, pixScale)) return;

    const float halfLw = lineWidth * 0.5f;
    int minX, minY, maxX, maxY;
    SolidPainter::transformLocalBounds(state_, x - halfLw, y - halfLw, x + w + halfLw, y + h + halfLw,
                                       width_, height_, minX, minY, maxX, maxY);
    const float hx = std::max(0.0f, (w - lineWidth) * 0.5f);
    const float hy = std::max(0.0f, (h - lineWidth) * 0.5f);
    const float cx = x + w * 0.5f;
    const float cy = y + h * 0.5f;
    SolidPainter::paintBounds(*this, minX, minY, maxX, maxY, color,
        [ia, ib, ic, id, itx, ity, pixScale, cx, cy, hx, hy, halfLw](float px, float py) noexcept {
            float lx = ia * px + ic * py + itx - cx;
            float ly = ib * px + id * py + ity - cy;
            float dx = std::abs(lx) - hx;
            float dy = std::abs(ly) - hy;
            float boxSdf = std::hypot(std::max(dx, 0.0f), std::max(dy, 0.0f)) + std::min(std::max(dx, dy), 0.0f);
            float ringSdf = std::abs(boxSdf) - halfLw;
            return std::clamp(0.5f - ringSdf * pixScale, 0.0f, 1.0f);
        });
}

void CardCanvas::fillRoundedRect(float x, float y, float w, float h, float radius, uint32_t color) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, x, y, w, h, radius, color]() { fillRoundedRect(x, y, w, h, radius, color); });
    }
    if (w <= 0.0f || h <= 0.0f) return;

    float dstW = w * std::abs(state_.a);
    float dstH = h * std::abs(state_.d);
    int prevRole = reliefRole_;
    if (dstW >= static_cast<float>(width_) * 0.88f && dstH >= static_cast<float>(height_) * 0.88f) {
        reliefRole_ = 0;
    }

    float ia, ib, ic, id, itx, ity, pixScale;
    if (SolidPainter::makeInverse(state_, ia, ib, ic, id, itx, ity, pixScale)) {
        int minX, minY, maxX, maxY;
        SolidPainter::transformLocalBounds(state_, x, y, x + w, y + h, width_, height_, minX, minY, maxX, maxY);
        const float r = std::clamp(radius, 0.0f, std::min(w, h) * 0.5f);
        const float hx = w * 0.5f - r;
        const float hy = h * 0.5f - r;
        const float cx = x + w * 0.5f;
        const float cy = y + h * 0.5f;
        SolidPainter::paintBounds(*this, minX, minY, maxX, maxY, color,
            [ia, ib, ic, id, itx, ity, pixScale, cx, cy, hx, hy, r](float px, float py) noexcept {
                float lx = ia * px + ic * py + itx - cx;
                float ly = ib * px + id * py + ity - cy;
                float dx = std::abs(lx) - hx;
                float dy = std::abs(ly) - hy;
                float sdf = std::hypot(std::max(dx, 0.0f), std::max(dy, 0.0f)) + std::min(std::max(dx, dy), 0.0f) - r;
                return std::clamp(0.5f - sdf * pixScale, 0.0f, 1.0f);
            });
    }
    reliefRole_ = prevRole;
}

void CardCanvas::strokeRoundedRect(float x, float y, float w, float h, float radius, uint32_t color, float lineWidth) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, x, y, w, h, radius, color, lineWidth]() { strokeRoundedRect(x, y, w, h, radius, color, lineWidth); });
    }
    if (w <= 0.0f || h <= 0.0f || lineWidth <= 0.0f) return;
    float ia, ib, ic, id, itx, ity, pixScale;
    if (!SolidPainter::makeInverse(state_, ia, ib, ic, id, itx, ity, pixScale)) return;

    const float halfLw = lineWidth * 0.5f;
    int minX, minY, maxX, maxY;
    SolidPainter::transformLocalBounds(state_, x - halfLw, y - halfLw, x + w + halfLw, y + h + halfLw,
                                       width_, height_, minX, minY, maxX, maxY);
    const float innerW = std::max(0.0f, w - lineWidth);
    const float innerH = std::max(0.0f, h - lineWidth);
    const float r = std::clamp(radius, 0.0f, std::min(innerW, innerH) * 0.5f);
    const float hx = innerW * 0.5f - r;
    const float hy = innerH * 0.5f - r;
    const float cx = x + w * 0.5f;
    const float cy = y + h * 0.5f;
    SolidPainter::paintBounds(*this, minX, minY, maxX, maxY, color,
        [ia, ib, ic, id, itx, ity, pixScale, cx, cy, hx, hy, r, halfLw](float px, float py) noexcept {
            float lx = ia * px + ic * py + itx - cx;
            float ly = ib * px + id * py + ity - cy;
            float dx = std::abs(lx) - hx;
            float dy = std::abs(ly) - hy;
            float sdf = std::hypot(std::max(dx, 0.0f), std::max(dy, 0.0f)) + std::min(std::max(dx, dy), 0.0f) - r;
            float ringSdf = std::abs(sdf) - halfLw;
            return std::clamp(0.5f - ringSdf * pixScale, 0.0f, 1.0f);
        });
}

void CardCanvas::fillCircle(float cx, float cy, float radius, uint32_t color) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, cx, cy, radius, color]() { fillCircle(cx, cy, radius, color); });
    }
    if (radius <= 0.0f) return;
    float ia, ib, ic, id, itx, ity, pixScale;
    if (!SolidPainter::makeInverse(state_, ia, ib, ic, id, itx, ity, pixScale)) return;

    int minX, minY, maxX, maxY;
    SolidPainter::transformLocalBounds(state_, cx - radius, cy - radius, cx + radius, cy + radius,
                                       width_, height_, minX, minY, maxX, maxY);
    SolidPainter::paintBounds(*this, minX, minY, maxX, maxY, color,
        [ia, ib, ic, id, itx, ity, pixScale, cx, cy, radius](float px, float py) noexcept {
            float lx = ia * px + ic * py + itx - cx;
            float ly = ib * px + id * py + ity - cy;
            float sdf = std::hypot(lx, ly) - radius;
            return std::clamp(0.5f - sdf * pixScale, 0.0f, 1.0f);
        });
}

void CardCanvas::strokeCircle(float cx, float cy, float radius, uint32_t color, float lineWidth) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, cx, cy, radius, color, lineWidth]() { strokeCircle(cx, cy, radius, color, lineWidth); });
    }
    if (radius <= 0.0f || lineWidth <= 0.0f) return;
    float ia, ib, ic, id, itx, ity, pixScale;
    if (!SolidPainter::makeInverse(state_, ia, ib, ic, id, itx, ity, pixScale)) return;

    const float halfLw = lineWidth * 0.5f;
    const float midR = std::max(0.0f, radius - halfLw);
    int minX, minY, maxX, maxY;
    SolidPainter::transformLocalBounds(state_, cx - radius - halfLw, cy - radius - halfLw,
                                       cx + radius + halfLw, cy + radius + halfLw,
                                       width_, height_, minX, minY, maxX, maxY);
    SolidPainter::paintBounds(*this, minX, minY, maxX, maxY, color,
        [ia, ib, ic, id, itx, ity, pixScale, cx, cy, midR, halfLw](float px, float py) noexcept {
            float lx = ia * px + ic * py + itx - cx;
            float ly = ib * px + id * py + ity - cy;
            float ringSdf = std::abs(std::hypot(lx, ly) - midR) - halfLw;
            return std::clamp(0.5f - ringSdf * pixScale, 0.0f, 1.0f);
        });
}

void CardCanvas::fillOval(float cx, float cy, float rx, float ry, uint32_t color) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, cx, cy, rx, ry, color]() { fillOval(cx, cy, rx, ry, color); });
    }
    if (rx <= 0.0f || ry <= 0.0f) return;

    int prevRole = reliefRole_;
    if (rx >= static_cast<float>(width_) * 0.14f && ry >= static_cast<float>(height_) * 0.12f) {
        reliefRole_ = 2;
    }

    float ia, ib, ic, id, itx, ity, pixScale;
    if (SolidPainter::makeInverse(state_, ia, ib, ic, id, itx, ity, pixScale)) {
        int minX, minY, maxX, maxY;
        SolidPainter::transformLocalBounds(state_, cx - rx, cy - ry, cx + rx, cy + ry,
                                           width_, height_, minX, minY, maxX, maxY);
        const float invRx = 1.0f / rx;
        const float invRy = 1.0f / ry;
        SolidPainter::paintBounds(*this, minX, minY, maxX, maxY, color,
            [ia, ib, ic, id, itx, ity, pixScale, cx, cy, invRx, invRy](float px, float py) noexcept {
                float lx = ia * px + ic * py + itx - cx;
                float ly = ib * px + id * py + ity - cy;
                float u = lx * invRx;
                float v = ly * invRy;
                float d = std::hypot(u, v);
                if (d < 1e-6f) return 1.0f;
                float grad = std::hypot(u * invRx, v * invRy);
                float sdf = (d - 1.0f) * d / std::max(grad, 1e-6f);
                return std::clamp(0.5f - sdf * pixScale, 0.0f, 1.0f);
            });
    }
    reliefRole_ = prevRole;
}

void CardCanvas::strokeOval(float cx, float cy, float rx, float ry, uint32_t color, float lineWidth) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, cx, cy, rx, ry, color, lineWidth]() { strokeOval(cx, cy, rx, ry, color, lineWidth); });
    }
    if (rx <= 0.0f || ry <= 0.0f || lineWidth <= 0.0f) return;
    float ia, ib, ic, id, itx, ity, pixScale;
    if (!SolidPainter::makeInverse(state_, ia, ib, ic, id, itx, ity, pixScale)) return;

    const float halfLw = lineWidth * 0.5f;
    int minX, minY, maxX, maxY;
    SolidPainter::transformLocalBounds(state_, cx - rx - halfLw, cy - ry - halfLw,
                                       cx + rx + halfLw, cy + ry + halfLw,
                                       width_, height_, minX, minY, maxX, maxY);
    const float invRx = 1.0f / rx;
    const float invRy = 1.0f / ry;
    SolidPainter::paintBounds(*this, minX, minY, maxX, maxY, color,
        [ia, ib, ic, id, itx, ity, pixScale, cx, cy, invRx, invRy, halfLw](float px, float py) noexcept {
            float lx = ia * px + ic * py + itx - cx;
            float ly = ib * px + id * py + ity - cy;
            float u = lx * invRx;
            float v = ly * invRy;
            float d = std::hypot(u, v);
            float sdf = (d < 1e-6f) ? -std::min(1.0f / invRx, 1.0f / invRy)
                                    : (d - 1.0f) * d / std::max(std::hypot(u * invRx, v * invRy), 1e-6f);
            float ringSdf = std::abs(sdf) - halfLw;
            return std::clamp(0.5f - ringSdf * pixScale, 0.0f, 1.0f);
        });
}

void CardCanvas::drawLine(float x0, float y0, float x1, float y1, uint32_t color, float width) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, x0, y0, x1, y1, color, width]() { drawLine(x0, y0, x1, y1, color, width); });
    }
    if (width <= 0.0f) return;
    const float sx0 = state_.tx + state_.a * x0 + state_.c * y0;
    const float sy0 = state_.ty + state_.b * x0 + state_.d * y0;
    const float sx1 = state_.tx + state_.a * x1 + state_.c * y1;
    const float sy1 = state_.ty + state_.b * x1 + state_.d * y1;
    const float r = width * 0.5f * (0.5f * (std::hypot(state_.a, state_.b) + std::hypot(state_.c, state_.d)));

    const int minX = std::max(0, static_cast<int>(std::floor(std::min(sx0, sx1) - r)) - 1);
    const int minY = std::max(0, static_cast<int>(std::floor(std::min(sy0, sy1) - r)) - 1);
    const int maxX = std::min(width_, static_cast<int>(std::ceil(std::max(sx0, sx1) + r)) + 1);
    const int maxY = std::min(height_, static_cast<int>(std::ceil(std::max(sy0, sy1) + r)) + 1);

    const float abx = sx1 - sx0;
    const float aby = sy1 - sy0;
    const float lenSq = abx * abx + aby * aby;
    SolidPainter::paintBounds(*this, minX, minY, maxX, maxY, color,
        [sx0, sy0, abx, aby, lenSq, r](float px, float py) noexcept {
            float t = (lenSq > 1e-6f) ? std::clamp(((px - sx0) * abx + (py - sy0) * aby) / lenSq, 0.0f, 1.0f) : 0.0f;
            float dist = std::hypot(px - (sx0 + t * abx), py - (sy0 + t * aby)) - r;
            return std::clamp(0.5f - dist, 0.0f, 1.0f);
        });
}

void CardCanvas::fillTriangle(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t color) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, x0, y0, x1, y1, x2, y2, color]() { fillTriangle(x0, y0, x1, y1, x2, y2, color); });
    }
    const float sx0 = state_.tx + state_.a * x0 + state_.c * y0;
    const float sy0 = state_.ty + state_.b * x0 + state_.d * y0;
    const float sx1 = state_.tx + state_.a * x1 + state_.c * y1;
    const float sy1 = state_.ty + state_.b * x1 + state_.d * y1;
    const float sx2 = state_.tx + state_.a * x2 + state_.c * y2;
    const float sy2 = state_.ty + state_.b * x2 + state_.d * y2;

    const float cross = (sx1 - sx0) * (sy2 - sy0) - (sy1 - sy0) * (sx2 - sx0);
    if (std::abs(cross) < 1e-5f) return;
    const float windSign = (cross > 0.0f) ? 1.0f : -1.0f;

    const int minX = std::max(0, static_cast<int>(std::floor(std::min({sx0, sx1, sx2}))) - 1);
    const int minY = std::max(0, static_cast<int>(std::floor(std::min({sy0, sy1, sy2}))) - 1);
    const int maxX = std::min(width_, static_cast<int>(std::ceil(std::max({sx0, sx1, sx2}))) + 1);
    const int maxY = std::min(height_, static_cast<int>(std::ceil(std::max({sy0, sy1, sy2}))) + 1);

    auto edgeDist = [](float px, float py, float ax, float ay, float bx, float by) noexcept -> float {
        float ex = bx - ax;
        float ey = by - ay;
        float lenSq = ex * ex + ey * ey;
        float t = (lenSq > 1e-6f) ? std::clamp(((px - ax) * ex + (py - ay) * ey) / lenSq, 0.0f, 1.0f) : 0.0f;
        return std::hypot(px - (ax + t * ex), py - (ay + t * ey));
    };

    SolidPainter::paintBounds(*this, minX, minY, maxX, maxY, color,
        [sx0, sy0, sx1, sy1, sx2, sy2, windSign, edgeDist](float px, float py) noexcept {
            float c0 = ((sx1 - sx0) * (py - sy0) - (sy1 - sy0) * (px - sx0)) * windSign;
            float c1 = ((sx2 - sx1) * (py - sy1) - (sy2 - sy1) * (px - sx1)) * windSign;
            float c2 = ((sx0 - sx2) * (py - sy2) - (sy0 - sy2) * (px - sx2)) * windSign;
            float d = std::min({
                edgeDist(px, py, sx0, sy0, sx1, sy1),
                edgeDist(px, py, sx1, sy1, sx2, sy2),
                edgeDist(px, py, sx2, sy2, sx0, sy0)
            });
            float sdf = (c0 >= 0.0f && c1 >= 0.0f && c2 >= 0.0f) ? -d : d;
            return std::clamp(0.5f - sdf, 0.0f, 1.0f);
        });
}

namespace {

std::filesystem::path resolveThemeAssetPath(const std::string& filePath) {
    static const char* kPrefixes[] = {"", "themes/", "../themes/", "../../themes/", "assets/", "../assets/"};
    for (const char* prefix : kPrefixes) {
        std::filesystem::path candidate = std::filesystem::path(prefix) / filePath;
        std::error_code ec;
        if (std::filesystem::is_regular_file(candidate, ec)) {
            return candidate;
        }
    }
    return {};
}

} // namespace

void CardCanvas::drawVector(const std::string& vectorPayload, float x, float y, float w, float h, bool cover) {
    if (vectorPayload.empty()) return;
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, vectorPayload, x, y, w, h, cover]() {
            drawVector(vectorPayload, x, y, w, h, cover);
        });
    }

    const VectorImage* img = VectorImage::parseCached(vectorPayload);
    if (!img || img->empty()) {
        rasterizeVectorFragment(
            vectorPayload,
            state_.tx + state_.a * x,
            state_.ty + state_.d * y,
            (w > 0.0f) ? w * std::abs(state_.a) : w,
            (h > 0.0f) ? h * std::abs(state_.d) : h,
            cover
        );
        return;
    }

    const float dstX = state_.tx + state_.a * x;
    const float dstY = state_.ty + state_.d * y;
    const float dstW = (w > 0.0f) ? w * std::abs(state_.a) : img->width * std::abs(state_.a);
    const float dstH = (h > 0.0f) ? h * std::abs(state_.d) : img->height * std::abs(state_.d);

    VectorRasterizer::rasterizeShapesTight(
        *img, dstX, dstY, dstW, dstH, cover, width_, height_,
        [this](int /*idx*/, int /*count*/, int boxX, int boxY, int boxW, int boxH, const uint8_t* rgba) {
            compositeBuffer(rgba, boxW, boxH, static_cast<float>(boxX), static_cast<float>(boxY),
                            static_cast<float>(boxW), static_cast<float>(boxH));
        });
}

void CardCanvas::drawVectorFile(const std::string& filePath, float x, float y, float w, float h, bool cover) {
    if (filePath.empty()) return;
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, filePath, x, y, w, h, cover]() {
            drawVectorFile(filePath, x, y, w, h, cover);
        });
    }

    std::filesystem::path resolved = resolveThemeAssetPath(filePath);
    if (resolved.empty()) return;

    const std::string* rawBytes = getCachedVectorFileData(resolved);
    if (!rawBytes || rawBytes->empty()) return;

    const VectorImage* img = VectorImage::parseCached(*rawBytes);
    if (!img || img->empty()) return;

    const float dstX = state_.tx + state_.a * x;
    const float dstY = state_.ty + state_.d * y;
    const float dstW = (w > 0.0f) ? w * std::abs(state_.a) : img->width * std::abs(state_.a);
    const float dstH = (h > 0.0f) ? h * std::abs(state_.d) : img->height * std::abs(state_.d);

    VectorRasterizer::rasterizeShapesTight(
        *img, dstX, dstY, dstW, dstH, cover, width_, height_,
        [this](int /*idx*/, int /*count*/, int boxX, int boxY, int boxW, int boxH, const uint8_t* rgba) {
            compositeBuffer(rgba, boxW, boxH, static_cast<float>(boxX), static_cast<float>(boxY),
                            static_cast<float>(boxW), static_cast<float>(boxH));
        });
}

void CardCanvas::drawImageFile(const std::string& filePath, float x, float y, float w, float h, bool cover) {
    if (filePath.empty()) return;
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, filePath, x, y, w, h, cover]() { drawImageFile(filePath, x, y, w, h, cover); });
    }

    std::filesystem::path resolved = resolveThemeAssetPath(filePath);
    if (resolved.empty()) return;

    int imgW = 0, imgH = 0, comp = 0;
    std::string pathStr = resolved.string();
    stbi_uc* pixels = stbi_load(pathStr.c_str(), &imgW, &imgH, &comp, 4);
    if (!pixels || imgW <= 0 || imgH <= 0) {
        if (pixels) stbi_image_free(pixels);
        return;
    }

    float dstX = state_.tx + state_.a * x;
    float dstY = state_.ty + state_.d * y;
    float dstW = (w > 0.0f) ? (w * std::abs(state_.a)) : static_cast<float>(imgW);
    float dstH = (h > 0.0f) ? (h * std::abs(state_.d)) : static_cast<float>(imgH);
    int renderW = std::clamp(static_cast<int>(std::ceil(dstW)), 1, 4096);
    int renderH = std::clamp(static_cast<int>(std::ceil(dstH)), 1, 4096);

    float scaleX = static_cast<float>(renderW) / static_cast<float>(imgW);
    float scaleY = static_cast<float>(renderH) / static_cast<float>(imgH);
    float scale = cover ? std::max(scaleX, scaleY) : std::min(scaleX, scaleY);
    float tx = (static_cast<float>(renderW) - static_cast<float>(imgW) * scale) * 0.5f;
    float ty = (static_cast<float>(renderH) - static_cast<float>(imgH) * scale) * 0.5f;
    float invScale = 1.0f / std::max(scale, 1e-6f);

    std::vector<uint8_t> upsampled(static_cast<size_t>(renderW * renderH * 4), 0);
    for (int py = 0; py < renderH; ++py) {
        float sy = (static_cast<float>(py) + 0.5f - ty) * invScale - 0.5f;
        int y0 = std::clamp(static_cast<int>(std::floor(sy)), 0, imgH - 1);
        int y1 = std::clamp(y0 + 1, 0, imgH - 1);
        float wy = std::clamp(sy - static_cast<float>(y0), 0.0f, 1.0f);

        for (int px = 0; px < renderW; ++px) {
            float sx = (static_cast<float>(px) + 0.5f - tx) * invScale - 0.5f;
            int x0 = std::clamp(static_cast<int>(std::floor(sx)), 0, imgW - 1);
            int x1 = std::clamp(x0 + 1, 0, imgW - 1);
            float wx = std::clamp(sx - static_cast<float>(x0), 0.0f, 1.0f);

            const uint8_t* p00 = pixels + (static_cast<size_t>(y0 * imgW + x0) * 4);
            const uint8_t* p10 = pixels + (static_cast<size_t>(y0 * imgW + x1) * 4);
            const uint8_t* p01 = pixels + (static_cast<size_t>(y1 * imgW + x0) * 4);
            const uint8_t* p11 = pixels + (static_cast<size_t>(y1 * imgW + x1) * 4);

            float w00 = (1.0f - wx) * (1.0f - wy);
            float w10 = wx * (1.0f - wy);
            float w01 = (1.0f - wx) * wy;
            float w11 = wx * wy;

            size_t dstIdx = static_cast<size_t>(py * renderW + px) * 4;
            for (int c = 0; c < 4; ++c) {
                float v = p00[c] * w00 + p10[c] * w10 + p01[c] * w01 + p11[c] * w11;
                upsampled[dstIdx + c] = static_cast<uint8_t>(std::clamp(v, 0.0f, 255.0f));
            }
        }
    }

    stbi_image_free(pixels);
    compositeBuffer(upsampled.data(), renderW, renderH, dstX, dstY, static_cast<float>(renderW), static_cast<float>(renderH));
}

void CardCanvas::drawTiledDetailFile(const std::string& filePath, float tileSizePx, float strength) {
    if (filePath.empty() || width_ <= 0 || height_ <= 0 || rgba_.empty()) return;

    std::filesystem::path resolved = resolveThemeAssetPath(filePath);
    if (resolved.empty()) return;

    int imgW = 0, imgH = 0, comp = 0;
    std::string pathStr = resolved.string();
    stbi_uc* pixels = stbi_load(pathStr.c_str(), &imgW, &imgH, &comp, 4);
    if (!pixels || imgW <= 0 || imgH <= 0) {
        if (pixels) stbi_image_free(pixels);
        return;
    }

    const float invTile = 1.0f / std::max(tileSizePx, 8.0f);
    const float fImgW = static_cast<float>(imgW);
    const float fImgH = static_cast<float>(imgH);

    #pragma omp parallel for schedule(static)
    for (int py = 0; py < height_; ++py) {
        float v = (static_cast<float>(py) + 0.5f) * invTile;
        v = v - std::floor(v);
        float sy = v * fImgH - 0.5f;
        int y0 = static_cast<int>(std::floor(sy));
        float wy = sy - static_cast<float>(y0);
        int y1 = (y0 + 1) % imgH;
        y0 = (y0 % imgH + imgH) % imgH;

        for (int px = 0; px < width_; ++px) {
            float u = (static_cast<float>(px) + 0.5f) * invTile;
            u = u - std::floor(u);
            float sx = u * fImgW - 0.5f;
            int x0 = static_cast<int>(std::floor(sx));
            float wx = sx - static_cast<float>(x0);
            int x1 = (x0 + 1) % imgW;
            x0 = (x0 % imgW + imgW) % imgW;

            const uint8_t* p00 = pixels + (static_cast<size_t>(y0 * imgW + x0) * 4);
            const uint8_t* p10 = pixels + (static_cast<size_t>(y0 * imgW + x1) * 4);
            const uint8_t* p01 = pixels + (static_cast<size_t>(y1 * imgW + x0) * 4);
            const uint8_t* p11 = pixels + (static_cast<size_t>(y1 * imgW + x1) * 4);

            float w00 = (1.0f - wx) * (1.0f - wy);
            float w10 = wx * (1.0f - wy);
            float w01 = (1.0f - wx) * wy;
            float w11 = wx * wy;

            float det = (p00[0] * w00 + p10[0] * w10 + p01[0] * w01 + p11[0] * w11) / 255.0f;
            float d = (det - 0.5f) * strength;

            size_t dstIdx = static_cast<size_t>(py * width_ + px) * 4;
            for (int c = 0; c < 3; ++c) {
                float base = static_cast<float>(rgba_[dstIdx + c]) / 255.0f;
                float atten = 0.35f + 0.65f * (1.0f - std::abs(base * 2.0f - 1.0f));
                float out = std::clamp(base + d * atten, 0.0f, 1.0f);
                rgba_[dstIdx + c] = static_cast<uint8_t>(out * 255.0f);
            }
        }
    }

    stbi_image_free(pixels);
}

namespace {
std::vector<uint8_t> decodeBase64(const std::string& input) {
    static constexpr int kDecTable[256] = {
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,-1,-1,63,
        52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-1,-1,-1,
        -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,
        15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,-1,
        -1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,
        41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1
    };
    std::vector<uint8_t> out;
    out.reserve((input.size() / 4) * 3);
    int val = 0;
    int valb = -8;
    for (unsigned char c : input) {
        if (c == '=') break;
        int d = kDecTable[c];
        if (d == -1) continue;
        val = (val << 6) + d;
        valb += 6;
        if (valb >= 0) {
            out.push_back(static_cast<uint8_t>((val >> valb) & 0xFF));
            valb -= 8;
        }
    }
    return out;
}
} // namespace

void CardCanvas::applyMineralBuffer(const uint8_t* mineral, int imgW, int imgH, const uint8_t* lut, int lutW, float noiseAmp, bool cover, float tileSizePx) {
    if (!mineral || imgW <= 0 || imgH <= 0 || width_ <= 0 || height_ <= 0) return;

    const size_t totalPixels = static_cast<size_t>(width_ * height_);
    if (rgba_.size() < totalPixels * 4) {
        rgba_.resize(totalPixels * 4, 255);
    }

    const float scaleX = static_cast<float>(width_) / static_cast<float>(imgW);
    const float scaleY = static_cast<float>(height_) / static_cast<float>(imgH);
    const float scale = cover ? std::max(scaleX, scaleY) : std::min(scaleX, scaleY);
    const float tx = (static_cast<float>(width_) - static_cast<float>(imgW) * scale) * 0.5f;
    const float ty = (static_cast<float>(height_) - static_cast<float>(imgH) * scale) * 0.5f;
    const float invScale = 1.0f / std::max(scale, 1e-6f);
    const bool useLut = (lut != nullptr && lutW > 1);
    const float lutMax = useLut ? static_cast<float>(lutW - 1) : 1.0f;

    const bool tiled = (tileSizePx > 0.0f);
    const float invTile = tiled ? (1.0f / std::max(tileSizePx, 8.0f)) : 0.0f;
    const float fImgW = static_cast<float>(imgW);
    const float fImgH = static_cast<float>(imgH);

    #pragma omp parallel for schedule(static)
    for (int py = 0; py < height_; ++py) {
        int y0 = 0, y1 = 0;
        float wy = 0.0f;
        if (tiled) {
            float v = (static_cast<float>(py) + 0.5f) * invTile;
            v = v - std::floor(v);
            float sy = v * fImgH - 0.5f;
            y0 = static_cast<int>(std::floor(sy));
            wy = sy - static_cast<float>(y0);
            y1 = (y0 + 1) % imgH;
            y0 = (y0 % imgH + imgH) % imgH;
        } else {
            float sy = (static_cast<float>(py) + 0.5f - ty) * invScale - 0.5f;
            y0 = std::clamp(static_cast<int>(std::floor(sy)), 0, imgH - 1);
            y1 = std::clamp(y0 + 1, 0, imgH - 1);
            wy = std::clamp(sy - static_cast<float>(y0), 0.0f, 1.0f);
        }

        for (int px = 0; px < width_; ++px) {
            int x0 = 0, x1 = 0;
            float wx = 0.0f;
            if (tiled) {
                float u = (static_cast<float>(px) + 0.5f) * invTile;
                u = u - std::floor(u);
                float sx = u * fImgW - 0.5f;
                x0 = static_cast<int>(std::floor(sx));
                wx = sx - static_cast<float>(x0);
                x1 = (x0 + 1) % imgW;
                x0 = (x0 % imgW + imgW) % imgW;
            } else {
                float sx = (static_cast<float>(px) + 0.5f - tx) * invScale - 0.5f;
                x0 = std::clamp(static_cast<int>(std::floor(sx)), 0, imgW - 1);
                x1 = std::clamp(x0 + 1, 0, imgW - 1);
                wx = std::clamp(sx - static_cast<float>(x0), 0.0f, 1.0f);
            }

            float m00 = static_cast<float>(mineral[static_cast<size_t>(y0 * imgW + x0)]);
            float m10 = static_cast<float>(mineral[static_cast<size_t>(y0 * imgW + x1)]);
            float m01 = static_cast<float>(mineral[static_cast<size_t>(y1 * imgW + x0)]);
            float m11 = static_cast<float>(mineral[static_cast<size_t>(y1 * imgW + x1)]);

            float w00 = (1.0f - wx) * (1.0f - wy);
            float w10 = wx * (1.0f - wy);
            float w01 = (1.0f - wx) * wy;
            float w11 = wx * wy;

            float scalar = (m00 * w00 + m10 * w10 + m01 * w01 + m11 * w11) / 255.0f;

            // Fast integer hash per-pixel micro-perturbation to break upscaling blur
            uint32_t h = static_cast<uint32_t>(px) * 374761393u + static_cast<uint32_t>(py) * 668265263u + 0x9E3779B9u;
            h = (h ^ (h >> 13)) * 1274126177u;
            h ^= (h >> 16);
            float n = (static_cast<float>(h & 0xFFFFu) / 65535.0f - 0.5f) * 2.0f * noiseAmp;

            float val = std::clamp(scalar + n, 0.0f, 1.0f);
            size_t dstIdx = static_cast<size_t>(py * width_ + px) * 4;
            if (useLut) {
                float t = val * lutMax;
                int i0 = std::clamp(static_cast<int>(std::floor(t)), 0, lutW - 1);
                int i1 = std::clamp(i0 + 1, 0, lutW - 1);
                float ft = t - static_cast<float>(i0);

                const uint8_t* c0 = lut + static_cast<size_t>(i0) * 4;
                const uint8_t* c1 = lut + static_cast<size_t>(i1) * 4;

                for (int c = 0; c < 3; ++c) {
                    float col = static_cast<float>(c0[c]) * (1.0f - ft) + static_cast<float>(c1[c]) * ft;
                    rgba_[dstIdx + c] = static_cast<uint8_t>(std::clamp(col, 0.0f, 255.0f));
                }
            } else {
                uint8_t v8 = static_cast<uint8_t>(std::clamp(val * 255.0f, 0.0f, 255.0f));
                rgba_[dstIdx + 0] = v8;
                rgba_[dstIdx + 1] = v8;
                rgba_[dstIdx + 2] = v8;
            }
            rgba_[dstIdx + 3] = 255;
        }
    }
}

void CardCanvas::applyGradientLut(const std::string& mineralMapPath, const std::string& lutPath, float noiseAmp, bool cover, float tileSizePx) {
    if (mineralMapPath.empty() || lutPath.empty() || width_ <= 0 || height_ <= 0) return;

    std::filesystem::path minResolved = resolveThemeAssetPath(mineralMapPath);
    std::filesystem::path lutResolved = resolveThemeAssetPath(lutPath);
    if (minResolved.empty() || lutResolved.empty()) return;

    int imgW = 0, imgH = 0, comp = 0;
    std::string minStr = minResolved.string();
    stbi_uc* mineral = stbi_load(minStr.c_str(), &imgW, &imgH, &comp, 1);
    if (!mineral || imgW <= 0 || imgH <= 0) {
        if (mineral) stbi_image_free(mineral);
        return;
    }

    int lutW = 0, lutH = 0, lutComp = 0;
    std::string lutStr = lutResolved.string();
    stbi_uc* lut = stbi_load(lutStr.c_str(), &lutW, &lutH, &lutComp, 4);
    if (!lut || lutW <= 1) {
        stbi_image_free(mineral);
        if (lut) stbi_image_free(lut);
        return;
    }

    applyMineralBuffer(mineral, imgW, imgH, lut, lutW, noiseAmp, cover, tileSizePx);

    stbi_image_free(mineral);
    stbi_image_free(lut);
}

void CardCanvas::drawMineralB64(const std::string& b64Data, float noiseAmp, bool cover, float tileSizePx) {
    if (b64Data.empty() || width_ <= 0 || height_ <= 0) return;

    std::vector<uint8_t> raw = decodeBase64(b64Data);
    if (raw.empty()) return;

    int imgW = 0, imgH = 0, comp = 0;
    stbi_uc* mineral = stbi_load_from_memory(raw.data(), static_cast<int>(raw.size()), &imgW, &imgH, &comp, 1);
    if (!mineral || imgW <= 0 || imgH <= 0) {
        if (mineral) stbi_image_free(mineral);
        return;
    }

    applyMineralBuffer(mineral, imgW, imgH, nullptr, 0, noiseAmp, cover, tileSizePx);
    stbi_image_free(mineral);
}

namespace {

inline uint32_t marbleHashU32(int x, int y, uint32_t seed) noexcept {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u +
                 static_cast<uint32_t>(y) * 668265263u +
                 seed * 2246822519u + 3266489917u;
    h = (h ^ (h >> 15)) * 2246822519u;
    h = (h ^ (h >> 13)) * 3266489917u;
    return h ^ (h >> 16);
}

inline float marbleGradNoise2D(float x, float y, uint32_t seed) noexcept {
    static constexpr float kGrads[16][2] = {
        { 1.00000000f,  0.00000000f}, { 0.92387953f,  0.38268343f},
        { 0.70710678f,  0.70710678f}, { 0.38268343f,  0.92387953f},
        { 0.00000000f,  1.00000000f}, {-0.38268343f,  0.92387953f},
        {-0.70710678f,  0.70710678f}, {-0.92387953f,  0.38268343f},
        {-1.00000000f,  0.00000000f}, {-0.92387953f, -0.38268343f},
        {-0.70710678f, -0.70710678f}, {-0.38268343f, -0.92387953f},
        { 0.00000000f, -1.00000000f}, { 0.38268343f, -0.92387953f},
        { 0.70710678f, -0.70710678f}, { 0.92387953f, -0.38268343f}
    };
    const int ix = static_cast<int>(std::floor(x));
    const int iy = static_cast<int>(std::floor(y));
    const float fx = x - static_cast<float>(ix);
    const float fy = y - static_cast<float>(iy);

    const uint32_t i00 = (marbleHashU32(ix,     iy,     seed) >> 24) & 15u;
    const uint32_t i10 = (marbleHashU32(ix + 1, iy,     seed) >> 24) & 15u;
    const uint32_t i01 = (marbleHashU32(ix,     iy + 1, seed) >> 24) & 15u;
    const uint32_t i11 = (marbleHashU32(ix + 1, iy + 1, seed) >> 24) & 15u;

    const float n00 = kGrads[i00][0] * fx          + kGrads[i00][1] * fy;
    const float n10 = kGrads[i10][0] * (fx - 1.0f) + kGrads[i10][1] * fy;
    const float n01 = kGrads[i01][0] * fx          + kGrads[i01][1] * (fy - 1.0f);
    const float n11 = kGrads[i11][0] * (fx - 1.0f) + kGrads[i11][1] * (fy - 1.0f);

    const float wx = fx * fx * fx * (fx * (fx * 6.0f - 15.0f) + 10.0f);
    const float wy = fy * fy * fy * (fy * (fy * 6.0f - 15.0f) + 10.0f);

    const float nx0 = n00 + (n10 - n00) * wx;
    const float nx1 = n01 + (n11 - n01) * wx;
    return (nx0 + (nx1 - nx0) * wy) * 1.41421356f;
}

inline float marbleFbm2D(float x, float y, int octaves, uint32_t seed) noexcept {
    float sum = 0.0f;
    float amp = 0.5f;
    float norm = 0.0f;
    float cx = x;
    float cy = y;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * marbleGradNoise2D(cx, cy, seed + static_cast<uint32_t>(i) * 37u);
        norm += amp;
        // Rotated octave scaling (0.8, -0.6; 0.6, 0.8) * 2.03 avoids grid alignment
        const float nx = (cx * 0.8f - cy * 0.6f) * 2.03f + 13.7f;
        const float ny = (cx * 0.6f + cy * 0.8f) * 2.03f - 9.2f;
        cx = nx;
        cy = ny;
        amp *= 0.5f;
    }
    return (norm > 0.0f) ? (sum / norm) : 0.0f;
}

inline float marbleSmoothstep(float e0, float e1, float x) noexcept {
    const float d = e1 - e0;
    if (std::abs(d) < 1e-6f) return (x >= e0) ? 1.0f : 0.0f;
    const float t = std::clamp((x - e0) / d, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

struct MarbleVoronoiResult {
    float f1;       // Distance to closest clast/pillow center
    float dEdge;    // f2 - f1: exact distance to nearest clast boundary (0 on crack)
    float dTriple;  // f3 - f1: small near triple-junction calcite pockets
    float cellId1;  // [0..1] deterministic hash for clast tone
    float cellId2;  // [0..1] deterministic hash for clast hue/warmth
    float edgeDirX; // Unit normal pointing across nearest boundary (for micro-bevel lighting)
    float edgeDirY;
};

// Fast 3x3 integer-hash Voronoi (only 3 sqrts at the end)
inline MarbleVoronoiResult marbleVoronoi2D(float x, float y, float jitter, uint32_t seed) noexcept {
    const int ix = static_cast<int>(std::floor(x));
    const int iy = static_cast<int>(std::floor(y));
    const float fx = x - static_cast<float>(ix);
    const float fy = y - static_cast<float>(iy);

    float d1Sq = 1e9f;
    float d2Sq = 1e9f;
    float d3Sq = 1e9f;
    float v1x = 0.0f, v1y = 0.0f;
    float v2x = 0.0f, v2y = 0.0f;
    uint32_t bestHash = 0u;

    const float halfOff = 0.5f * (1.0f - jitter);
    for (int dy = -1; dy <= 1; ++dy) {
        const int cy = iy + dy;
        for (int dx = -1; dx <= 1; ++dx) {
            const int cx = ix + dx;
            const uint32_t h = marbleHashU32(cx, cy, seed);
            const float ox = halfOff + jitter * (static_cast<float>(h & 0xFFFFu) / 65535.0f);
            const float oy = halfOff + jitter * (static_cast<float>((h >> 16) & 0xFFFFu) / 65535.0f);
            const float rx = static_cast<float>(dx) + ox - fx;
            const float ry = static_cast<float>(dy) + oy - fy;
            const float dSq = rx * rx + ry * ry;

            if (dSq < d1Sq) {
                d3Sq = d2Sq;
                d2Sq = d1Sq;
                v2x = v1x; v2y = v1y;
                d1Sq = dSq;
                v1x = rx; v1y = ry;
                bestHash = h;
            } else if (dSq < d2Sq) {
                d3Sq = d2Sq;
                d2Sq = dSq;
                v2x = rx; v2y = ry;
            } else if (dSq < d3Sq) {
                d3Sq = dSq;
            }
        }
    }

    const float f1 = std::sqrt(d1Sq);
    const float f2 = std::sqrt(d2Sq);
    const float f3 = std::sqrt(d3Sq);

    // True Euclidean perpendicular distance to Voronoi bisector: dot(0.5*(v1+v2), normalize(v2-v1))
    const float bx = v2x - v1x;
    const float by = v2y - v1y;
    const float bLen = std::sqrt(bx * bx + by * by);
    float dEdge = f2 - f1;
    float ex = 0.0f, ey = 0.0f;
    if (bLen > 1e-5f) {
        const float invBLen = 1.0f / bLen;
        ex = bx * invBLen;
        ey = by * invBLen;
        dEdge = std::max(0.0f, 0.5f * ((v1x + v2x) * ex + (v1y + v2y) * ey));
    }

    const float id1 = static_cast<float>(bestHash & 0xFFFFu) / 65535.0f;
    const float id2 = static_cast<float>((bestHash >> 16) & 0xFFFFu) / 65535.0f;
    return {f1, dEdge, f3 - f1, id1, id2, ex, ey};
}

} // namespace

void CardCanvas::drawMarble(const MarbleParams& params) {
    if (width_ <= 0 || height_ <= 0) return;

    const float fx0 = params.x;
    const float fy0 = params.y;
    const float fw = (params.w > 0.0f) ? params.w : static_cast<float>(width_);
    const float fh = (params.h > 0.0f) ? params.h : static_cast<float>(height_);

    const int rx0 = std::clamp(static_cast<int>(std::floor(fx0)), 0, width_);
    const int ry0 = std::clamp(static_cast<int>(std::floor(fy0)), 0, height_);
    const int rx1 = std::clamp(static_cast<int>(std::ceil(fx0 + fw)), 0, width_);
    const int ry1 = std::clamp(static_cast<int>(std::ceil(fy0 + fh)), 0, height_);
    const int regW = rx1 - rx0;
    const int regH = ry1 - ry0;
    if (regW <= 0 || regH <= 0) return;

    const float baseA = static_cast<float>((params.baseColor >> 24) & 0xFF) / 255.0f;
    const float baseR = static_cast<float>((params.baseColor >> 16) & 0xFF) / 255.0f;
    const float baseG = static_cast<float>((params.baseColor >> 8)  & 0xFF) / 255.0f;
    const float baseB = static_cast<float>((params.baseColor)       & 0xFF) / 255.0f;

    const float veinR = static_cast<float>((params.veinColor >> 16) & 0xFF) / 255.0f;
    const float veinG = static_cast<float>((params.veinColor >> 8)  & 0xFF) / 255.0f;
    const float veinB = static_cast<float>((params.veinColor)       & 0xFF) / 255.0f;

    const float haloR = static_cast<float>((params.haloColor >> 16) & 0xFF) / 255.0f;
    const float haloG = static_cast<float>((params.haloColor >> 8)  & 0xFF) / 255.0f;
    const float haloB = static_cast<float>((params.haloColor)       & 0xFF) / 255.0f;

    const float accR  = static_cast<float>((params.accentColor >> 16) & 0xFF) / 255.0f;
    const float accG  = static_cast<float>((params.accentColor >> 8)  & 0xFF) / 255.0f;
    const float accB  = static_cast<float>((params.accentColor)       & 0xFF) / 255.0f;

    const float scale          = std::max(0.25f, params.scale);
    const float warp           = std::clamp(params.warp, 0.0f, 3.5f);
    const float sharp          = std::clamp(params.veinSharpness, 0.0f, 1.0f);
    const float veinStrength   = std::clamp(params.veinStrength, 0.0f, 1.5f);
    const float crossVeins     = std::clamp(params.crossVeins, 0.0f, 1.5f);
    const float accentStrength = std::clamp(params.accentStrength, 0.0f, 1.5f);
    const float cloudStrength  = std::clamp(params.cloudStrength, 0.0f, 1.0f);
    const float breccia        = std::clamp(params.breccia, 0.0f, 1.0f);
    const float translucency   = std::clamp(params.translucency, 0.0f, 1.0f);
    const float inclusions     = std::clamp(params.inclusions, 0.0f, 1.0f);
    const float macroGrad      = std::clamp(params.macroGradient, 0.0f, 1.0f);
    const float lightResp      = std::clamp(params.lightResponse, 0.0f, 1.0f);
    const float grainAmp       = std::clamp(params.grain, 0.0f, 0.08f);
    const uint32_t seed        = params.seed;

    const float rad = params.angleDeg * (kPi / 180.0f);
    const float cosA = std::cos(rad);
    const float sinA = std::sin(rad);

    // Anisotropy: elongated organic pillows for translucent veined marble, chunkier plates for breccia
    const float anisoX = 0.56f + 0.34f * breccia;
    const float anisoY = 1.42f - 0.32f * breccia;

    // Aspect-preserving normalized coordinates centered on the target region
    const float minDim = static_cast<float>(std::max(1, std::min(regW, regH)));
    const float invDim = scale / minDim;
    const float invRegW = 1.0f / static_cast<float>(std::max(1, regW));
    const float invRegH = 1.0f / static_cast<float>(std::max(1, regH));
    const float midX = static_cast<float>(rx0) + static_cast<float>(regW) * 0.5f;
    const float midY = static_cast<float>(ry0) + static_cast<float>(regH) * 0.5f;

    // Light source setup (falls back to gentle upper-left studio light if unset)
    const float lPosX = hasLightSource_ ? lightX_ : (static_cast<float>(rx0) + static_cast<float>(regW) * 0.35f);
    const float lPosY = hasLightSource_ ? lightY_ : (static_cast<float>(ry0) + static_cast<float>(regH) * 0.25f);
    const float lPosZ = hasLightSource_ ? std::max(lightZ_, minDim * 0.45f) : (minDim * 0.95f);
    const float lInten = hasLightSource_ ? std::clamp(lightIntensity_, 0.25f, 2.0f) : 1.0f;

    // Detect light vs dark stone matrix for tailored shading / milky translucency
    const float baseLum = baseR * 0.299f + baseG * 0.587f + baseB * 0.114f;
    const float veinLum = veinR * 0.299f + veinG * 0.587f + veinB * 0.114f;
    const float veinIsBright = (veinLum > baseLum + 0.08f) ? 1.0f : 0.0f;

    // 4-corner geological gradient anchors (subtle warm/cool/deep/luminous mineral zoning)
    const float tlR = (baseR * 0.80f + haloR * 0.20f) * 1.06f;
    const float tlG = (baseG * 0.84f + haloG * 0.16f) * 1.01f;
    const float tlB = (baseB * 0.90f + haloB * 0.10f) * 0.94f;

    const float trR = (baseR * 0.90f + haloR * 0.10f) * 0.95f;
    const float trG = (baseG * 0.84f + haloG * 0.16f) * 1.00f;
    const float trB = (baseB * 0.78f + haloB * 0.22f) * 1.06f;

    const float blR = baseR * 0.86f;
    const float blG = baseG * 0.86f;
    const float blB = baseB * 0.88f;

    const float brR = (baseR * 0.76f + haloR * 0.24f) * 1.07f;
    const float brG = (baseG * 0.76f + haloG * 0.24f) * 1.06f;
    const float brB = (baseB * 0.76f + haloB * 0.24f) * 1.05f;

    // Stage 1: Coarse 1/4-res prepass (16x fewer pixels) for expensive multi-octave warps,
    // milky clouding, multi-hue mineral drift, variable vein width, and subsurface buried veins.
    constexpr int kStep = 4;
    const int gw = (regW + kStep - 1) / kStep + 2;
    const int gh = (regH + kStep - 1) / kStep + 2;

    struct CoarseSample {
        float wx;
        float wy;
        float cloud;
        float widthMod;
        float mineralHue;
        float buried;
    };
    std::vector<CoarseSample> coarse(static_cast<size_t>(gw) * static_cast<size_t>(gh));

    #pragma omp parallel for schedule(static)
    for (int gy = 0; gy < gh; ++gy) {
        const float py = static_cast<float>(ry0 + gy * kStep) - midY;
        CoarseSample* row = coarse.data() + static_cast<size_t>(gy) * static_cast<size_t>(gw);
        for (int gx = 0; gx < gw; ++gx) {
            const float px = static_cast<float>(rx0 + gx * kStep) - midX;
            const float sx = (px * cosA - py * sinA) * invDim;
            const float sy = (px * sinA + py * cosA) * invDim;

            // 2-level nested geological domain warp
            const float wx1 = marbleFbm2D(sx * 0.72f + 1.7f, sy * 0.72f + 4.3f, 4, seed + 11u);
            const float wy1 = marbleFbm2D(sx * 0.72f + 8.3f, sy * 0.72f + 2.1f, 4, seed + 29u);

            const float wx2 = marbleFbm2D(sx * 1.55f + wx1 * 0.90f + 3.1f, sy * 1.55f + wy1 * 0.90f + 6.7f, 3, seed + 47u);
            const float wy2 = marbleFbm2D(sx * 1.55f + wx1 * 0.90f + 9.4f, sy * 1.55f + wy1 * 0.90f + 1.3f, 3, seed + 61u);

            const float totWx = wx1 * 0.74f + wx2 * 0.34f;
            const float totWy = wy1 * 0.74f + wy2 * 0.34f;

            // Broad milky calcite clouding
            const float cloud = std::clamp(
                0.5f + 0.60f * marbleFbm2D(sx * 1.05f + totWx * 0.85f + 5.4f, sy * 1.05f + totWy * 0.85f - 3.2f, 3, seed + 83u),
                0.0f, 1.0f);

            // Variable vein width & pinch/swell modulation along cracks
            const float widthMod = std::clamp(
                0.50f + 0.78f * marbleFbm2D(sx * 1.35f - totWy * 0.45f + 2.6f, sy * 1.35f + totWx * 0.45f + 7.9f, 3, seed + 101u),
                0.0f, 1.0f);

            // Multi-hue mineral drift (shifts veins between primary veinColor and accentColor)
            const float mineralHue = std::clamp(
                0.50f + 0.68f * marbleFbm2D(sx * 0.95f + totWx * 0.55f - 6.1f, sy * 0.95f + totWy * 0.55f + 4.8f, 2, seed + 119u),
                0.0f, 1.0f);

            // Subsurface "buried" veins (slightly offset deeper in crystal slab, soft-blurred)
            float buried = 0.0f;
            if (translucency > 0.01f) {
                const float bpx = (sx + totWx * warp * 0.88f + 0.11f) * anisoX;
                const float bpy = (sy + totWy * warp * 0.88f + 0.08f) * anisoY;
                const MarbleVoronoiResult bv = marbleVoronoi2D(bpx * 1.12f, bpy * 1.12f, 0.86f, seed + 137u);
                const float bSoft = 1.0f - marbleSmoothstep(0.0f, 0.24f + 0.14f * widthMod, bv.dEdge);
                buried = bSoft * bSoft;
            }

            row[gx] = {totWx, totWy, cloud, widthMod, mineralHue, buried};
        }
    }

    const float invStep = 1.0f / static_cast<float>(kStep);
    const float cr = cornerRadius_;
    const float cw = static_cast<float>(width_);
    const float ch = static_cast<float>(height_);

    // Cross-cutting late tectonic tension fracture rotation (~64 degrees from primary flow)
    constexpr float kTensCos = 0.43837115f;
    constexpr float kTensSin = 0.89879405f;

    // Stage 2: Full-resolution Voronoi clasts + jagged stylolites + tension cracks + physical lighting
    #pragma omp parallel for schedule(static)
    for (int py = ry0; py < ry1; ++py) {
        const float dy = static_cast<float>(py) - midY;
        const float vNorm = static_cast<float>(py - ry0) * invRegH;
        const float gyf = static_cast<float>(py - ry0) * invStep;
        const int gy0 = std::min(static_cast<int>(gyf), gh - 2);
        const float fy = gyf - static_cast<float>(gy0);
        const CoarseSample* cRow0 = coarse.data() + static_cast<size_t>(gy0) * static_cast<size_t>(gw);
        const CoarseSample* cRow1 = cRow0 + gw;

        uint8_t* dstRow = rgba_.data() + static_cast<size_t>(py * width_) * 4;

        for (int px = rx0; px < rx1; ++px) {
            float cornerCov = 1.0f;
            if (cr > 0.5f) {
                const float cx = static_cast<float>(px) + 0.5f;
                const float cy = static_cast<float>(py) + 0.5f;
                const float qx = std::abs(cx - cw * 0.5f) - (cw * 0.5f - cr);
                const float qy = std::abs(cy - ch * 0.5f) - (ch * 0.5f - cr);
                const float d = std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - cr;
                cornerCov = std::clamp(0.5f - d, 0.0f, 1.0f);
                if (cornerCov <= 0.0f) continue;
            }

            const float gxf = static_cast<float>(px - rx0) * invStep;
            const int gx0 = std::min(static_cast<int>(gxf), gw - 2);
            const float fx = gxf - static_cast<float>(gx0);

            const CoarseSample& s00 = cRow0[gx0];
            const CoarseSample& s10 = cRow0[gx0 + 1];
            const CoarseSample& s01 = cRow1[gx0];
            const CoarseSample& s11 = cRow1[gx0 + 1];

            const float w00 = (1.0f - fx) * (1.0f - fy);
            const float w10 = fx * (1.0f - fy);
            const float w01 = (1.0f - fx) * fy;
            const float w11 = fx * fy;

            const float totWx      = s00.wx * w00 + s10.wx * w10 + s01.wx * w01 + s11.wx * w11;
            const float totWy      = s00.wy * w00 + s10.wy * w10 + s01.wy * w01 + s11.wy * w11;
            const float cloud      = s00.cloud * w00 + s10.cloud * w10 + s01.cloud * w01 + s11.cloud * w11;
            const float widthMod   = s00.widthMod * w00 + s10.widthMod * w10 + s01.widthMod * w01 + s11.widthMod * w11;
            const float mineralHue = s00.mineralHue * w00 + s10.mineralHue * w10 + s01.mineralHue * w01 + s11.mineralHue * w11;
            const float buried     = s00.buried * w00 + s10.buried * w10 + s01.buried * w01 + s11.buried * w11;

            const float dx = static_cast<float>(px) - midX;
            const float sx = (dx * cosA - dy * sinA) * invDim;
            const float sy = (dx * sinA + dy * cosA) * invDim;

            // High-frequency geological jaggedness (gives authentic crinkled stylolite & shattered rock edges)
            const float pxBase = sx + totWx * warp * 0.72f;
            const float pyBase = sy + totWy * warp * 0.72f;
            const float jag1 = marbleGradNoise2D(pxBase * 5.8f, pyBase * 5.8f, seed + 151u);
            const float jag2 = marbleGradNoise2D(pxBase * 14.5f + 4.1f, pyBase * 14.5f - 2.7f, seed + 173u);
            const float jx = jag1 * 0.085f + jag2 * 0.026f;
            const float jy = marbleGradNoise2D(pxBase * 5.8f + 9.3f, pyBase * 5.8f - 5.1f, seed + 191u) * 0.085f - jag2 * 0.024f;

            // 1. Primary warped Voronoi clast/pillow network (ZERO periodic sine waves!)
            const float vx = (sx + totWx * warp * 0.85f + jx) * anisoX;
            const float vy = (sy + totWy * warp * 0.85f + jy) * anisoY;
            const MarbleVoronoiResult vor = marbleVoronoi2D(vx * 1.15f, vy * 1.15f, 0.88f, seed + 137u);

            // Per-clast rock fragment tone & warmth (strong on breccia like Rosso Levanto, subtle on Rosa/Carrara)
            const float clastContrast = 0.04f + 0.24f * breccia;
            const float clastTone = 1.0f + (vor.cellId1 - 0.5f) * 2.0f * clastContrast;
            const float clastWarm = (vor.cellId2 - 0.5f) * (0.025f + 0.075f * breccia);
            // Occasional markedly darker embedded rock fragments in breccia (like the dark umber clasts in Rosso Levanto)
            const float darkClast = (breccia > 0.25f) ? (marbleSmoothstep(0.76f, 0.94f, vor.cellId1) * breccia * 0.34f) : 0.0f;

            // Variable-width crack/stylolite profile: pinches to razor hairlines, swells at intersections & pockets
            const float pocketBoost = (1.0f - marbleSmoothstep(0.04f, 0.28f, vor.dTriple)) * (0.045f + 0.065f * breccia);
            const float baseCrackW = (0.012f + (1.0f - sharp) * 0.042f) * (0.35f + 1.35f * widthMod) + pocketBoost * widthMod;
            const float crackEdge = std::max(0.004f, baseCrackW);
            const float primaryCore = (1.0f - marbleSmoothstep(crackEdge * 0.25f, crackEdge * 1.15f, vor.dEdge)) * veinStrength;

            // Soft mineral halo flanking the primary crack/stylolite
            const float haloW = crackEdge * (2.6f + 2.4f * (1.0f - breccia)) + 0.025f;
            const float primaryHalo = (1.0f - marbleSmoothstep(crackEdge * 0.4f, haloW, vor.dEdge)) * (0.45f + 0.35f * widthMod) * veinStrength;

            // Thin dark pressure-solution rim hugging bright calcite cracks (seen clearly in brecciated red marble!)
            const float darkRim = veinIsBright * breccia *
                marbleSmoothstep(crackEdge * 0.65f, crackEdge * 1.25f, vor.dEdge) *
                (1.0f - marbleSmoothstep(crackEdge * 1.25f, crackEdge * 2.6f, vor.dEdge)) *
                (0.35f + 0.45f * widthMod);

            // 2. Long, sharp late-stage tectonic tension fractures cutting across clasts (lightly warped)
            float tensionVein = 0.0f;
            float tensionHalo = 0.0f;
            if (crossVeins > 0.001f) {
                const float tx = (sx * kTensCos - sy * kTensSin) + totWx * warp * 0.26f + jx * 0.42f;
                const float ty = (sx * kTensSin + sy * kTensCos) + totWy * warp * 0.26f + jy * 0.42f;
                // Two non-periodic tension fault planes via stretched noise zero-crossings
                const float fA = std::abs(marbleGradNoise2D(tx * 1.65f + 3.4f, ty * 0.58f - 1.9f, seed + 211u));
                const float fB = std::abs(marbleGradNoise2D(tx * 0.62f - 7.1f, ty * 1.95f + 5.2f, seed + 233u));
                const float fMin = std::min(fA, fB);
                const float tW = (0.011f + (1.0f - sharp) * 0.022f) * (0.45f + 0.95f * (1.0f - widthMod * 0.5f));
                const float tMask = 0.35f + 0.65f * marbleSmoothstep(0.18f, 0.78f, cloud);
                tensionVein = (1.0f - marbleSmoothstep(tW * 0.2f, tW, fMin)) * crossVeins * tMask;
                tensionHalo = (1.0f - marbleSmoothstep(tW * 0.5f, tW * 3.2f, fMin)) * crossVeins * 0.38f * tMask;
            }

            // 3. Base stone matrix + clast tone + translucent pillow highlights + buried subsurface veins
            const float shade = clastTone * (1.0f - darkClast) * (1.0f + (cloud - 0.5f) * cloudStrength * 0.26f);
            float r = baseR * shade + clastWarm;
            float g = baseG * shade + clastWarm * 0.35f;
            float b = baseB * shade - clastWarm * 0.55f;

            // Milky translucent calcite pillow glow (for soft stones like Rosa Portogallo & Carrara)
            if (translucency > 0.01f) {
                const float pillow = marbleSmoothstep(0.12f, 0.58f, vor.dEdge) * marbleSmoothstep(0.32f, 0.85f, cloud);
                const float milky = pillow * translucency * (0.16f + 0.16f * (1.0f - breccia));
                const float milkR = std::min(1.0f, baseR * 0.55f + 0.45f);
                const float milkG = std::min(1.0f, baseG * 0.55f + 0.45f);
                const float milkB = std::min(1.0f, baseB * 0.55f + 0.44f);
                r = r * (1.0f - milky) + milkR * milky;
                g = g * (1.0f - milky) + milkG * milky;
                b = b * (1.0f - milky) + milkB * milky;

                // Soft subsurface "buried" vein shadow visible through translucent calcite
                const float buriedT = buried * translucency * (0.34f * (1.0f - breccia * 0.55f));
                const float burR = haloR * 0.72f + veinR * 0.28f;
                const float burG = haloG * 0.72f + veinG * 0.28f;
                const float burB = haloB * 0.72f + veinB * 0.28f;
                r = r * (1.0f - buriedT) + burR * buriedT;
                g = g * (1.0f - buriedT) + burG * buriedT;
                b = b * (1.0f - buriedT) + burB * buriedT;
            }

            // Multi-hue mineral color for veins & halos (natural transitions e.g. rose -> ochre -> olive-grey)
            const float hueMix = std::clamp(mineralHue * accentStrength * 0.85f, 0.0f, 0.85f);
            const float effVeinR = veinR * (1.0f - hueMix) + accR * hueMix;
            const float effVeinG = veinG * (1.0f - hueMix) + accG * hueMix;
            const float effVeinB = veinB * (1.0f - hueMix) + accB * hueMix;

            const float haloTot = std::clamp(primaryHalo + tensionHalo, 0.0f, 0.82f);
            const float effHaloR = haloR * (1.0f - hueMix * 0.45f) + accR * (hueMix * 0.45f);
            const float effHaloG = haloG * (1.0f - hueMix * 0.45f) + accG * (hueMix * 0.45f);
            const float effHaloB = haloB * (1.0f - hueMix * 0.45f) + accB * (hueMix * 0.45f);
            r = r * (1.0f - haloTot) + effHaloR * haloTot;
            g = g * (1.0f - haloTot) + effHaloG * haloTot;
            b = b * (1.0f - haloTot) + effHaloB * haloTot;

            // Apply dark pressure-solution rim next to bright calcite veins
            if (darkRim > 0.001f) {
                const float rimKeep = 1.0f - darkRim * 0.52f;
                r *= rimKeep;
                g *= rimKeep;
                b *= rimKeep;
            }

            // Apply crisp surface veins & cross-cutting tension fractures
            const float veinTot = std::clamp(std::max(primaryCore, tensionVein * 0.96f), 0.0f, 1.0f);
            // Tension fractures stay crisper/purer veinColor; primary stylolites pick up multi-hue drift
            const float coreR = (tensionVein > primaryCore) ? veinR : effVeinR;
            const float coreG = (tensionVein > primaryCore) ? veinG : effVeinG;
            const float coreB = (tensionVein > primaryCore) ? veinB : effVeinB;
            r = r * (1.0f - veinTot) + coreR * veinTot;
            g = g * (1.0f - veinTot) + coreG * veinTot;
            b = b * (1.0f - veinTot) + coreB * veinTot;

            // 4. Natural mineral inclusions: clustered dark iron specks & pale calcite flecks
            if (inclusions > 0.001f) {
                const float cluster = marbleSmoothstep(0.32f, 0.78f, cloud);
                const float speckN = marbleGradNoise2D(pxBase * 24.0f + 1.3f, pyBase * 24.0f - 6.7f, seed + 257u);
                const float speckFine = marbleGradNoise2D(pxBase * 48.0f - 4.2f, pyBase * 48.0f + 3.9f, seed + 271u);
                const float darkSpeck = marbleSmoothstep(0.62f, 0.86f, speckN * 0.65f + speckFine * 0.50f) * cluster * inclusions * (1.0f - veinTot * 0.8f);
                if (darkSpeck > 0.001f) {
                    const float dk = 1.0f - darkSpeck * 0.58f;
                    r *= dk; g *= dk; b *= dk;
                }
                if (breccia > 0.25f) {
                    const float paleSpeck = marbleSmoothstep(0.76f, 0.93f, -speckN * 0.7f + jag2 * 0.45f) * inclusions * breccia * (1.0f - veinTot);
                    if (paleSpeck > 0.001f) {
                        const float pk = paleSpeck * 0.55f;
                        r = r * (1.0f - pk) + veinR * pk;
                        g = g * (1.0f - pk) + veinG * pk;
                        b = b * (1.0f - pk) + veinB * pk;
                    }
                }
            }

            // 5. Subtle 4-corner geological slab gradient (organic macro drift, breaks flatness)
            if (macroGrad > 0.001f) {
                const float uNorm = static_cast<float>(px - rx0) * invRegW;
                const float gu = std::clamp(uNorm + totWx * 0.14f, 0.0f, 1.0f);
                const float gv = std::clamp(vNorm + totWy * 0.14f, 0.0f, 1.0f);
                const float gTopR = tlR + (trR - tlR) * gu;
                const float gTopG = tlG + (trG - tlG) * gu;
                const float gTopB = tlB + (trB - tlB) * gu;
                const float gBotR = blR + (brR - blR) * gu;
                const float gBotG = blG + (brG - blG) * gu;
                const float gBotB = blB + (brB - blB) * gu;
                const float gr = gTopR + (gBotR - gTopR) * gv;
                const float gg = gTopG + (gBotG - gTopG) * gv;
                const float gb = gTopB + (gBotB - gTopB) * gv;
                const float gwgt = macroGrad * (1.0f - veinTot * 0.55f);
                r = r * (1.0f - gwgt) + gr * gwgt;
                g = g * (1.0f - gwgt) + gg * gwgt;
                b = b * (1.0f - gwgt) + gb * gwgt;
            }

            // 6. Physical light-source interaction:
            //    - Subsurface light scatter in open calcite matrix
            //    - Light absorption in dark mineral seams/stylolites
            //    - Micro-bevel catchlight along Voronoi fracture edges toward light source
            if (lightResp > 0.001f) {
                const float lvx = lPosX - static_cast<float>(px);
                const float lvy = lPosY - static_cast<float>(py);
                const float lDistSq = lvx * lvx + lvy * lvy + lPosZ * lPosZ;
                const float invLDist = 1.0f / std::max(1.0f, std::sqrt(lDistSq));
                const float ldx = lvx * invLDist;
                const float ldy = lvy * invLDist;
                const float ldz = lPosZ * invLDist; // cos(incidence) to flat slab

                // Broad radial subsurface glow under the light + gentle falloff away from it
                const float sssGlow = (ldz - 0.68f) * (0.20f + 0.22f * translucency) * lightResp * lInten;
                // Dark mineral veins absorb light; bright calcite crystals reflect slightly more
                const float matReflect = (veinIsBright > 0.5f)
                    ? (1.0f + veinTot * 0.06f * lightResp)
                    : (1.0f - veinTot * 0.08f * lightResp);
                const float lightMul = std::clamp((1.0f + sssGlow) * matReflect, 0.78f, 1.24f);
                r *= lightMul;
                g *= lightMul;
                b *= lightMul;

                // Subtle micro-bevel along clast/fracture walls (rotated back from slab space to screen space)
                const float bevelBand = marbleSmoothstep(crackEdge * 0.2f, crackEdge * 1.1f, vor.dEdge) *
                                        (1.0f - marbleSmoothstep(crackEdge * 1.1f, crackEdge * 3.0f, vor.dEdge));
                if (bevelBand > 0.001f) {
                    const float scrEx = vor.edgeDirX * cosA + vor.edgeDirY * sinA;
                    const float scrEy = -vor.edgeDirX * sinA + vor.edgeDirY * cosA;
                    const float bevelDot = (scrEx * ldx + scrEy * ldy) * bevelBand * (0.045f + 0.055f * breccia) * lightResp * lInten;
                    r += bevelDot;
                    g += bevelDot;
                    b += bevelDot;
                }
            }

            // 7. Multi-scale crystalline stone grain (soft 2-4px calcite facets + 1px mineral grit)
            if (grainAmp > 0.0001f) {
                const float pxF = static_cast<float>(px);
                const float pyF = static_cast<float>(py);
                const float facet = marbleGradNoise2D(pxF * 0.22f, pyF * 0.22f, seed + 281u) * 0.60f +
                                    marbleGradNoise2D(pxF * 0.52f + 11.3f, pyF * 0.52f - 7.7f, seed + 293u) * 0.40f;
                const uint32_t ghHash = marbleHashU32(px, py, seed + 251u);
                const float grit = (static_cast<float>(ghHash & 0xFFFFu) / 65535.0f - 0.5f) * 2.0f;
                const float chroma = (static_cast<float>((ghHash >> 16) & 0xFFFFu) / 65535.0f - 0.5f) * 0.35f;
                const float totalGrain = (facet * 0.62f + grit * 0.52f) * grainAmp;
                r += totalGrain + chroma * grainAmp * 0.45f;
                g += totalGrain;
                b += totalGrain - chroma * grainAmp * 0.45f;
            }

            const float outA = baseA * cornerCov;
            uint8_t* dst = dstRow + static_cast<size_t>(px) * 4;
            if (outA >= 0.999f) {
                dst[0] = static_cast<uint8_t>(std::clamp(r * 255.0f, 0.0f, 255.0f));
                dst[1] = static_cast<uint8_t>(std::clamp(g * 255.0f, 0.0f, 255.0f));
                dst[2] = static_cast<uint8_t>(std::clamp(b * 255.0f, 0.0f, 255.0f));
                dst[3] = 255;
            } else {
                const float invA = 1.0f - outA;
                const float dr = static_cast<float>(dst[0]) / 255.0f;
                const float dg = static_cast<float>(dst[1]) / 255.0f;
                const float db = static_cast<float>(dst[2]) / 255.0f;
                const float da = static_cast<float>(dst[3]) / 255.0f;
                dst[0] = static_cast<uint8_t>(std::clamp((r * outA + dr * invA) * 255.0f, 0.0f, 255.0f));
                dst[1] = static_cast<uint8_t>(std::clamp((g * outA + dg * invA) * 255.0f, 0.0f, 255.0f));
                dst[2] = static_cast<uint8_t>(std::clamp((b * outA + db * invA) * 255.0f, 0.0f, 255.0f));
                dst[3] = static_cast<uint8_t>(std::clamp((outA + da * invA) * 255.0f, 0.0f, 255.0f));
            }
        }
    }
}

void CardCanvas::drawVectorPath(const std::string& pathD, float cx, float cy, float scale, uint32_t color) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, pathD, cx, cy, scale, color]() { drawVectorPath(pathD, cx, cy, scale, color); });
    }
    std::string hex = formatColorHex(color);
    std::ostringstream ss;
    ss << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_ << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    ss << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
       << " " << state_.tx << " " << state_.ty << ")'>";
    ss << "<g transform='translate(" << cx << " " << cy << ") scale(" << scale << ")'>";
    ss << "<path d='" << pathD << "' fill='" << hex << "'/>";
    ss << "</g></g></svg>";
    rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
}

void CardCanvas::drawText(const std::string& text, float x, float y, float size, uint32_t color,
                          const std::string& align, const std::string& font) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, text, x, y, size, color, align, font]() {
            drawText(text, x, y, size, color, align, font);
        });
    }
    if (text.empty() || size <= 0.0f) return;
    if (color == 0) color = 0xFF1A1A1A;

    std::string fontLower;
    fontLower.reserve(font.size());
    for (char c : font) fontLower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    const bool useCondensed = (fontLower == "condensed" || fontLower == "condensed7" || fontLower == "pixel_condensed" || fontLower == "pixel");

    std::string hex = formatColorHex(color);
    std::ostringstream pathD;

    if (useCondensed) {
        const float pxScale = size / static_cast<float>(eatsbits::ui::blitfont::kCondensed7Height);
        const float totalW = eatsbits::ui::blitfont::measureWidth(text, pxScale);

        float startX = x;
        if (align == "center") {
            startX = x - totalW * 0.5f;
        } else if (align == "right") {
            startX = x - totalW;
        }

        float penX = startX;
        for (char ch : text) {
            const auto& g = eatsbits::ui::blitfont::condensedGlyph(ch);
            const int gw = static_cast<int>(g.width);
            if (ch != ' ') {
                for (int row = 0; row < 8; ++row) {
                    const uint8_t rowBits = g.rows[row];
                    if (rowBits == 0u) continue;
                    int col = 0;
                    while (col < gw) {
                        if (((rowBits >> (gw - 1 - col)) & 1u) == 0u) {
                            ++col;
                            continue;
                        }
                        const int runStart = col;
                        while (col < gw && (((rowBits >> (gw - 1 - col)) & 1u) != 0u)) {
                            ++col;
                        }
                        const float px = penX + static_cast<float>(runStart) * pxScale;
                        const float py = y + static_cast<float>(row) * pxScale;
                        const float pw = static_cast<float>(col - runStart) * pxScale;
                        pathD << "M " << px << " " << py
                              << " h " << pw << " v " << pxScale << " h " << -pw << " Z ";
                    }
                }
            }
            penX += static_cast<float>(gw + 1) * pxScale;
        }
    } else {
        using namespace eatsbits::ui::glyph;
        const float charH = static_cast<float>(kTerminusGlyphH);
        const float charAdvance = static_cast<float>(kTerminusGlyphW) + 0.5f;
        const float scale = size / charH;
        const float totalW = static_cast<float>(text.size()) * charAdvance * scale;

        float startX = x;
        if (align == "center") {
            startX = x - totalW * 0.5f;
        } else if (align == "right") {
            startX = x - totalW;
        }

        for (size_t ci = 0; ci < text.size(); ++ci) {
            const int ch = static_cast<int>(static_cast<unsigned char>(text[ci]));
            if (ch <= kTerminusFirstChar || ch > kTerminusLastChar) continue;
            const int idx = ch - kTerminusFirstChar;
            const int cellCol = idx % kTerminusCols;
            const int cellRow = idx / kTerminusCols;
            const int originX = cellCol * kTerminusCellW + kTerminusPad;
            const int originY = cellRow * kTerminusCellH + kTerminusPad;
            const float gx = startX + static_cast<float>(ci) * charAdvance * scale;

            for (int row = 0; row < kTerminusGlyphH; ++row) {
                const int atlasY = originY + row;
                int col = 0;
                while (col < kTerminusGlyphW) {
                    const int pxIdx = atlasY * kTerminusAtlasW + (originX + col);
                    const uint8_t packed = kTerminusAtlas4Bit[pxIdx / 2];
                    const uint8_t nibble = (pxIdx & 1) ? (packed >> 4) : (packed & 0x0Fu);
                    if (nibble < 7u) {
                        ++col;
                        continue;
                    }
                    const int runStart = col;
                    while (col < kTerminusGlyphW) {
                        const int rIdx = atlasY * kTerminusAtlasW + (originX + col);
                        const uint8_t rPacked = kTerminusAtlas4Bit[rIdx / 2];
                        const uint8_t rNibble = (rIdx & 1) ? (rPacked >> 4) : (rPacked & 0x0Fu);
                        if (rNibble < 7u) break;
                        ++col;
                    }
                    const float px = gx + static_cast<float>(runStart) * scale;
                    const float py = y + static_cast<float>(row) * scale;
                    const float pw = static_cast<float>(col - runStart) * scale;
                    pathD << "M " << px << " " << py
                          << " h " << pw << " v " << scale << " h " << -pw << " Z ";
                }
            }
        }
    }

    std::ostringstream ss;
    ss << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
       << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    ss << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
       << " " << state_.tx << " " << state_.ty << ")'>";
    ss << "<path d='" << pathD.str() << "' fill='" << hex << "'/>";
    ss << "</g></svg>";

    rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
}

void CardCanvas::drawRank(const std::string& rank, float x, float y, float size, uint32_t color) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, rank, x, y, size, color]() { drawRank(rank, x, y, size, color); });
    }
    if (rank.empty()) return;
    auto glyph = getClassicRankGlyph(rank);
    if (glyph.path.empty()) return;

    if (color == 0) color = 0xFF1A1A1A;

    float aspect = glyph.width / glyph.height;
    float drawH = size;
    float drawW = size * aspect;

    std::string hex = formatColorHex(color);
    std::ostringstream ss;
    ss << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
       << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    ss << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
       << " " << state_.tx << " " << state_.ty << ")'>";
    ss << "<g transform='translate(" << x << " " << y << ") scale(" << (drawW / glyph.width) << " " << (drawH / glyph.height)
       << ") translate(" << (-glyph.minX - glyph.width * 0.5f) << " " << (-glyph.minY - glyph.height * 0.5f) << ")'>";
    ss << "<path d='" << glyph.path << "' fill='" << hex << "'/>";
    ss << "</g></g></svg>";

    rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
}

void CardCanvas::drawSuit(Suit suit, float cx, float cy, float size, uint32_t color) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, suit, cx, cy, size, color]() { drawSuit(suit, cx, cy, size, color); });
    }
    std::string_view path;
    switch (suit) {
        case Suit::Spades:   path = kClassicSuitPathSpades; break;
        case Suit::Hearts:   path = kClassicSuitPathHearts; break;
        case Suit::Clubs:    path = kClassicSuitPathClubs; break;
        case Suit::Diamonds: path = kClassicSuitPathDiamonds; break;
    }
    if (color == 0) {
        color = (suit == Suit::Hearts || suit == Suit::Diamonds) ? 0xFFCC0000 : 0xFF1A1A1A;
    }
    drawVectorPath(std::string(path), cx, cy, size * 0.5f, color);
}

void CardCanvas::beginSymmetry(bool mirrorX, bool mirrorY) {
    symmetryActive_ = true;
    symmetryMirrorX_ = mirrorX;
    symmetryMirrorY_ = mirrorY;
    radialSymmetryNFold_ = 0;
    symmetryQueue_.clear();
}

void CardCanvas::endSymmetry() {
    if (!symmetryActive_) return;
    symmetryActive_ = false;

    auto ops = std::move(symmetryQueue_);
    symmetryQueue_.clear();

    for (const auto& op : ops) op();

    if (symmetryMirrorX_) {
        push();
        translate(static_cast<float>(width_), 0.0f);
        flipX();
        for (const auto& op : ops) op();
        pop();
    }
    if (symmetryMirrorY_) {
        push();
        translate(0.0f, static_cast<float>(height_));
        flipY();
        for (const auto& op : ops) op();
        pop();
    }
    if (symmetryMirrorX_ && symmetryMirrorY_) {
        push();
        translate(static_cast<float>(width_), static_cast<float>(height_));
        flipX();
        flipY();
        for (const auto& op : ops) op();
        pop();
    }
}

void CardCanvas::beginRadialSymmetry(int nFold, float cx, float cy, bool mirrorSectors) {
    symmetryActive_ = true;
    radialSymmetryNFold_ = std::clamp(nFold, 2, 64);
    radialSymmetryCx_ = (cx < 0.0f) ? (static_cast<float>(width_) * 0.5f) : cx;
    radialSymmetryCy_ = (cy < 0.0f) ? (static_cast<float>(height_) * 0.5f) : cy;
    radialSymmetryMirror_ = mirrorSectors;
    symmetryQueue_.clear();
}

void CardCanvas::endRadialSymmetry() {
    if (!symmetryActive_) return;
    symmetryActive_ = false;

    auto ops = std::move(symmetryQueue_);
    symmetryQueue_.clear();

    const int n = std::max(1, radialSymmetryNFold_);
    const float stepAngle = (2.0f * kPi) / static_cast<float>(n);
    for (int i = 0; i < n; ++i) {
        push();
        translate(radialSymmetryCx_, radialSymmetryCy_);
        rotate(static_cast<float>(i) * stepAngle);
        translate(-radialSymmetryCx_, -radialSymmetryCy_);
        for (const auto& op : ops) op();
        pop();

        if (radialSymmetryMirror_) {
            push();
            translate(radialSymmetryCx_, radialSymmetryCy_);
            rotate(static_cast<float>(i) * stepAngle);
            flipX();
            translate(-radialSymmetryCx_, -radialSymmetryCy_);
            for (const auto& op : ops) op();
            pop();
        }
    }
    radialSymmetryNFold_ = 0;
}

void CardCanvas::drawVolute(float cx, float cy, float radius, float turns, float angleStart,
                            uint32_t color, float width, const std::string& profile) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, cx, cy, radius, turns, angleStart, color, width, profile]() {
            drawVolute(cx, cy, radius, turns, angleStart, color, width, profile);
        });
    }

    if (radius <= 1.0f || turns <= 0.0f) return;

    const int steps = std::clamp(static_cast<int>(turns * 48.0f), 24, 256);
    const float totalAngle = turns * 2.0f * kPi;
    const float rMin = std::max(1.0f, radius * 0.12f);
    const float growthRate = std::log(radius / rMin);

    std::vector<std::pair<float, float>> leftEdge;
    std::vector<std::pair<float, float>> rightEdge;
    leftEdge.reserve(steps + 1);
    rightEdge.reserve(steps + 1);

    for (int i = 0; i <= steps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(steps);
        float theta = angleStart + t * totalAngle;
        float r = rMin * std::exp(growthRate * t);

        float w = width * (0.2f + 0.8f * std::pow(t, 0.7f));

        float cosT = std::cos(theta);
        float sinT = std::sin(theta);
        float px = cx + r * cosT;
        float py = cy + r * sinT;

        float dr = r * (growthRate / totalAngle);
        float tx = dr * cosT - r * sinT;
        float ty = dr * sinT + r * cosT;
        float tlen = std::hypot(tx, ty);
        if (tlen > 1e-4f) {
            tx /= tlen;
            ty /= tlen;
        } else {
            tx = -sinT;
            ty = cosT;
        }

        float nx = -ty;
        float ny = tx;

        leftEdge.push_back({px + nx * (w * 0.5f), py + ny * (w * 0.5f)});
        rightEdge.push_back({px - nx * (w * 0.5f), py - ny * (w * 0.5f)});
    }

    std::ostringstream path;
    path << "M " << leftEdge[0].first << " " << leftEdge[0].second;
    for (size_t i = 1; i < leftEdge.size(); ++i) {
        path << " L " << leftEdge[i].first << " " << leftEdge[i].second;
    }
    for (int i = static_cast<int>(rightEdge.size()) - 1; i >= 0; --i) {
        path << " L " << rightEdge[i].first << " " << rightEdge[i].second;
    }
    path << " Z";

    std::string hex = formatColorHex(color);
    std::ostringstream svg;
    svg << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
        << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    svg << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
        << " " << state_.tx << " " << state_.ty << ")'>";
    svg << "<path d='" << path.str() << "' fill='" << hex << "' stroke='" << hex << "' stroke-width='0.5'/>";

    if (profile == "fluted_ridge") {
        uint8_t a = (color >> 24) & 0xFF;
        uint8_t r = std::min(255, static_cast<int>(((color >> 16) & 0xFF) * 1.35f));
        uint8_t g = std::min(255, static_cast<int>(((color >> 8) & 0xFF) * 1.35f));
        uint8_t b = std::min(255, static_cast<int>((color & 0xFF) * 1.35f));
        uint32_t spineCol = (a << 24) | (r << 16) | (g << 8) | b;
        std::string spineHex = formatColorHex(spineCol);

        svg << "<path d='";
        for (size_t i = 0; i < leftEdge.size(); ++i) {
            float mx = (leftEdge[i].first + rightEdge[i].first) * 0.5f;
            float my = (leftEdge[i].second + rightEdge[i].second) * 0.5f;
            if (i == 0) svg << "M " << mx << " " << my;
            else svg << " L " << mx << " " << my;
        }
        svg << "' fill='none' stroke='" << spineHex << "' stroke-width='" << std::max(0.7f, width * 0.28f) << "' stroke-linecap='round'/>";
    }

    svg << "</g></svg>";
    rasterizeVectorFragment(svg.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
}

void CardCanvas::drawAcanthus(float x1, float y1, float x2, float y2, int lobes,
                              const std::string& curlDir, uint32_t color,
                              uint32_t strokeColor, float strokeWidth) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, x1, y1, x2, y2, lobes, curlDir, color, strokeColor, strokeWidth]() {
            drawAcanthus(x1, y1, x2, y2, lobes, curlDir, color, strokeColor, strokeWidth);
        });
    }

    float dx = x2 - x1;
    float dy = y2 - y1;
    float len = std::hypot(dx, dy);
    if (len < 4.0f) return;

    float ux = dx / len;
    float uy = dy / len;
    float nx = -uy;
    float ny = ux;
    if (curlDir == "right") {
        nx = -nx;
        ny = -ny;
    }

    lobes = std::clamp(lobes, 2, 9);
    float bow = len * 0.18f;

    const int spineSteps = lobes * 6;
    std::vector<std::pair<float, float>> spine(spineSteps + 1);
    for (int i = 0; i <= spineSteps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(spineSteps);
        float arch = std::sin(t * kPi) * bow;
        spine[i] = {x1 + ux * (len * t) + nx * arch,
                    y1 + uy * (len * t) + ny * arch};
    }

    std::ostringstream path;
    path << "M " << spine[0].first << " " << spine[0].second;

    for (int l = 0; l < lobes; ++l) {
        float t0 = static_cast<float>(l) / static_cast<float>(lobes);
        float t1 = static_cast<float>(l + 1) / static_cast<float>(lobes);
        float tMid = (t0 + t1) * 0.5f;

        float lobeLen = len * (0.16f + 0.14f * std::sin(tMid * kPi));
        int idx0 = std::clamp(static_cast<int>(t0 * spineSteps), 0, spineSteps);
        int idx1 = std::clamp(static_cast<int>(t1 * spineSteps), 0, spineSteps);

        float baseX = spine[idx0].first;
        float baseY = spine[idx0].second;
        float nextX = spine[idx1].first;
        float nextY = spine[idx1].second;

        // Classical curved acanthus lobe with smooth swelling & hooked tip
        float tipX = baseX + ux * (len / static_cast<float>(lobes) * 0.9f) + nx * lobeLen;
        float tipY = baseY + uy * (len / static_cast<float>(lobes) * 0.9f) + ny * lobeLen;

        float cp1X = baseX + nx * (lobeLen * 0.85f) - ux * (lobeLen * 0.15f);
        float cp1Y = baseY + ny * (lobeLen * 0.85f) - uy * (lobeLen * 0.15f);
        path << " Q " << cp1X << " " << cp1Y << " " << tipX << " " << tipY;

        float cp2X = tipX - nx * (lobeLen * 0.4f) + ux * (lobeLen * 0.25f);
        float cp2Y = tipY - ny * (lobeLen * 0.4f) + uy * (lobeLen * 0.25f);
        path << " Q " << cp2X << " " << cp2Y << " " << nextX << " " << nextY;
    }

    path << " L " << spine.back().first << " " << spine.back().second;
    for (int i = spineSteps - 1; i >= 0; --i) {
        float t = static_cast<float>(i) / static_cast<float>(spineSteps);
        float innerOffset = len * 0.045f * std::sin(t * kPi);
        path << " L " << (spine[i].first - nx * innerOffset) << " " << (spine[i].second - ny * innerOffset);
    }
    path << " Z";

    std::string fillHex = formatColorHex(color);
    std::string strokeHex = strokeColor ? formatColorHex(strokeColor) : fillHex;

    std::ostringstream svg;
    svg << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
        << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    svg << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
        << " " << state_.tx << " " << state_.ty << ")'>";
    svg << "<path d='" << path.str() << "' fill='" << fillHex << "' stroke='" << strokeHex << "' stroke-width='" << strokeWidth << "' stroke-linejoin='round'/>";

    svg << "<path d='";
    for (size_t i = 0; i < spine.size(); ++i) {
        if (i == 0) svg << "M " << spine[i].first << " " << spine[i].second;
        else svg << " L " << spine[i].first << " " << spine[i].second;
    }
    svg << "' fill='none' stroke='" << strokeHex << "' stroke-width='" << std::max(0.8f, strokeWidth * 0.8f) << "' stroke-linecap='round'/>";

    svg << "</g></svg>";
    rasterizeVectorFragment(svg.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
}

void CardCanvas::repeatBeads(float inset, float radius, float spacing, uint32_t color) {
    if (radius <= 0.0f || spacing <= 1.0f) return;

    float x0 = inset;
    float x1 = static_cast<float>(width_) - inset;
    float y0 = inset;
    float y1 = static_cast<float>(height_) - inset;
    if (x1 <= x0 || y1 <= y0) return;

    float bw = x1 - x0;
    float bh = y1 - y0;
    int nx = std::max(2, static_cast<int>(std::round(bw / spacing)));
    int ny = std::max(2, static_cast<int>(std::round(bh / spacing)));
    float dx = bw / static_cast<float>(nx);
    float dy = bh / static_cast<float>(ny);

    uint8_t wa = static_cast<uint8_t>(((color >> 24) & 0xFF) * 0.45f);
    uint32_t wireCol = (wa << 24) | (color & 0x00FFFFFF);
    strokeRect(x0, y0, bw, bh, wireCol, 0.8f);

    std::string hex = formatColorHex(color);
    std::ostringstream ss;
    ss << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
       << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    ss << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
       << " " << state_.tx << " " << state_.ty << ")'>";

    float glintR = radius * 0.35f;
    float glintOff = radius * 0.3f;

    auto addBead = [&](float bx, float by) {
        ss << "<circle cx='" << bx << "' cy='" << by << "' r='" << radius << "' fill='" << hex << "'/>";
        ss << "<circle cx='" << (bx - glintOff) << "' cy='" << (by - glintOff) << "' r='" << glintR << "' fill='#FFFFFF' opacity='0.55'/>";
    };

    for (int i = 0; i <= nx; ++i) {
        float bx = x0 + static_cast<float>(i) * dx;
        addBead(bx, y0);
        addBead(bx, y1);
    }
    for (int j = 1; j < ny; ++j) {
        float by = y0 + static_cast<float>(j) * dy;
        addBead(x0, by);
        addBead(x1, by);
    }

    ss << "</g></svg>";
    rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
}

void CardCanvas::strokeCartouche(float cx, float cy, float rx, float ry,
                                 const std::string& style, uint32_t color, float lineWidth) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, cx, cy, rx, ry, style, color, lineWidth]() {
            strokeCartouche(cx, cy, rx, ry, style, color, lineWidth);
        });
    }

    if (rx <= 2.0f || ry <= 2.0f) return;

    std::string hex = formatColorHex(color);
    std::ostringstream path;

    if (style == "baroque_oval") {
        float tx = cx, ty = cy - ry;
        float bx = cx, by = cy + ry;
        float rxR = cx + rx, ryR = cy;
        float rxL = cx - rx, ryL = cy;
        float sX = rx * 0.72f;
        float sY = ry * 0.70f;

        path << "M " << tx << " " << ty
             << " C " << (cx + sX * 0.5f) << " " << ty << " " << (cx + sX) << " " << (cy - sY * 0.85f) << " " << rxR << " " << ryR
             << " C " << (cx + sX) << " " << (cy + sY * 0.85f) << " " << (cx + sX * 0.5f) << " " << by << " " << bx << " " << by
             << " C " << (cx - sX * 0.5f) << " " << by << " " << (cx - sX) << " " << (cy + sY * 0.85f) << " " << rxL << " " << ryL
             << " C " << (cx - sX) << " " << (cy - sY * 0.85f) << " " << (cx - sX * 0.5f) << " " << ty << " " << tx << " " << ty << " Z";
    } else {
        path << "M " << (cx - rx) << " " << (cy - ry + ry * 0.2f)
             << " Q " << cx << " " << (cy - ry * 1.15f) << " " << (cx + rx) << " " << (cy - ry + ry * 0.2f)
             << " Q " << (cx + rx * 1.15f) << " " << cy << " " << (cx + rx) << " " << (cy + ry - ry * 0.2f)
             << " Q " << cx << " " << (cy + ry * 1.15f) << " " << (cx - rx) << " " << (cy + ry - ry * 0.2f)
             << " Q " << (cx - rx * 1.15f) << " " << cy << " " << (cx - rx) << " " << (cy - ry + ry * 0.2f)
             << " Z";
    }

    std::ostringstream svg;
    svg << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
        << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    svg << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
        << " " << state_.tx << " " << state_.ty << ")'>";
    svg << "<path d='" << path.str() << "' fill='none' stroke='" << hex << "' stroke-width='" << lineWidth << "' stroke-linejoin='round'/>";
    svg << "</g></svg>";
    rasterizeVectorFragment(svg.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
}

void CardCanvas::drawOrnateSuit(Suit suit, float cx, float cy, float size, uint32_t bodyColor, uint32_t filigreeColor) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, suit, cx, cy, size, bodyColor, filigreeColor]() {
            drawOrnateSuit(suit, cx, cy, size, bodyColor, filigreeColor);
        });
    }

    if (bodyColor == 0) {
        bodyColor = (suit == Suit::Hearts || suit == Suit::Diamonds) ? 0xFFCC0000 : 0xFF1A1A1A;
    }
    if (filigreeColor == 0) {
        filigreeColor = 0xFFD4AF37;
    }

    drawSuit(suit, cx, cy, size, bodyColor);

    std::string filigreeHex = formatColorHex(filigreeColor);
    std::ostringstream ss;
    ss << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
       << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    ss << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
       << " " << state_.tx << " " << state_.ty << ")'>";
    ss << "<g transform='translate(" << cx << " " << cy << ") scale(" << (size * 0.5f) << ")'>";

    if (suit == Suit::Spades) {
        ss << "<path d='M 0 0.35 L 0 -0.55' stroke='" << filigreeHex << "' stroke-width='0.05' stroke-linecap='round'/>";
        ss << "<path d='M -0.12 -0.15 C -0.35 -0.3 -0.45 0.1 -0.18 0.25 C 0.0 0.35 -0.05 0.15 -0.12 0.05' fill='none' stroke='" << filigreeHex << "' stroke-width='0.04' stroke-linecap='round'/>";
        ss << "<path d='M 0.12 -0.15 C 0.35 -0.3 0.45 0.1 0.18 0.25 C 0.0 0.35 0.05 0.15 0.12 0.05' fill='none' stroke='" << filigreeHex << "' stroke-width='0.04' stroke-linecap='round'/>";
        ss << "<circle cx='0' cy='-0.12' r='0.06' fill='" << filigreeHex << "'/>";
    } else if (suit == Suit::Hearts) {
        ss << "<path d='M 0 0.45 C -0.2 0.2 -0.4 0.0 -0.25 -0.25 C -0.15 -0.38 -0.02 -0.28 -0.08 -0.15' fill='none' stroke='" << filigreeHex << "' stroke-width='0.04' stroke-linecap='round'/>";
        ss << "<path d='M 0 0.45 C 0.2 0.2 0.4 0.0 0.25 -0.25 C 0.15 -0.38 0.02 -0.28 0.08 -0.15' fill='none' stroke='" << filigreeHex << "' stroke-width='0.04' stroke-linecap='round'/>";
        ss << "<circle cx='0' cy='0.1' r='0.055' fill='" << filigreeHex << "'/>";
    } else if (suit == Suit::Diamonds) {
        ss << "<path d='M 0 -0.45 L 0.25 0 L 0 0.45 L -0.25 0 Z' fill='none' stroke='" << filigreeHex << "' stroke-width='0.045'/>";
        ss << "<circle cx='0' cy='0' r='0.08' fill='" << filigreeHex << "'/>";
        ss << "<path d='M 0 -0.25 L 0.12 0 L 0 0.25 L -0.12 0 Z' fill='none' stroke='" << filigreeHex << "' opacity='0.75'/>";
    } else if (suit == Suit::Clubs) {
        ss << "<circle cx='0' cy='-0.3' r='0.12' fill='none' stroke='" << filigreeHex << "' stroke-width='0.04'/>";
        ss << "<circle cx='-0.3' cy='0.15' r='0.11' fill='none' stroke='" << filigreeHex << "' stroke-width='0.04'/>";
        ss << "<circle cx='0.3' cy='0.15' r='0.11' fill='none' stroke='" << filigreeHex << "' stroke-width='0.04'/>";
        ss << "<path d='M -0.12 0.55 L 0 0.25 L 0.12 0.55' fill='none' stroke='" << filigreeHex << "' stroke-width='0.04' stroke-linecap='round'/>";
        ss << "<circle cx='0' cy='0.05' r='0.06' fill='" << filigreeHex << "'/>";
    }

    ss << "</g></g></svg>";
    rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
}

namespace {

void computeBaroquePalette(uint32_t primaryCol, uint32_t secondCol,
                           std::string& baseHex, std::string& deepHex, std::string& ridgeHex) {
    uint8_t a = static_cast<uint8_t>((primaryCol >> 24) & 0xFF);
    if (a == 0) a = 255;
    int r1 = static_cast<int>((primaryCol >> 16) & 0xFF);
    int g1 = static_cast<int>((primaryCol >> 8) & 0xFF);
    int b1 = static_cast<int>(primaryCol & 0xFF);
    float lum1 = (0.299f * r1 + 0.587f * g1 + 0.114f * b1) / 255.0f;

    int r2 = static_cast<int>((secondCol >> 16) & 0xFF);
    int g2 = static_cast<int>((secondCol >> 8) & 0xFF);
    int b2 = static_cast<int>(secondCol & 0xFF);
    float lum2 = (0.299f * r2 + 0.587f * g2 + 0.114f * b2) / 255.0f;

    uint32_t deepCol = 0;
    uint32_t ridgeCol = 0;

    auto makeDarker = [&](int r, int g, int b) -> uint32_t {
        int dr = std::clamp(static_cast<int>(r * 0.56f), 0, 255);
        int dg = std::clamp(static_cast<int>(g * 0.54f), 0, 255);
        int db = std::clamp(static_cast<int>(b * 0.50f), 0, 255);
        return (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(dr) << 16) |
               (static_cast<uint32_t>(dg) << 8) | static_cast<uint32_t>(db);
    };

    auto makeBrighter = [&](int r, int g, int b) -> uint32_t {
        int br = std::clamp(static_cast<int>(r * 1.28f + 30.0f), 0, 255);
        int bg = std::clamp(static_cast<int>(g * 1.26f + 26.0f), 0, 255);
        int bb = std::clamp(static_cast<int>(b * 1.20f + 20.0f), 0, 255);
        return (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(br) << 16) |
               (static_cast<uint32_t>(bg) << 8) | static_cast<uint32_t>(bb);
    };

    if (secondCol != 0 && lum2 < lum1 - 0.03f) {
        deepCol = (static_cast<uint32_t>(a) << 24) | (secondCol & 0x00FFFFFF);
        ridgeCol = makeBrighter(r1, g1, b1);
    } else if (secondCol != 0 && lum2 > lum1 + 0.03f) {
        deepCol = makeDarker(r1, g1, b1);
        ridgeCol = (static_cast<uint32_t>(a) << 24) | (secondCol & 0x00FFFFFF);
    } else {
        deepCol = makeDarker(r1, g1, b1);
        ridgeCol = makeBrighter(r1, g1, b1);
    }

    baseHex = formatColorHex((static_cast<uint32_t>(a) << 24) | (primaryCol & 0x00FFFFFF));
    deepHex = formatColorHex(deepCol);
    ridgeHex = formatColorHex(ridgeCol);
}

void separableBoxBlur(const std::vector<float>& src, std::vector<float>& dst,
                      std::vector<float>& tmp, int w, int h, int radius) {
    if (radius <= 0) {
        std::copy(src.begin(), src.begin() + static_cast<size_t>(w * h), dst.begin());
        return;
    }
    const float invWin = 1.0f / static_cast<float>(2 * radius + 1);

    // Horizontal pass
    for (int y = 0; y < h; ++y) {
        const float* rowIn = &src[static_cast<size_t>(y * w)];
        float* rowOut = &tmp[static_cast<size_t>(y * w)];
        float sum = rowIn[0] * static_cast<float>(radius + 1);
        for (int rx = 1; rx <= radius; ++rx) {
            sum += rowIn[std::min(w - 1, rx)];
        }
        for (int x = 0; x < w; ++x) {
            rowOut[x] = sum * invWin;
            int removeIdx = std::max(0, x - radius);
            int addIdx = std::min(w - 1, x + radius + 1);
            sum += rowIn[addIdx] - rowIn[removeIdx];
        }
    }

    // Vertical pass
    for (int x = 0; x < w; ++x) {
        float sum = tmp[x] * static_cast<float>(radius + 1);
        for (int ry = 1; ry <= radius; ++ry) {
            sum += tmp[static_cast<size_t>(std::min(h - 1, ry) * w + x)];
        }
        for (int y = 0; y < h; ++y) {
            dst[static_cast<size_t>(y * w + x)] = sum * invWin;
            int removeIdx = std::max(0, y - radius);
            int addIdx = std::min(h - 1, y + radius + 1);
            sum += tmp[static_cast<size_t>(addIdx * w + x)] - tmp[static_cast<size_t>(removeIdx * w + x)];
        }
    }
}

void separableTentBlur(const std::vector<float>& src, std::vector<float>& dst,
                       std::vector<float>& tmp, std::vector<float>& ping, int w, int h, int radius) {
    int r1 = std::max(1, (radius + 1) / 2);
    int r2 = std::max(1, radius - r1 + 1);
    separableBoxBlur(src, ping, tmp, w, h, r1);
    separableBoxBlur(ping, dst, tmp, w, h, r2);
}

void chamferDistance2Pass(const std::vector<float>& mask, std::vector<float>& dist, int w, int h, float maxCap) {
    const size_t total = static_cast<size_t>(w * h);
    for (size_t i = 0; i < total; ++i) {
        dist[i] = (mask[i] > 0.35f) ? maxCap * mask[i] : 0.0f;
    }
    // Forward pass (top-left to bottom-right)
    for (int y = 0; y < h; ++y) {
        size_t row = static_cast<size_t>(y * w);
        size_t rowUp = static_cast<size_t>(std::max(0, y - 1) * w);
        for (int x = 0; x < w; ++x) {
            float d = dist[row + x];
            if (d <= 0.0f) continue;
            if (x > 0) d = std::min(d, dist[row + x - 1] + 1.0f);
            if (y > 0) {
                d = std::min(d, dist[rowUp + x] + 1.0f);
                if (x > 0) d = std::min(d, dist[rowUp + x - 1] + 1.414f);
                if (x + 1 < w) d = std::min(d, dist[rowUp + x + 1] + 1.414f);
            }
            dist[row + x] = d;
        }
    }
    // Backward pass (bottom-right to top-left)
    for (int y = h - 1; y >= 0; --y) {
        size_t row = static_cast<size_t>(y * w);
        size_t rowDn = static_cast<size_t>(std::min(h - 1, y + 1) * w);
        for (int x = w - 1; x >= 0; --x) {
            float d = dist[row + x];
            if (d <= 0.0f) continue;
            if (x + 1 < w) d = std::min(d, dist[row + x + 1] + 1.0f);
            if (y + 1 < h) {
                d = std::min(d, dist[rowDn + x] + 1.0f);
                if (x + 1 < w) d = std::min(d, dist[rowDn + x + 1] + 1.414f);
                if (x > 0) d = std::min(d, dist[rowDn + x - 1] + 1.414f);
            }
            dist[row + x] = d;
        }
    }
}

} // namespace

void CardCanvas::drawBaroqueCorner(float x, float y, float size, uint32_t goldColor, uint32_t accentColor) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, x, y, size, goldColor, accentColor]() {
            drawBaroqueCorner(x, y, size, goldColor, accentColor);
        });
    }

    if (size <= 4.0f) return;
    if (goldColor == 0) goldColor = 0xFFD4AF37;
    if (accentColor == 0) accentColor = 0xFFFFF8DC;

    std::string goldHex, deepHex, accHex;
    computeBaroquePalette(goldColor, accentColor, goldHex, deepHex, accHex);

    const float prevElev = currentElevation_;
    const float prevBulge = currentBulge_;
    float scale = size / 100.0f;

    auto makeHeader = [&]() {
        std::ostringstream s;
        s << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
          << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
        s << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
          << " " << state_.tx << " " << state_.ty << ")'>";
        s << "<g transform='translate(" << x << " " << y << ") scale(" << scale << ")'>";
        return s.str();
    };
    const std::string header = makeHeader();

    // PASS 1 (Mid-Elevation Base Foliage, z = 0.62, bulge = 0.85):
    // Calyx base sheath, cascading border fronds, and diagonal inner acanthus plumes
    currentElevation_ = 0.62f;
    currentBulge_ = 0.85f;
    {
        std::ostringstream ss;
        ss << header;
        // 1. Broad Sculpted Acanthus Calyx Base Sheath
        ss << "<path d='M 4 108 C 2 48 16 14 54 6 C 86 -1 110 14 106 40 C 103 62 84 74 62 70 C 44 67 38 50 46 38 "
           << "C 32 46 26 70 22 108 Z' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='2.0' stroke-linejoin='round'/>";

        // 2. Cascading Vertical Acanthus Plumes
        ss << "<path d='M 10 26 C -4 38 -4 58 10 70 C 20 64 24 48 18 34 Z' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.6'/>";
        ss << "<path d='M 8 33 Q 2 50 11 64' fill='none' stroke='" << accHex << "' stroke-width='2.2' stroke-linecap='round'/>";

        ss << "<path d='M 10 54 C -5 68 -4 92 12 104 C 22 98 25 80 19 64 Z' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.6'/>";
        ss << "<path d='M 8 61 Q 2 80 12 97' fill='none' stroke='" << accHex << "' stroke-width='2.2' stroke-linecap='round'/>";

        ss << "<path d='M 9 84 C -4 102 -2 126 14 138 C 23 130 25 112 18 96 Z' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.6'/>";
        ss << "<path d='M 8 92 Q 3 112 13 130' fill='none' stroke='" << accHex << "' stroke-width='2.0' stroke-linecap='round'/>";

        // 3. Cascading Horizontal Acanthus Plumes
        ss << "<path d='M 28 12 C 40 -4 64 -4 76 12 C 68 21 52 23 36 18 Z' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.6'/>";
        ss << "<path d='M 34 10 Q 52 2 70 10' fill='none' stroke='" << accHex << "' stroke-width='2.2' stroke-linecap='round'/>";

        ss << "<path d='M 64 11 C 80 -4 104 -4 114 12 C 106 21 90 23 72 18 Z' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.6'/>";
        ss << "<path d='M 70 10 Q 90 2 108 10' fill='none' stroke='" << accHex << "' stroke-width='2.2' stroke-linecap='round'/>";

        // 4. Diagonal Inner Acanthus Fronds Sweeping Toward Medallion
        ss << "<path d='M 56 60 C 68 82 88 98 112 104 C 106 86 92 70 74 58 Z' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.6'/>";
        ss << "<path d='M 62 63 Q 84 84 105 98' fill='none' stroke='" << accHex << "' stroke-width='2.2' stroke-linecap='round'/>";

        ss << "<path d='M 30 50 C 40 72 56 90 78 102 C 70 86 56 70 42 52 Z' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.5'/>";
        ss << "<path d='M 35 55 Q 54 78 71 95' fill='none' stroke='" << accHex << "' stroke-width='1.9' stroke-linecap='round'/>";
        ss << "</g></g></svg>";
        rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
    }

    // PASS 2 (High-Relief Bulging Primary C-Scroll & Terminal Volute Bosses, z = 1.28, bulge = 1.52):
    // Bulges dramatically toward the camera and casts directional shadows onto the lower foliage!
    currentElevation_ = 1.28f;
    currentBulge_ = 1.52f;
    {
        std::ostringstream ss;
        ss << header;
        // Primary Fluted C-Scroll Volute Spine
        ss << "<path d='M 12 98 C 12 52 24 20 56 12 C 82 4 98 18 98 38 C 98 58 80 70 62 66 C 46 63 40 48 48 38 C 52 32 62 34 61 42' "
           << "fill='none' stroke='" << deepHex << "' stroke-width='8.2' stroke-linecap='round' stroke-linejoin='round'/>";
        ss << "<path d='M 12 98 C 12 52 24 20 56 12 C 82 4 98 18 98 38 C 98 58 80 70 62 66 C 46 63 40 48 48 38 C 52 32 62 34 61 42' "
           << "fill='none' stroke='" << goldHex << "' stroke-width='5.8' stroke-linecap='round' stroke-linejoin='round'/>";
        ss << "<path d='M 12 96 C 12 52 24 20 56 12 C 82 4 98 18 98 38 C 98 58 80 70 62 66 C 46 63 40 48 48 38' "
           << "fill='none' stroke='" << accHex << "' stroke-width='2.6' stroke-linecap='round'/>";

        // Bulbous Scroll-End Volute Knobs & Center Rosette Boss
        ss << "<circle cx='60' cy='44' r='7.2' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.7'/>";
        ss << "<circle cx='59' cy='43' r='3.6' fill='" << accHex << "'/>";
        ss << "<circle cx='12' cy='98' r='5.2' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.4'/>";
        ss << "<circle cx='11.5' cy='97' r='2.4' fill='" << accHex << "'/>";
        ss << "</g></g></svg>";
        rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
    }

    currentElevation_ = prevElev;
    currentBulge_ = prevBulge;
}

void CardCanvas::drawBaroqueCrest(float cx, float cy, float scale, uint32_t goldColor, uint32_t accentColor, bool flipY) {
    if (goldColor == 0) goldColor = 0xFFD4AF37;
    if (accentColor == 0) accentColor = 0xFFFFF8DC;

    std::string goldHex, deepHex, accHex;
    computeBaroquePalette(goldColor, accentColor, goldHex, deepHex, accHex);

    const float prevElev = currentElevation_;
    const float prevBulge = currentBulge_;
    float ySign = flipY ? -1.0f : 1.0f;

    std::ostringstream hdr;
    hdr << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
        << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    hdr << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
        << " " << state_.tx << " " << state_.ty << ")'>";
    hdr << "<g transform='translate(" << cx << " " << cy << ") scale(" << scale << " " << (scale * ySign) << ")'>";
    const std::string header = hdr.str();

    // PASS 1 (Mid-Relief Palmette Fan & Spear Finial, z = 0.66, bulge = 0.88)
    currentElevation_ = 0.66f;
    currentBulge_ = 0.88f;
    {
        std::ostringstream ss;
        ss << header;
        // 1. Broad Acanthus Crown Pediment Fan
        ss << "<path d='M 0 -4 C -16 -24 -38 -20 -46 -4 C -36 6 -18 6 0 0 C 18 6 36 6 46 -4 C 38 -20 16 -24 0 -4 Z' "
           << "fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.5' stroke-linejoin='round'/>";
        ss << "<path d='M -6 -6 Q -24 -16 -40 -4' fill='none' stroke='" << accHex << "' stroke-width='1.8' stroke-linecap='round'/>";
        ss << "<path d='M 6 -6 Q 24 -16 40 -4' fill='none' stroke='" << accHex << "' stroke-width='1.8' stroke-linecap='round'/>";

        // 2. Outward Flaring Secondary Palmette Lobes
        ss << "<path d='M 0 -10 C -12 -28 -28 -22 -24 -6 C -16 -2 -6 -6 0 -8 Z' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.4'/>";
        ss << "<path d='M 0 -10 C 12 -28 28 -22 24 -6 C 16 -2 6 -6 0 -8 Z' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.4'/>";
        ss << "<path d='M -3 -12 Q -14 -20 -20 -8' fill='none' stroke='" << accHex << "' stroke-width='1.6' stroke-linecap='round'/>";
        ss << "<path d='M 3 -12 Q 14 -20 20 -8' fill='none' stroke='" << accHex << "' stroke-width='1.6' stroke-linecap='round'/>";

        // 3. Center Fleur-de-lis / Palmette Spear Finial
        ss << "<path d='M 0 -32 C -9 -20 -8 -6 0 4 C 8 -6 9 -20 0 -32 Z' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.5'/>";
        ss << "<path d='M 0 -28 L 0 0' stroke='" << accHex << "' stroke-width='2.0' stroke-linecap='round'/>";
        ss << "</g></g></svg>";
        rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
    }

    // PASS 2 (High-Relief Bulging Crown Volutes & Bulbous Knobs, z = 1.28, bulge = 1.50)
    currentElevation_ = 1.28f;
    currentBulge_ = 1.50f;
    {
        std::ostringstream ss;
        ss << header;
        // 4. Dual Outward-Curling Fluted Volute Scrolls
        ss << "<path d='M 0 -3 C -16 -14 -38 -16 -48 -2 C -54 10 -46 26 -32 26 C -20 26 -14 14 -22 6 C -26 2 -34 5 -32 11' "
           << "fill='none' stroke='" << deepHex << "' stroke-width='6.4' stroke-linecap='round'/>";
        ss << "<path d='M 0 -3 C 16 -14 38 -16 48 -2 C 54 10 46 26 32 26 C 20 26 14 14 22 6 C 26 2 34 5 32 11' "
           << "fill='none' stroke='" << deepHex << "' stroke-width='6.4' stroke-linecap='round'/>";

        ss << "<path d='M 0 -3 C -16 -14 -38 -16 -48 -2 C -54 10 -46 26 -32 26 C -20 26 -14 14 -22 6 C -26 2 -34 5 -32 11' "
           << "fill='none' stroke='" << goldHex << "' stroke-width='4.5' stroke-linecap='round'/>";
        ss << "<path d='M 0 -3 C 16 -14 38 -16 48 -2 C 54 10 46 26 32 26 C 20 26 14 14 22 6 C 26 2 34 5 32 11' "
           << "fill='none' stroke='" << goldHex << "' stroke-width='4.5' stroke-linecap='round'/>";

        ss << "<path d='M -2 -4 C -16 -14 -38 -16 -48 -2 C -52 8 -46 22 -34 22' fill='none' stroke='" << accHex << "' stroke-width='2.0' stroke-linecap='round'/>";
        ss << "<path d='M 2 -4 C 16 -14 38 -16 48 -2 C 52 8 46 22 34 22' fill='none' stroke='" << accHex << "' stroke-width='2.0' stroke-linecap='round'/>";

        // 5. High-Bulge Bosses & Drop Pearl Pendants
        ss << "<circle cx='0' cy='5' r='5.4' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.4'/>";
        ss << "<circle cx='-0.5' cy='4.5' r='2.6' fill='" << accHex << "'/>";
        ss << "<circle cx='-32' cy='13' r='4.2' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.2'/>";
        ss << "<circle cx='-32.5' cy='12.5' r='2.0' fill='" << accHex << "'/>";
        ss << "<circle cx='32' cy='13' r='4.2' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.2'/>";
        ss << "<circle cx='31.5' cy='12.5' r='2.0' fill='" << accHex << "'/>";
        ss << "</g></g></svg>";
        rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
    }

    currentElevation_ = prevElev;
    currentBulge_ = prevBulge;
}

void CardCanvas::drawBaroqueCartouche(float cx, float cy, float rx, float ry, uint32_t goldColor, uint32_t accentColor, float lineWidth) {
    if (rx <= 4.0f || ry <= 4.0f) return;
    if (goldColor == 0) goldColor = 0xFFD4AF37;
    if (accentColor == 0) accentColor = 0xFFFFF8DC;

    std::string goldHex, deepHex, accHex;
    computeBaroquePalette(goldColor, accentColor, goldHex, deepHex, accHex);

    const float prevElev = currentElevation_;
    const float prevBulge = currentBulge_;

    std::ostringstream hdr;
    hdr << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
        << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    hdr << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
        << " " << state_.tx << " " << state_.ty << ")'>";
    hdr << "<g transform='translate(" << cx << " " << cy << ")'>";
    const std::string header = hdr.str();

    // PASS 1 (Mid-Elevation Acanthus Garland & Inner Molded Frame, z = 0.68, bulge = 0.90)
    currentElevation_ = 0.68f;
    currentBulge_ = 0.90f;
    {
        std::ostringstream ss;
        ss << header;

        auto drawQuadrantGarland = [&](float sxSign, float sySign) {
            ss << "<g transform='scale(" << sxSign << " " << sySign << ")'>";

            // Outer Secondary Acanthus Frond Tier
            ss << "<path d='M " << (rx * 0.32f) << " " << (-ry * 0.92f)
               << " C " << (rx * 0.56f) << " " << (-ry * 1.18f) << " " << (rx * 0.94f) << " " << (-ry * 1.00f) << " " << (rx * 0.80f) << " " << (-ry * 0.68f)
               << " C " << (rx * 0.64f) << " " << (-ry * 0.72f) << " " << (rx * 0.46f) << " " << (-ry * 0.82f) << " " << (rx * 0.32f) << " " << (-ry * 0.92f) << " Z' "
               << "fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.5' stroke-linejoin='round'/>";
            ss << "<path d='M " << (rx * 0.38f) << " " << (-ry * 0.92f)
               << " Q " << (rx * 0.68f) << " " << (-ry * 1.02f) << " " << (rx * 0.78f) << " " << (-ry * 0.72f) << "' "
               << "fill='none' stroke='" << accHex << "' stroke-width='2.0' stroke-linecap='round'/>";

            ss << "<path d='M " << (rx * 0.66f) << " " << (-ry * 0.72f)
               << " C " << (rx * 1.04f) << " " << (-ry * 0.78f) << " " << (rx * 1.26f) << " " << (-ry * 0.48f) << " " << (rx * 1.04f) << " " << (-ry * 0.24f)
               << " C " << (rx * 0.88f) << " " << (-ry * 0.36f) << " " << (rx * 0.76f) << " " << (-ry * 0.54f) << " " << (rx * 0.66f) << " " << (-ry * 0.72f) << " Z' "
               << "fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.5' stroke-linejoin='round'/>";
            ss << "<path d='M " << (rx * 0.72f) << " " << (-ry * 0.68f)
               << " Q " << (rx * 1.08f) << " " << (-ry * 0.58f) << " " << (rx * 1.02f) << " " << (-ry * 0.28f) << "' "
               << "fill='none' stroke='" << accHex << "' stroke-width='2.0' stroke-linecap='round'/>";

            // Primary Inner Acanthus Lobes Hugging the Cartouche Arch
            float ax1 = rx * 0.18f, ay1 = -ry * 0.96f;
            float ax2 = rx * 0.62f, ay2 = -ry * 0.74f;
            float ax3 = rx * 0.92f, ay3 = -ry * 0.34f;

            ss << "<path d='M " << ax1 << " " << ay1
               << " C " << (rx * 0.38f) << " " << (-ry * 1.10f) << " " << (rx * 0.70f) << " " << (-ry * 0.94f) << " " << ax2 << " " << ay2
               << " C " << (rx * 0.46f) << " " << (-ry * 0.76f) << " " << (rx * 0.30f) << " " << (-ry * 0.86f) << " " << ax1 << " " << ay1 << " Z' "
               << "fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.5' stroke-linejoin='round'/>";
            ss << "<path d='M " << (ax1 + 4.0f) << " " << (ay1 - 2.0f)
               << " Q " << (rx * 0.48f) << " " << (-ry * 0.96f) << " " << (ax2 - 2.0f) << " " << (ay2 - 1.0f) << "' "
               << "fill='none' stroke='" << accHex << "' stroke-width='2.1' stroke-linecap='round'/>";

            ss << "<path d='M " << (rx * 0.50f) << " " << (-ry * 0.80f)
               << " C " << (rx * 0.82f) << " " << (-ry * 0.82f) << " " << (rx * 1.10f) << " " << (-ry * 0.56f) << " " << ax3 << " " << ay3
               << " C " << (rx * 0.78f) << " " << (-ry * 0.44f) << " " << (rx * 0.64f) << " " << (-ry * 0.64f) << " " << (rx * 0.50f) << " " << (-ry * 0.80f) << " Z' "
               << "fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.5' stroke-linejoin='round'/>";
            ss << "<path d='M " << (rx * 0.56f) << " " << (-ry * 0.75f)
               << " Q " << (rx * 0.90f) << " " << (-ry * 0.64f) << " " << ax3 << " " << (ay3 - 2.0f) << "' "
               << "fill='none' stroke='" << accHex << "' stroke-width='2.1' stroke-linecap='round'/>";

            // Lower-waist acanthus plume approaching lateral clasp
            ss << "<path d='M " << (rx * 0.82f) << " " << (-ry * 0.46f)
               << " C " << (rx * 1.14f) << " " << (-ry * 0.38f) << " " << (rx * 1.20f) << " " << (-ry * 0.14f) << " " << (rx * 0.98f) << " " << (-ry * 0.06f)
               << " C " << (rx * 0.86f) << " " << (-ry * 0.16f) << " " << (rx * 0.80f) << " " << (-ry * 0.32f) << " " << (rx * 0.82f) << " " << (-ry * 0.46f) << " Z' "
               << "fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.5' stroke-linejoin='round'/>";
            ss << "<path d='M " << (rx * 0.88f) << " " << (-ry * 0.39f)
               << " Q " << (rx * 1.08f) << " " << (-ry * 0.24f) << " " << (rx * 0.97f) << " " << (-ry * 0.10f) << "' "
               << "fill='none' stroke='" << accHex << "' stroke-width='1.9' stroke-linecap='round'/>";
            ss << "</g>";
        };
        drawQuadrantGarland(1.0f, 1.0f);
        drawQuadrantGarland(-1.0f, 1.0f);
        drawQuadrantGarland(1.0f, -1.0f);
        drawQuadrantGarland(-1.0f, -1.0f);

        // Inner parallel molded frame with highlight & 28 beaded pearls
        float inRx = rx * 0.86f;
        float inRy = ry * 0.86f;
        float inSx = inRx * 0.72f;
        float inSy = inRy * 0.70f;
        std::ostringstream inArchPath;
        inArchPath << "M 0 " << -inRy
                   << " C " << (inSx * 0.5f) << " " << -inRy << " " << inSx << " " << (-inSy * 0.85f) << " " << inRx << " 0"
                   << " C " << inSx << " " << (inSy * 0.85f) << " " << (inSx * 0.5f) << " " << inRy << " 0 " << inRy
                   << " C " << (-inSx * 0.5f) << " " << inRy << " " << -inSx << " " << (inSy * 0.85f) << " " << -inRx << " 0"
                   << " C " << -inSx << " " << (-inSy * 0.85f) << " " << (-inSx * 0.5f) << " " << -inRy << " 0 " << -inRy << " Z";
        ss << "<path d='" << inArchPath.str() << "' fill='none' stroke='" << deepHex << "' stroke-width='" << (lineWidth * 1.3f) << "' stroke-linejoin='round'/>";
        ss << "<path d='" << inArchPath.str() << "' fill='none' stroke='" << accHex << "' stroke-width='" << (lineWidth * 0.55f) << "' stroke-linejoin='round'/>";

        constexpr int kPearlCount = 28;
        for (int p = 0; p < kPearlCount; ++p) {
            float angle = static_cast<float>(p) / static_cast<float>(kPearlCount) * 2.0f * kPi;
            float px = std::cos(angle) * (rx * 0.92f);
            float py = std::sin(angle) * (ry * 0.92f);
            ss << "<circle cx='" << px << "' cy='" << py << "' r='2.3' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='0.7'/>";
            ss << "<circle cx='" << (px - 0.5f) << "' cy='" << (py - 0.5f) << "' r='0.95' fill='" << accHex << "'/>";
        }
        ss << "</g></g></svg>";
        rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
    }

    // PASS 2 (High-Relief Bulging Outer Arch Torus, Lateral Wing C-Scrolls & Boss Knobs, z = 1.32, bulge = 1.55):
    // Bulges forward like the heavy sculpted gold C-scrolls in the reference image and casts deep shadows inward & outward!
    currentElevation_ = 1.32f;
    currentBulge_ = 1.55f;
    {
        std::ostringstream ss;
        ss << header;

        float tx = 0.0f, ty = -ry;
        float bx = 0.0f, by = ry;
        float rxR = rx, ryR = 0.0f;
        float rxL = -rx, ryL = 0.0f;
        float sX = rx * 0.72f;
        float sY = ry * 0.70f;

        std::ostringstream archPath;
        archPath << "M " << tx << " " << ty
                 << " C " << (sX * 0.5f) << " " << ty << " " << sX << " " << (-sY * 0.85f) << " " << rxR << " " << ryR
                 << " C " << sX << " " << (sY * 0.85f) << " " << (sX * 0.5f) << " " << by << " " << bx << " " << by
                 << " C " << (-sX * 0.5f) << " " << by << " " << -sX << " " << (sY * 0.85f) << " " << rxL << " " << ryL
                 << " C " << -sX << " " << (-sY * 0.85f) << " " << (-sX * 0.5f) << " " << ty << " " << tx << " " << ty << " Z";

        ss << "<path d='" << archPath.str() << "' fill='none' stroke='" << deepHex << "' stroke-width='" << (lineWidth * 2.6f) << "' stroke-linejoin='round'/>";
        ss << "<path d='" << archPath.str() << "' fill='none' stroke='" << goldHex << "' stroke-width='" << (lineWidth * 1.70f) << "' stroke-linejoin='round'/>";
        ss << "<path d='" << archPath.str() << "' fill='none' stroke='" << accHex << "' stroke-width='" << (lineWidth * 0.72f) << "' stroke-linejoin='round'/>";

        // Heavy Bulging Lateral C-Scroll Volutes & Bulbous Knobs flanking all 4 quadrants of the cartouche
        auto drawHighBulgeWingScrolls = [&](float sxSign, float sySign) {
            ss << "<g transform='scale(" << sxSign << " " << sySign << ")'>";
            // Sweeping outer C-scroll arch with bulbous scroll-eye knob
            std::ostringstream cScroll;
            cScroll << "M " << (rx * 0.52f) << " " << (-ry * 0.78f)
                    << " C " << (rx * 0.90f) << " " << (-ry * 0.84f) << " " << (rx * 1.22f) << " " << (-ry * 0.52f) << " " << (rx * 1.14f) << " " << (-ry * 0.20f)
                    << " C " << (rx * 1.08f) << " " << (-ry * 0.04f) << " " << (rx * 0.90f) << " " << (-ry * 0.06f) << " " << (rx * 0.92f) << " " << (-ry * 0.18f);
            ss << "<path d='" << cScroll.str() << "' fill='none' stroke='" << deepHex << "' stroke-width='" << (lineWidth * 2.3f) << "' stroke-linecap='round'/>";
            ss << "<path d='" << cScroll.str() << "' fill='none' stroke='" << goldHex << "' stroke-width='" << (lineWidth * 1.55f) << "' stroke-linecap='round'/>";
            ss << "<path d='" << cScroll.str() << "' fill='none' stroke='" << accHex << "' stroke-width='" << (lineWidth * 0.65f) << "' stroke-linecap='round'/>";

            // Bulbous terminal scroll-head bosses
            float kx1 = rx * 0.54f, ky1 = -ry * 0.77f;
            float kx2 = rx * 0.94f, ky2 = -ry * 0.17f;
            ss << "<circle cx='" << kx1 << "' cy='" << ky1 << "' r='" << (lineWidth * 1.55f) << "' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.2'/>";
            ss << "<circle cx='" << (kx1 - 0.6f) << "' cy='" << (ky1 - 0.6f) << "' r='" << (lineWidth * 0.72f) << "' fill='" << accHex << "'/>";
            ss << "<circle cx='" << kx2 << "' cy='" << ky2 << "' r='" << (lineWidth * 1.65f) << "' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.2'/>";
            ss << "<circle cx='" << (kx2 - 0.6f) << "' cy='" << (ky2 - 0.6f) << "' r='" << (lineWidth * 0.78f) << "' fill='" << accHex << "'/>";
            ss << "</g>";
        };
        drawHighBulgeWingScrolls(1.0f, 1.0f);
        drawHighBulgeWingScrolls(-1.0f, 1.0f);
        drawHighBulgeWingScrolls(1.0f, -1.0f);
        drawHighBulgeWingScrolls(-1.0f, -1.0f);

        // Lateral Waist Shell / Rosette Clasps at left and right
        auto drawClasp = [&](float xOff, float dir) {
            ss << "<g transform='translate(" << xOff << " 0) scale(" << dir << " 1)'>";
            ss << "<path d='M -6 -26 C 14 -18 22 -8 22 0 C 22 8 14 18 -6 26 C 2 12 2 -12 -6 -26 Z' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.5'/>";
            ss << "<path d='M -2 -16 Q 14 0 -2 16' fill='none' stroke='" << accHex << "' stroke-width='1.9' stroke-linecap='round'/>";
            ss << "<circle cx='7' cy='0' r='5.4' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.4'/>";
            ss << "<circle cx='6.5' cy='-0.5' r='2.5' fill='" << accHex << "'/>";
            ss << "</g>";
        };
        drawClasp(rx, 1.0f);
        drawClasp(-rx, -1.0f);

        ss << "</g></g></svg>";
        rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
    }

    currentElevation_ = prevElev;
    currentBulge_ = prevBulge;

    // 5. Top and bottom Crown Pediments
    drawBaroqueCrest(cx, cy - ry, std::min(rx, ry) * 0.46f, goldColor, accentColor, false);
    drawBaroqueCrest(cx, cy + ry, std::min(rx, ry) * 0.46f, goldColor, accentColor, true);
}

void CardCanvas::drawBaroqueSpade(float cx, float cy, float size, uint32_t bodyColor, uint32_t filigreeColor, uint32_t accentColor) {
    if (size <= 4.0f) return;
    if (bodyColor == 0) bodyColor = 0xFF14151A;
    if (filigreeColor == 0) filigreeColor = 0xFFD4AF37;
    if (accentColor == 0) accentColor = 0xFFFFF8DC;

    std::string bodyHex = formatColorHex(bodyColor);
    std::string filigreeHex, deepHex, accHex;
    computeBaroquePalette(filigreeColor, accentColor, filigreeHex, deepHex, accHex);

    const float prevElev = currentElevation_;
    const float prevBulge = currentBulge_;
    float scale = size / 200.0f;

    std::ostringstream hdr;
    hdr << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
        << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    hdr << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
        << " " << state_.tx << " " << state_.ty << ")'>";
    hdr << "<g transform='translate(" << cx << " " << cy << ") scale(" << scale << ")'>";
    const std::string header = hdr.str();

    // PASS 1 (Low-Elevation Spade Bevel Rim & Sunken Inner Sanctum Basin, z = 0.28, bulge = 0.58):
    // Sits visibly lower than the surrounding gold cartouche (z = 1.32) just like in the reference image!
    currentElevation_ = 0.28f;
    currentBulge_ = 0.58f;
    {
        std::ostringstream ss;
        ss << header;
        std::string spadePath =
            "M 0 -100 "
            "C 22 -62 65 -36 78 4 "
            "C 86 30 76 56 50 62 "
            "C 34 66 22 56 16 42 "
            "C 14 58 18 80 32 94 "
            "L -32 94 "
            "C -18 80 -14 58 -16 42 "
            "C -22 56 -34 66 -50 62 "
            "C -76 56 -86 30 -78 4 "
            "C -65 -36 -22 -62 0 -100 Z";

        ss << "<path d='" << spadePath << "' fill='" << bodyHex << "' stroke='" << deepHex << "' stroke-width='7.5' stroke-linejoin='round'/>";
        ss << "<path d='" << spadePath << "' fill='none' stroke='" << filigreeHex << "' stroke-width='4.8' stroke-linejoin='round'/>";
        ss << "<path d='" << spadePath << "' fill='none' stroke='" << accHex << "' stroke-width='1.8' stroke-linejoin='round'/>";

        std::string innerSpadePath =
            "M 0 -87 "
            "C 18 -53 54 -30 66 4 "
            "C 72 24 64 46 43 52 "
            "C 29 56 19 46 13 34 "
            "C 10 51 14 72 24 85 "
            "L -24 85 "
            "C -14 72 -10 51 -13 34 "
            "C -19 46 -29 56 -43 52 "
            "C -64 46 -72 24 -66 4 "
            "C -54 -30 -18 -53 0 -87 Z";
        ss << "<path d='" << innerSpadePath << "' fill='" << deepHex << "' stroke='" << deepHex << "' stroke-width='3.2' stroke-linejoin='round'/>";
        ss << "<path d='" << innerSpadePath << "' fill='none' stroke='" << filigreeHex << "' stroke-width='1.8' stroke-linejoin='round'/>";
        ss << "</g></g></svg>";
        rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
    }

    // PASS 2 (Carved Inner Filigree Scrollwork & Tree-of-Life Spine, z = 0.42, bulge = 0.74):
    // Raised relative to the sunken spade sanctum (0.28), yet still nestled below the gold cartouche (1.32)!
    currentElevation_ = 0.42f;
    currentBulge_ = 0.74f;
    {
        std::ostringstream ss;
        ss << header;

        // Central Tree of Life / Tiered Baroque Palmette Spine
        ss << "<path d='M 0 -80 L 0 42' stroke='" << deepHex << "' stroke-width='5.8' stroke-linecap='round'/>";
        ss << "<path d='M 0 -80 L 0 42' stroke='" << filigreeHex << "' stroke-width='3.6' stroke-linecap='round'/>";
        ss << "<path d='M 0 -80 L 0 42' stroke='" << accHex << "' stroke-width='1.5' stroke-linecap='round'/>";

        ss << "<path d='M 0 -82 C -10 -66 -9 -52 0 -44 C 9 -52 10 -66 0 -82 Z' fill='" << filigreeHex << "' stroke='" << deepHex << "' stroke-width='1.2'/>";
        ss << "<path d='M 0 -78 L 0 -48' stroke='" << accHex << "' stroke-width='1.6' stroke-linecap='round'/>";
        ss << "<path d='M 0 -50 C -13 -59 -24 -50 -19 -40 C -13 -38 -5 -42 0 -44 C 5 -42 13 -38 19 -40 C 24 -50 13 -59 0 -50 Z' fill='" << filigreeHex << "' stroke='" << deepHex << "' stroke-width='1.2'/>";
        ss << "<path d='M 0 -20 C -15 -31 -28 -22 -23 -10 C -15 -8 -6 -12 0 -14 C 6 -12 15 -8 23 -10 C 28 -22 15 -31 0 -20 Z' fill='" << filigreeHex << "' stroke='" << deepHex << "' stroke-width='1.2'/>";

        auto drawLobeScrollwork = [&](float xDir) {
            ss << "<g transform='scale(" << xDir << " 1)'>";

            ss << "<path d='M 4 -55 C 19 -57 36 -43 38 -26 C 31 -22 22 -30 18 -39 C 14 -45 8 -49 4 -55 Z' fill='" << filigreeHex << "' stroke='" << deepHex << "' stroke-width='1.2'/>";
            ss << "<path d='M 6 -52 Q 25 -47 34 -28' fill='none' stroke='" << accHex << "' stroke-width='1.5' stroke-linecap='round'/>";

            ss << "<path d='M 4 -35 C 29 -47 60 -25 60 7 C 60 35 35 47 16 33 C 26 35 43 25 45 5 C 47 -15 27 -31 4 -35 Z' "
               << "fill='" << filigreeHex << "' stroke='" << deepHex << "' stroke-width='1.3' stroke-linejoin='round'/>";

            ss << "<path d='M 24 -39 C 39 -43 54 -31 56 -16 C 47 -16 37 -25 24 -39 Z' fill='" << filigreeHex << "' stroke='" << deepHex << "' stroke-width='1.1'/>";
            ss << "<path d='M 28 -35 Q 43 -33 52 -18' fill='none' stroke='" << accHex << "' stroke-width='1.4' stroke-linecap='round'/>";

            ss << "<path d='M 51 -16 C 63 -4 65 16 55 30 C 48 19 48 3 51 -16 Z' fill='" << filigreeHex << "' stroke='" << deepHex << "' stroke-width='1.1'/>";
            ss << "<path d='M 53 -10 Q 59 8 53 24' fill='none' stroke='" << accHex << "' stroke-width='1.4' stroke-linecap='round'/>";

            ss << "<path d='M 2 -33 C 27 -45 57 -23 53 9 C 49 35 24 41 12 25 C 6 15 14 2 26 6 C 34 10 34 22 26 24 C 20 26 16 20 20 15' "
               << "fill='none' stroke='" << deepHex << "' stroke-width='5.2' stroke-linecap='round'/>";
            ss << "<path d='M 2 -33 C 27 -45 57 -23 53 9 C 49 35 24 41 12 25 C 6 15 14 2 26 6 C 34 10 34 22 26 24 C 20 26 16 20 20 15' "
               << "fill='none' stroke='" << filigreeHex << "' stroke-width='3.5' stroke-linecap='round'/>";
            ss << "<path d='M 4 -33 C 27 -44 56 -23 53 9 C 49 33 24 39 13 25 C 8 16 15 4 25 7' "
               << "fill='none' stroke='" << accHex << "' stroke-width='1.6' stroke-linecap='round'/>";
            ss << "<circle cx='23' cy='16' r='3.5' fill='" << filigreeHex << "' stroke='" << deepHex << "' stroke-width='1.0'/>";
            ss << "<circle cx='23' cy='16' r='1.7' fill='" << accHex << "'/>";

            ss << "<path d='M 14 31 C 22 45 38 49 48 41 C 54 35 50 25 42 27 C 36 29 38 37 44 36' "
               << "fill='none' stroke='" << filigreeHex << "' stroke-width='2.6' stroke-linecap='round'/>";
            ss << "<path d='M 16 33 C 22 43 36 47 46 40' fill='none' stroke='" << accHex << "' stroke-width='1.2' stroke-linecap='round'/>";

            ss << "<path d='M 4 38 C 8 56 12 72 22 83 L 8 83 C 6 68 4 52 4 38 Z' fill='" << filigreeHex << "' stroke='" << deepHex << "' stroke-width='1.1'/>";
            ss << "<path d='M 6 44 Q 10 66 18 81' fill='none' stroke='" << accHex << "' stroke-width='1.3' stroke-linecap='round'/>";

            ss << "</g>";
        };
        drawLobeScrollwork(1.0f);
        drawLobeScrollwork(-1.0f);

        ss << "<circle cx='0' cy='-33' r='4.8' fill='" << filigreeHex << "' stroke='" << deepHex << "' stroke-width='1.2'/>";
        ss << "<circle cx='0' cy='-33' r='2.2' fill='" << accHex << "'/>";
        ss << "<circle cx='0' cy='-3' r='5.2' fill='" << filigreeHex << "' stroke='" << deepHex << "' stroke-width='1.2'/>";
        ss << "<circle cx='0' cy='-3' r='2.4' fill='" << accHex << "'/>";
        ss << "<path d='M 0 12 C -6 26 -8 54 -10 81 L 10 81 C 8 54 6 26 0 12 Z' fill='" << filigreeHex << "' stroke='" << deepHex << "' stroke-width='1.1'/>";
        ss << "<path d='M 0 18 L 0 77' stroke='" << accHex << "' stroke-width='1.6' stroke-linecap='round'/>";
        ss << "<line x1='-24' y1='85' x2='24' y2='85' stroke='" << accHex << "' stroke-width='1.7' stroke-linecap='round'/>";

        ss << "</g></g></svg>";
        rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
    }

    currentElevation_ = prevElev;
    currentBulge_ = prevBulge;
}

void CardCanvas::drawBaroqueUnderFoliage(float cx, float cy, float rx, float ry, uint32_t foliageColor, uint32_t highlightColor) {
    if (rx <= 4.0f || ry <= 4.0f) return;
    if (foliageColor == 0) foliageColor = 0xFF232730;
    if (highlightColor == 0) highlightColor = 0xFF3D4452;

    std::string baseHex, deepHex, ridgeHex;
    computeBaroquePalette(foliageColor, highlightColor, baseHex, deepHex, ridgeHex);

    const float prevElev = currentElevation_;
    const float prevBulge = currentBulge_;
    // Low-Relief Tier (z = 0.24, bulge = 0.52): sits deep behind the gold scrolls in the 4 quadrants
    currentElevation_ = 0.24f;
    currentBulge_ = 0.52f;

    std::ostringstream ss;
    ss << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
       << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    ss << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
       << " " << state_.tx << " " << state_.ty << ")'>";
    ss << "<g transform='translate(" << cx << " " << cy << ")'>";

    auto drawQuadrantPlumes = [&](float sxSign, float sySign) {
        ss << "<g transform='scale(" << sxSign << " " << sySign << ")'>";

        // 1. Diagonal fanning charcoal acanthus frond sweeping from behind the cartouche shoulder toward the corner
        ss << "<path d='M " << (rx * 0.28f) << " " << (-ry * 0.62f)
           << " C " << (rx * 0.52f) << " " << (-ry * 1.12f) << " " << (rx * 0.96f) << " " << (-ry * 1.28f) << " " << (rx * 1.14f) << " " << (-ry * 1.02f)
           << " C " << (rx * 0.96f) << " " << (-ry * 0.88f) << " " << (rx * 0.64f) << " " << (-ry * 0.72f) << " " << (rx * 0.28f) << " " << (-ry * 0.62f) << " Z' "
           << "fill='" << baseHex << "' stroke='" << deepHex << "' stroke-width='1.5' stroke-linejoin='round'/>";
        ss << "<path d='M " << (rx * 0.36f) << " " << (-ry * 0.68f)
           << " Q " << (rx * 0.76f) << " " << (-ry * 1.02f) << " " << (rx * 1.06f) << " " << (-ry * 1.00f) << "' "
           << "fill='none' stroke='" << ridgeHex << "' stroke-width='1.8' stroke-linecap='round'/>";

        // 2. Secondary serrated acanthus lobe fanning steeper toward the upper crown pocket
        ss << "<path d='M " << (rx * 0.16f) << " " << (-ry * 0.74f)
           << " C " << (rx * 0.28f) << " " << (-ry * 1.24f) << " " << (rx * 0.68f) << " " << (-ry * 1.42f) << " " << (rx * 0.82f) << " " << (-ry * 1.16f)
           << " C " << (rx * 0.62f) << " " << (-ry * 1.02f) << " " << (rx * 0.38f) << " " << (-ry * 0.86f) << " " << (rx * 0.16f) << " " << (-ry * 0.74f) << " Z' "
           << "fill='" << baseHex << "' stroke='" << deepHex << "' stroke-width='1.4' stroke-linejoin='round'/>";
        ss << "<path d='M " << (rx * 0.22f) << " " << (-ry * 0.82f)
           << " Q " << (rx * 0.48f) << " " << (-ry * 1.20f) << " " << (rx * 0.76f) << " " << (-ry * 1.15f) << "' "
           << "fill='none' stroke='" << ridgeHex << "' stroke-width='1.6' stroke-linecap='round'/>";

        // 3. Lower lateral acanthus frond fanning toward the outer border
        ss << "<path d='M " << (rx * 0.48f) << " " << (-ry * 0.46f)
           << " C " << (rx * 0.86f) << " " << (-ry * 0.82f) << " " << (rx * 1.26f) << " " << (-ry * 0.86f) << " " << (rx * 1.32f) << " " << (-ry * 0.58f)
           << " C " << (rx * 1.08f) << " " << (-ry * 0.50f) << " " << (rx * 0.78f) << " " << (-ry * 0.46f) << " " << (rx * 0.48f) << " " << (-ry * 0.46f) << " Z' "
           << "fill='" << baseHex << "' stroke='" << deepHex << "' stroke-width='1.4' stroke-linejoin='round'/>";
        ss << "<path d='M " << (rx * 0.56f) << " " << (-ry * 0.50f)
           << " Q " << (rx * 0.98f) << " " << (-ry * 0.72f) << " " << (rx * 1.24f) << " " << (-ry * 0.59f) << "' "
           << "fill='none' stroke='" << ridgeHex << "' stroke-width='1.6' stroke-linecap='round'/>";

        ss << "</g>";
    };
    drawQuadrantPlumes(1.0f, 1.0f);
    drawQuadrantPlumes(-1.0f, 1.0f);
    drawQuadrantPlumes(1.0f, -1.0f);
    drawQuadrantPlumes(-1.0f, -1.0f);

    ss << "</g></g></svg>";
    rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));

    currentElevation_ = prevElev;
    currentBulge_ = prevBulge;
}

void CardCanvas::drawBaroqueArch(float cx, float cy, float rx, float ry, const std::string& style,
                                 uint32_t goldColor, uint32_t accentColor, float lineWidth) {
    if (rx <= 8.0f || ry <= 8.0f) return;
    if (goldColor == 0) goldColor = 0xFFC5A869;
    if (accentColor == 0) accentColor = 0xFFFFF3D1;

    std::string goldHex, deepHex, accHex;
    computeBaroquePalette(goldColor, accentColor, goldHex, deepHex, accHex);

    const float prevElev = currentElevation_;
    const float prevBulge = currentBulge_;
    const uint8_t prevMat = currentMaterial_;
    currentMaterial_ = 3; // Gold/bronze

    std::ostringstream hdr;
    hdr << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
        << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    hdr << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
        << " " << state_.tx << " " << state_.ty << ")'>";
    hdr << "<g transform='translate(" << cx << " " << cy << ")'>";
    const std::string header = hdr.str();

    if (style == "ogee_spires") {
        // Pointed Gothic-Baroque Ogee / Lozenge Arch (Hearts A-10 & Diamonds A-10)
        // PASS 1 (Mid-Relief Spire Pinnacles & Inner Molded Lozenge Track, z = 0.72, bulge = 0.92)
        currentElevation_ = 0.72f;
        currentBulge_ = 0.92f;
        {
            std::ostringstream ss;
            ss << header;
            auto drawQuadrantSpires = [&](float sxSign, float sySign) {
                ss << "<g transform='scale(" << sxSign << " " << sySign << ")'>";
                // Vertical Gothic-Baroque Spire Pinnacles rising from the shoulder & waist
                ss << "<path d='M " << (rx * 0.44f) << " " << (-ry * 0.62f)
                   << " L " << (rx * 0.50f) << " " << (-ry * 1.04f)
                   << " L " << (rx * 0.56f) << " " << (-ry * 0.56f) << " Z' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.4'/>";
                ss << "<line x1='" << (rx * 0.50f) << "' y1='" << (-ry * 0.98f) << "' x2='" << (rx * 0.50f) << "' y2='" << (-ry * 0.62f) << "' stroke='" << accHex << "' stroke-width='1.5'/>";
                ss << "<circle cx='" << (rx * 0.50f) << "' cy='" << (-ry * 1.05f) << "' r='2.4' fill='" << accHex << "' stroke='" << deepHex << "' stroke-width='0.9'/>";

                // Outer shoulder spire
                ss << "<path d='M " << (rx * 0.76f) << " " << (-ry * 0.36f)
                   << " L " << (rx * 0.84f) << " " << (-ry * 0.78f)
                   << " L " << (rx * 0.90f) << " " << (-ry * 0.28f) << " Z' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.3'/>";
                ss << "<line x1='" << (rx * 0.84f) << "' y1='" << (-ry * 0.72f) << "' x2='" << (rx * 0.83f) << "' y2='" << (-ry * 0.36f) << "' stroke='" << accHex << "' stroke-width='1.3'/>";
                ss << "<circle cx='" << (rx * 0.84f) << "' cy='" << (-ry * 0.79f) << "' r='2.1' fill='" << accHex << "' stroke='" << deepHex << "' stroke-width='0.8'/>";

                // Acanthus leaf sheath hugging the ogee curve
                ss << "<path d='M " << (rx * 0.14f) << " " << (-ry * 0.88f)
                   << " C " << (rx * 0.34f) << " " << (-ry * 0.96f) << " " << (rx * 0.64f) << " " << (-ry * 0.74f) << " " << (rx * 0.72f) << " " << (-ry * 0.48f)
                   << " C " << (rx * 0.52f) << " " << (-ry * 0.56f) << " " << (rx * 0.30f) << " " << (-ry * 0.72f) << " " << (rx * 0.14f) << " " << (-ry * 0.88f) << " Z' "
                   << "fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.5'/>";
                ss << "<path d='M " << (rx * 0.20f) << " " << (-ry * 0.84f) << " Q " << (rx * 0.46f) << " " << (-ry * 0.78f) << " " << (rx * 0.66f) << " " << (-ry * 0.52f) << "' fill='none' stroke='" << accHex << "' stroke-width='1.8'/>";
                ss << "</g>";
            };
            drawQuadrantSpires(1.0f, 1.0f);
            drawQuadrantSpires(-1.0f, 1.0f);
            drawQuadrantSpires(1.0f, -1.0f);
            drawQuadrantSpires(-1.0f, -1.0f);

            // Inner pointed ogee lozenge molding
            float irx = rx * 0.84f, iry = ry * 0.86f;
            std::ostringstream ogeeIn;
            ogeeIn << "M 0 " << -iry
                   << " C " << (irx * 0.28f) << " " << (-iry * 0.68f) << " " << (irx * 0.68f) << " " << (-iry * 0.32f) << " " << irx << " 0"
                   << " C " << (irx * 0.68f) << " " << (iry * 0.32f) << " " << (irx * 0.28f) << " " << (iry * 0.68f) << " 0 " << iry
                   << " C " << (-irx * 0.28f) << " " << (iry * 0.68f) << " " << (-irx * 0.68f) << " " << (iry * 0.32f) << " " << -irx << " 0"
                   << " C " << (-irx * 0.68f) << " " << (-iry * 0.32f) << " " << (-irx * 0.28f) << " " << (-iry * 0.68f) << " 0 " << -iry << " Z";
            ss << "<path d='" << ogeeIn.str() << "' fill='none' stroke='" << deepHex << "' stroke-width='" << (lineWidth * 2.2f) << "' stroke-linejoin='round'/>";
            ss << "<path d='" << ogeeIn.str() << "' fill='none' stroke='" << goldHex << "' stroke-width='" << (lineWidth * 1.4f) << "' stroke-linejoin='round'/>";
            ss << "<path d='" << ogeeIn.str() << "' fill='none' stroke='" << accHex << "' stroke-width='" << (lineWidth * 0.55f) << "' stroke-linejoin='round'/>";
            ss << "</g></g></svg>";
            rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
        }

        // PASS 2 (High-Relief Bulging C-Scroll Wings & Apex Crown Finials, z = 1.35, bulge = 1.58)
        currentElevation_ = 1.35f;
        currentBulge_ = 1.58f;
        {
            std::ostringstream ss;
            ss << header;
            auto drawOgeeWings = [&](float sxSign, float sySign) {
                ss << "<g transform='scale(" << sxSign << " " << sySign << ")'>";
                // Upper sweeping S-volute from apex to shoulder
                std::ostringstream s1;
                s1 << "M 0 " << (-ry * 0.94f)
                   << " C " << (rx * 0.28f) << " " << (-ry * 0.92f) << " " << (rx * 0.68f) << " " << (-ry * 0.68f) << " " << (rx * 0.72f) << " " << (-ry * 0.42f)
                   << " C " << (rx * 0.74f) << " " << (-ry * 0.26f) << " " << (rx * 0.54f) << " " << (-ry * 0.24f) << " " << (rx * 0.56f) << " " << (-ry * 0.36f);
                ss << "<path d='" << s1.str() << "' fill='none' stroke='" << deepHex << "' stroke-width='" << (lineWidth * 2.8f) << "' stroke-linecap='round'/>";
                ss << "<path d='" << s1.str() << "' fill='none' stroke='" << goldHex << "' stroke-width='" << (lineWidth * 1.9f) << "' stroke-linecap='round'/>";
                ss << "<path d='" << s1.str() << "' fill='none' stroke='" << accHex << "' stroke-width='" << (lineWidth * 0.80f) << "' stroke-linecap='round'/>";

                // Massive waist C-scroll wing flaring outward
                std::ostringstream s2;
                s2 << "M " << (rx * 0.62f) << " " << (-ry * 0.44f)
                   << " C " << (rx * 0.98f) << " " << (-ry * 0.48f) << " " << (rx * 1.16f) << " " << (-ry * 0.18f) << " " << (rx * 0.96f) << " " << (-ry * 0.03f)
                   << " C " << (rx * 0.82f) << " " << (ry * 0.04f) << " " << (rx * 0.72f) << " " << (-ry * 0.08f) << " " << (rx * 0.80f) << " " << (-ry * 0.16f);
                ss << "<path d='" << s2.str() << "' fill='none' stroke='" << deepHex << "' stroke-width='" << (lineWidth * 3.0f) << "' stroke-linecap='round'/>";
                ss << "<path d='" << s2.str() << "' fill='none' stroke='" << goldHex << "' stroke-width='" << (lineWidth * 2.05f) << "' stroke-linecap='round'/>";
                ss << "<path d='" << s2.str() << "' fill='none' stroke='" << accHex << "' stroke-width='" << (lineWidth * 0.85f) << "' stroke-linecap='round'/>";

                // Scroll-eye terminal bosses
                ss << "<circle cx='" << (rx * 0.57f) << "' cy='" << (-ry * 0.35f) << "' r='" << (lineWidth * 1.65f) << "' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.3'/>";
                ss << "<circle cx='" << (rx * 0.56f) << "' cy='" << (-ry * 0.36f) << "' r='" << (lineWidth * 0.75f) << "' fill='" << accHex << "'/>";
                ss << "<circle cx='" << (rx * 0.81f) << "' cy='" << (-ry * 0.15f) << "' r='" << (lineWidth * 1.85f) << "' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.4'/>";
                ss << "<circle cx='" << (rx * 0.80f) << "' cy='" << (-ry * 0.16f) << "' r='" << (lineWidth * 0.85f) << "' fill='" << accHex << "'/>";
                ss << "</g>";
            };
            drawOgeeWings(1.0f, 1.0f);
            drawOgeeWings(-1.0f, 1.0f);
            drawOgeeWings(1.0f, -1.0f);
            drawOgeeWings(-1.0f, -1.0f);

            // Central Top & Bottom Spire Finials
            for (float yDir : {-1.0f, 1.0f}) {
                ss << "<g transform='scale(1 " << yDir << ")'>";
                ss << "<path d='M 0 " << (-ry * 1.14f) << " C -9 " << (-ry * 1.00f) << " -8 " << (-ry * 0.88f) << " 0 " << (-ry * 0.80f)
                   << " C 8 " << (-ry * 0.88f) << " 9 " << (-ry * 1.00f) << " 0 " << (-ry * 1.14f) << " Z' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.5'/>";
                ss << "<line x1='0' y1='" << (-ry * 1.10f) << "' x2='0' y2='" << (-ry * 0.83f) << "' stroke='" << accHex << "' stroke-width='1.8'/>";
                ss << "<circle cx='0' cy='" << (-ry * 0.92f) << "' r='4.8' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.3'/>";
                ss << "<circle cx='-0.5' cy='" << (-ry * 0.92f - 0.5f) << "' r='2.2' fill='" << accHex << "'/>";
                ss << "</g>";
            }
            ss << "</g></g></svg>";
            rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
        }
    } else if (style == "imperial_spade_ace") {
        // Frameless Monumental Rocaille Cartouche for Ace of Spades (A♠)
        drawBaroqueUnderFoliage(cx, cy, rx * 0.95f, ry * 0.92f, 0xFF2B2620, goldColor);
        drawBaroqueCartouche(cx, cy, rx * 0.92f, ry * 0.86f, goldColor, accentColor, lineWidth * 1.15f);
        drawBaroqueSpade(cx, cy, std::min(rx, ry) * 1.38f, 0xFF221F1B, goldColor, accentColor);
    } else {
        // Default: "oval_clasp" (Spades 2-K, Clubs A-K, Red Courts & Jokers)
        // Concentric double-molded elliptical tracks bound by 4 cardinal acanthus clasps
        // PASS 1 (Inner & Outer Molded Oval Tracks + Acanthus Garland Sheaths, z = 0.76, bulge = 0.95)
        currentElevation_ = 0.76f;
        currentBulge_ = 0.95f;
        {
            std::ostringstream ss;
            ss << header;

            float outRx = rx, outRy = ry;
            float inRx = rx * 0.85f, inRy = ry * 0.86f;
            float midRx = rx * 0.925f, midRy = ry * 0.93f;

            // Recessed dark groove between inner and outer oval tracks
            ss << "<ellipse cx='0' cy='0' rx='" << midRx << "' ry='" << midRy
               << "' fill='none' stroke='" << deepHex << "' stroke-width='" << (rx * 0.16f) << "'/>";

            // Outer molded oval track
            ss << "<ellipse cx='0' cy='0' rx='" << outRx << "' ry='" << outRy
               << "' fill='none' stroke='" << deepHex << "' stroke-width='" << (lineWidth * 2.5f) << "'/>";
            ss << "<ellipse cx='0' cy='0' rx='" << outRx << "' ry='" << outRy
               << "' fill='none' stroke='" << goldHex << "' stroke-width='" << (lineWidth * 1.65f) << "'/>";
            ss << "<ellipse cx='0' cy='0' rx='" << outRx << "' ry='" << outRy
               << "' fill='none' stroke='" << accHex << "' stroke-width='" << (lineWidth * 0.65f) << "'/>";

            // Inner molded oval track
            ss << "<ellipse cx='0' cy='0' rx='" << inRx << "' ry='" << inRy
               << "' fill='none' stroke='" << deepHex << "' stroke-width='" << (lineWidth * 2.3f) << "'/>";
            ss << "<ellipse cx='0' cy='0' rx='" << inRx << "' ry='" << inRy
               << "' fill='none' stroke='" << goldHex << "' stroke-width='" << (lineWidth * 1.50f) << "'/>";
            ss << "<ellipse cx='0' cy='0' rx='" << inRx << "' ry='" << inRy
               << "' fill='none' stroke='" << accHex << "' stroke-width='" << (lineWidth * 0.60f) << "'/>";

            // 32 Beaded pearls seated inside the mid-channel
            constexpr int kPearls = 32;
            for (int p = 0; p < kPearls; ++p) {
                float a = static_cast<float>(p) / static_cast<float>(kPearls) * 2.0f * kPi;
                float px = std::cos(a) * midRx;
                float py = std::sin(a) * midRy;
                ss << "<circle cx='" << px << "' cy='" << py << "' r='2.1' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='0.7'/>";
                ss << "<circle cx='" << (px - 0.5f) << "' cy='" << (py - 0.5f) << "' r='0.9' fill='" << accHex << "'/>";
            }

            // 4-Quadrant Acanthus Sheaths wrapping the oval shoulders
            auto drawShoulderLeaves = [&](float sxSign, float sySign) {
                ss << "<g transform='scale(" << sxSign << " " << sySign << ")'>";
                ss << "<path d='M " << (rx * 0.24f) << " " << (-ry * 0.96f)
                   << " C " << (rx * 0.52f) << " " << (-ry * 1.06f) << " " << (rx * 0.84f) << " " << (-ry * 0.84f) << " " << (rx * 0.92f) << " " << (-ry * 0.52f)
                   << " C " << (rx * 0.78f) << " " << (-ry * 0.62f) << " " << (rx * 0.52f) << " " << (-ry * 0.84f) << " " << (rx * 0.24f) << " " << (-ry * 0.96f) << " Z' "
                   << "fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.4'/>";
                ss << "<path d='M " << (rx * 0.30f) << " " << (-ry * 0.94f)
                   << " Q " << (rx * 0.64f) << " " << (-ry * 0.90f) << " " << (rx * 0.86f) << " " << (-ry * 0.58f) << "' fill='none' stroke='" << accHex << "' stroke-width='1.8'/>";
                ss << "</g>";
            };
            drawShoulderLeaves(1.0f, 1.0f);
            drawShoulderLeaves(-1.0f, 1.0f);
            drawShoulderLeaves(1.0f, -1.0f);
            drawShoulderLeaves(-1.0f, -1.0f);

            ss << "</g></g></svg>";
            rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
        }

        // PASS 2 (High-Relief 4 Cardinal Acanthus Clasps & C-Scroll Volutes, z = 1.32, bulge = 1.55)
        currentElevation_ = 1.32f;
        currentBulge_ = 1.55f;
        {
            std::ostringstream ss;
            ss << header;
            // North & South Crown Clasps
            for (float ySign : {-1.0f, 1.0f}) {
                ss << "<g transform='scale(1 " << ySign << ")'>";
                // Central clasp shell binding inner & outer oval tracks
                ss << "<path d='M 0 " << (-ry * 1.10f) << " C -18 " << (-ry * 1.04f) << " -24 " << (-ry * 0.86f) << " 0 " << (-ry * 0.78f)
                   << " C 24 " << (-ry * 0.86f) << " 18 " << (-ry * 1.04f) << " 0 " << (-ry * 1.10f) << " Z' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.5'/>";
                // Paired outward C-scroll volutes
                for (float xSign : {-1.0f, 1.0f}) {
                    ss << "<g transform='scale(" << xSign << " 1)'>";
                    ss << "<path d='M 0 " << (-ry * 0.84f) << " C 14 " << (-ry * 1.04f) << " 38 " << (-ry * 1.04f) << " 44 " << (-ry * 0.90f)
                       << " C 48 " << (-ry * 0.80f) << " 36 " << (-ry * 0.74f) << " 30 " << (-ry * 0.82f) << "' fill='none' stroke='" << deepHex << "' stroke-width='5.2' stroke-linecap='round'/>";
                    ss << "<path d='M 0 " << (-ry * 0.84f) << " C 14 " << (-ry * 1.04f) << " 38 " << (-ry * 1.04f) << " 44 " << (-ry * 0.90f)
                       << " C 48 " << (-ry * 0.80f) << " 36 " << (-ry * 0.74f) << " 30 " << (-ry * 0.82f) << "' fill='none' stroke='" << goldHex << "' stroke-width='3.5' stroke-linecap='round'/>";
                    ss << "<path d='M 2 " << (-ry * 0.86f) << " C 14 " << (-ry * 1.02f) << " 36 " << (-ry * 1.02f) << " 42 " << (-ry * 0.90f) << "' fill='none' stroke='" << accHex << "' stroke-width='1.5' stroke-linecap='round'/>";
                    ss << "<circle cx='32' cy='" << (-ry * 0.82f) << "' r='3.6' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.1'/>";
                    ss << "<circle cx='31.5' cy='" << (-ry * 0.82f - 0.5f) << "' r='1.6' fill='" << accHex << "'/>";
                    ss << "</g>";
                }
                ss << "<circle cx='0' cy='" << (-ry * 0.93f) << "' r='5.2' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.4'/>";
                ss << "<circle cx='-0.6' cy='" << (-ry * 0.93f - 0.6f) << "' r='2.4' fill='" << accHex << "'/>";
                ss << "</g>";
            }

            // East & West Lateral Clasps
            for (float xSign : {-1.0f, 1.0f}) {
                ss << "<g transform='scale(" << xSign << " 1)'>";
                ss << "<path d='M " << (rx * 0.78f) << " 0 C " << (rx * 0.86f) << " -22 " << (rx * 1.04f) << " -18 " << (rx * 1.10f) << " 0"
                   << " C " << (rx * 1.04f) << " 18 " << (rx * 0.86f) << " 22 " << (rx * 0.78f) << " 0 Z' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.5'/>";
                for (float ySign : {-1.0f, 1.0f}) {
                    ss << "<g transform='scale(1 " << ySign << ")'>";
                    ss << "<path d='M " << (rx * 0.84f) << " 0 C " << (rx * 1.04f) << " -12 " << (rx * 1.08f) << " -32 " << (rx * 0.94f) << " -38"
                       << " C " << (rx * 0.84f) << " -42 " << (rx * 0.78f) << " -32 " << (rx * 0.86f) << " -26' fill='none' stroke='" << deepHex << "' stroke-width='4.8' stroke-linecap='round'/>";
                    ss << "<path d='M " << (rx * 0.84f) << " 0 C " << (rx * 1.04f) << " -12 " << (rx * 1.08f) << " -32 " << (rx * 0.94f) << " -38"
                       << " C " << (rx * 0.84f) << " -42 " << (rx * 0.78f) << " -32 " << (rx * 0.86f) << " -26' fill='none' stroke='" << goldHex << "' stroke-width='3.2' stroke-linecap='round'/>";
                    ss << "<circle cx='" << (rx * 0.86f) << "' cy='-27' r='3.4' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.0'/>";
                    ss << "<circle cx='" << (rx * 0.86f - 0.5f) << "' cy='-27.5' r='1.5' fill='" << accHex << "'/>";
                    ss << "</g>";
                }
                ss << "<circle cx='" << (rx * 0.93f) << "' cy='0' r='5.0' fill='" << goldHex << "' stroke='" << deepHex << "' stroke-width='1.3'/>";
                ss << "<circle cx='" << (rx * 0.93f - 0.5f) << "' cy='-0.5' r='2.3' fill='" << accHex << "'/>";
                ss << "</g>";
            }
            ss << "</g></g></svg>";
            rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
        }
    }

    currentElevation_ = prevElev;
    currentBulge_ = prevBulge;
    currentMaterial_ = prevMat;
}

void CardCanvas::drawGemPip(Suit suit, float cx, float cy, float size, uint32_t gemColor,
                            uint32_t goldColor, const std::string& style) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, suit, cx, cy, size, gemColor, goldColor, style]() {
            drawGemPip(suit, cx, cy, size, gemColor, goldColor, style);
        });
    }
    if (size <= 2.0f) return;
    if (goldColor == 0) goldColor = 0xFFC5A869;
    if (gemColor == 0) {
        gemColor = (suit == Suit::Hearts || suit == Suit::Diamonds) ? 0xFFA80C18 : 0xFF101216;
    }

    std::string goldHex, deepGoldHex, accGoldHex;
    computeBaroquePalette(goldColor, 0xFFFFF3D1, goldHex, deepGoldHex, accGoldHex);
    std::string gemHex = formatColorHex(gemColor);

    const float prevElev = currentElevation_;
    const float prevBulge = currentBulge_;
    const uint8_t prevMat = currentMaterial_;

    std::string effStyle = style;
    if (effStyle == "auto" || effStyle.empty()) {
        switch (suit) {
            case Suit::Hearts:   effStyle = "cabochon_gem"; break;
            case Suit::Diamonds: effStyle = "faceted_gem"; break;
            case Suit::Clubs:    effStyle = "cloisonne_onyx"; break;
            case Suit::Spades:   effStyle = "chiseled_bronze"; break;
        }
    }

    float r = size * 0.5f;
    std::ostringstream hdr;
    hdr << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
        << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    hdr << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
        << " " << state_.tx << " " << state_.ty << ")'>";
    hdr << "<g transform='translate(" << cx << " " << cy << ") scale(" << r << ")'>";
    const std::string header = hdr.str();

    if (effStyle == "cabochon_gem") {
        // 1. Raised Gold Collet Bezel (z = 0.88, bulge = 1.18, mat = gold)
        currentElevation_ = 0.88f;
        currentBulge_ = 1.18f;
        currentMaterial_ = 3;
        {
            std::ostringstream ss;
            ss << header;
            std::string_view p = (suit == Suit::Hearts) ? kClassicSuitPathHearts : kClassicSuitPathSpades;
            ss << "<path d='" << p << "' fill='" << deepGoldHex << "' stroke='" << deepGoldHex << "' stroke-width='0.28' stroke-linejoin='round'/>";
            ss << "<path d='" << p << "' fill='none' stroke='" << goldHex << "' stroke-width='0.18' stroke-linejoin='round'/>";
            ss << "<path d='" << p << "' fill='none' stroke='" << accGoldHex << "' stroke-width='0.07' stroke-linejoin='round'/>";
            ss << "</g></g></svg>";
            rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
        }
        // 2. Inner Translucent Cabochon Ruby Dome (z = 0.98, bulge = 1.72, mat = gem_cabochon)
        currentElevation_ = 0.98f;
        currentBulge_ = 1.72f;
        currentMaterial_ = 1;
        {
            std::ostringstream ss;
            ss << header;
            std::string_view p = (suit == Suit::Hearts) ? kClassicSuitPathHearts : kClassicSuitPathSpades;
            ss << "<g transform='scale(0.84)'>";
            ss << "<path d='" << p << "' fill='" << gemHex << "' stroke='#180204' stroke-width='0.08' stroke-linejoin='round'/>";
            ss << "</g></g></g></svg>";
            rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
        }
    } else if (effStyle == "faceted_gem") {
        // 1. Raised Gold Lozenge Collet Bezel (z = 0.88, bulge = 1.15, mat = gold)
        currentElevation_ = 0.88f;
        currentBulge_ = 1.15f;
        currentMaterial_ = 3;
        {
            std::ostringstream ss;
            ss << header;
            ss << "<path d='M 0 -1.04 L 0.78 0 L 0 1.04 L -0.78 0 Z' fill='" << deepGoldHex << "' stroke='" << deepGoldHex << "' stroke-width='0.18' stroke-linejoin='round'/>";
            ss << "<path d='M 0 -1.02 L 0.76 0 L 0 1.02 L -0.76 0 Z' fill='none' stroke='" << goldHex << "' stroke-width='0.14' stroke-linejoin='round'/>";
            ss << "<path d='M 0 -1.00 L 0.74 0 L 0 1.00 L -0.74 0 Z' fill='none' stroke='" << accGoldHex << "' stroke-width='0.05' stroke-linejoin='round'/>";
            ss << "</g></g></svg>";
            rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
        }
        // 2. 4-Facet Pyramid-Cut Ruby Crystal (z = 1.00, bulge = 1.50, mat = gem_faceted)
        // We draw the 4 planar triangular facets with distinct luminance/detail steps + crisp facet ridge lines
        // so the normal extractor & wGem shader produce crisp planar facet reflections!
        currentElevation_ = 1.00f;
        currentBulge_ = 1.50f;
        currentMaterial_ = 2;
        {
            uint8_t gr = static_cast<uint8_t>((gemColor >> 16) & 0xFF);
            uint8_t gg = static_cast<uint8_t>((gemColor >> 8) & 0xFF);
            uint8_t gb = static_cast<uint8_t>(gemColor & 0xFF);
            auto toneHex = [&](float mul, int addR = 0, int addG = 0) {
                uint32_t c = (0xFFu << 24) |
                    (static_cast<uint32_t>(std::clamp(static_cast<int>(gr * mul) + addR, 0, 255)) << 16) |
                    (static_cast<uint32_t>(std::clamp(static_cast<int>(gg * mul) + addG, 0, 255)) << 8) |
                    static_cast<uint32_t>(std::clamp(static_cast<int>(gb * mul), 0, 255));
                return formatColorHex(c);
            };
            std::string fTL = toneHex(1.32f, 38, 12); // Top-left key-lit facet
            std::string fTR = toneHex(0.88f, 8, 0);   // Top-right grazing facet
            std::string fBL = toneHex(0.95f, 14, 0);  // Bottom-left grazing facet
            std::string fBR = toneHex(1.18f, 28, 4);  // Bottom-right internal refraction facet
            std::string ridgeCol = toneHex(1.45f, 55, 24);

            std::ostringstream ss;
            ss << header;
            ss << "<g transform='scale(0.84)'>";
            // 4 Triangular Pyramid Facets meeting at (0,0)
            ss << "<polygon points='0,-1 0,0 -0.74,0' fill='" << fTL << "'/>";
            ss << "<polygon points='0,-1 0.74,0 0,0' fill='" << fTR << "'/>";
            ss << "<polygon points='-0.74,0 0,0 0,1' fill='" << fBL << "'/>";
            ss << "<polygon points='0,0 0.74,0 0,1' fill='" << fBR << "'/>";
            // Inner table & facet ridge highlights
            ss << "<line x1='0' y1='-0.96' x2='0' y2='0.96' stroke='" << ridgeCol << "' stroke-width='0.045'/>";
            ss << "<line x1='-0.70' y1='0' x2='0.70' y2='0' stroke='" << ridgeCol << "' stroke-width='0.045'/>";
            ss << "<polygon points='0,-0.36 0.27,0 0,0.36 -0.27,0' fill='none' stroke='" << ridgeCol << "' stroke-width='0.035'/>";
            ss << "</g></g></g></svg>";
            rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
        }
    } else if (effStyle == "cloisonne_onyx") {
        // 1. Raised Gold Cloisonné Trefoil Bezel Frame (z = 0.90, bulge = 1.22, mat = gold)
        currentElevation_ = 0.90f;
        currentBulge_ = 1.22f;
        currentMaterial_ = 3;
        {
            std::ostringstream ss;
            ss << header;
            ss << "<path d='" << kClassicSuitPathClubs << "' fill='" << deepGoldHex << "' stroke='" << deepGoldHex << "' stroke-width='0.28' stroke-linejoin='round'/>";
            ss << "<path d='" << kClassicSuitPathClubs << "' fill='" << goldHex << "' stroke='" << goldHex << "' stroke-width='0.18' stroke-linejoin='round'/>";
            ss << "<path d='" << kClassicSuitPathClubs << "' fill='none' stroke='" << accGoldHex << "' stroke-width='0.07' stroke-linejoin='round'/>";
            ss << "</g></g></svg>";
            rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
        }
        // 2. Recessed Matte-Satin Black Onyx Basin (z = 0.36, bulge = 0.32, mat = onyx)
        currentElevation_ = 0.36f;
        currentBulge_ = 0.32f;
        currentMaterial_ = 4;
        {
            std::ostringstream ss;
            ss << header;
            ss << "<g transform='scale(0.84)'>";
            ss << "<path d='" << kClassicSuitPathClubs << "' fill='#0d0e12' stroke='#050608' stroke-width='0.08' stroke-linejoin='round'/>";
            if (size >= 75.0f) {
                // Ace of Clubs internal gold filigree inlay inside the onyx trefoil
                ss << "<circle cx='0' cy='-0.46' r='0.22' fill='none' stroke='" << goldHex << "' stroke-width='0.055'/>";
                ss << "<circle cx='-0.44' cy='0.22' r='0.22' fill='none' stroke='" << goldHex << "' stroke-width='0.055'/>";
                ss << "<circle cx='0.44' cy='0.22' r='0.22' fill='none' stroke='" << goldHex << "' stroke-width='0.055'/>";
                ss << "<path d='M 0 -0.62 L 0 0.72 M -0.56 0.22 L 0.56 0.22' stroke='" << accGoldHex << "' stroke-width='0.045' stroke-linecap='round'/>";
                ss << "<circle cx='0' cy='0.05' r='0.11' fill='" << goldHex << "' stroke='" << deepGoldHex << "' stroke-width='0.03'/>";
            }
            ss << "</g></g></g></svg>";
            rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
        }
    } else {
        // "chiseled_bronze": Sculpted Bronze-Gold Spade Shield with Internal Palmette Relief
        if (size >= 75.0f) {
            drawBaroqueSpade(cx, cy, size, 0xFF221F1B, goldColor, 0xFFFFF3D1);
        } else {
            currentElevation_ = 0.86f;
            currentBulge_ = 1.15f;
            currentMaterial_ = 3;
            {
                std::ostringstream ss;
                ss << header;
                ss << "<path d='" << kClassicSuitPathSpades << "' fill='#26221c' stroke='" << deepGoldHex << "' stroke-width='0.22' stroke-linejoin='round'/>";
                ss << "<path d='" << kClassicSuitPathSpades << "' fill='none' stroke='" << goldHex << "' stroke-width='0.14' stroke-linejoin='round'/>";
                ss << "<path d='" << kClassicSuitPathSpades << "' fill='none' stroke='" << accGoldHex << "' stroke-width='0.05' stroke-linejoin='round'/>";
                // Internal embossed palmette fan & paired C-volutes
                ss << "<path d='M 0 -0.72 L 0 0.55' stroke='" << goldHex << "' stroke-width='0.09' stroke-linecap='round'/>";
                ss << "<path d='M 0 0.22 C -0.28 -0.18 -0.54 0.06 -0.44 0.34 C -0.34 0.52 -0.12 0.44 -0.16 0.28' fill='none' stroke='" << goldHex << "' stroke-width='0.085' stroke-linecap='round'/>";
                ss << "<path d='M 0 0.22 C 0.28 -0.18 0.54 0.06 0.44 0.34 C 0.34 0.52 0.12 0.44 0.16 0.28' fill='none' stroke='" << goldHex << "' stroke-width='0.085' stroke-linecap='round'/>";
                ss << "<path d='M 0 -0.22 C -0.18 -0.42 -0.34 -0.22 -0.24 -0.06' fill='none' stroke='" << accGoldHex << "' stroke-width='0.065' stroke-linecap='round'/>";
                ss << "<path d='M 0 -0.22 C 0.18 -0.42 0.34 -0.22 0.24 -0.06' fill='none' stroke='" << accGoldHex << "' stroke-width='0.065' stroke-linecap='round'/>";
                ss << "<circle cx='0' cy='-0.05' r='0.10' fill='" << goldHex << "' stroke='" << deepGoldHex << "' stroke-width='0.03'/>";
                ss << "</g></g></svg>";
                rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
            }
        }
    }

    currentElevation_ = prevElev;
    currentBulge_ = prevBulge;
    currentMaterial_ = prevMat;
}

void CardCanvas::drawPipTrellis(int rank, Suit suit, float cardW, float cardH,
                                uint32_t goldColor, uint32_t silverColor) {
    if (rank < 2 || rank > 10) return;
    if (goldColor == 0) goldColor = 0xFFC5A869;
    if (silverColor == 0) silverColor = 0xFF6E737B;

    std::string goldHex, deepGoldHex, accGoldHex;
    computeBaroquePalette(goldColor, 0xFFFFF3D1, goldHex, deepGoldHex, accGoldHex);
    std::string silvHex, deepSilvHex, accSilvHex;
    computeBaroquePalette(silverColor, 0xFFD8DDE6, silvHex, deepSilvHex, accSilvHex);

    const float prevElev = currentElevation_;
    const float prevBulge = currentBulge_;
    const uint8_t prevMat = currentMaterial_;

    float cx = cardW * 0.5f;
    float cy = cardH * 0.5f;
    float rx = cardW * 0.31f;
    float ry = cardH * 0.33f;

    std::ostringstream hdr;
    hdr << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
        << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    hdr << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
        << " " << state_.tx << " " << state_.ty << ")'>";
    hdr << "<g transform='translate(" << cx << " " << cy << ")'>";
    const std::string header = hdr.str();

    // PASS 1 (Tier 1A: Fine Silver-Pewter Hairline Arabesques in Recessed Pockets, z = 0.34, bulge = 0.55)
    if (rank >= 4) {
        currentElevation_ = 0.34f;
        currentBulge_ = 0.55f;
        currentMaterial_ = 0;
        std::ostringstream ss;
        ss << header;
        auto drawSilverWeb = [&](float sxSign, float sySign) {
            ss << "<g transform='scale(" << sxSign << " " << sySign << ")'>";
            // Delicate coiling vine arabesques bridging center to quadrant pips
            ss << "<path d='M 0 0 C " << (rx * 0.25f) << " " << (-ry * 0.08f) << " " << (rx * 0.48f) << " " << (-ry * 0.28f) << " " << (rx * 0.36f) << " " << (-ry * 0.48f)
               << " C " << (rx * 0.26f) << " " << (-ry * 0.62f) << " " << (rx * 0.08f) << " " << (-ry * 0.54f) << " " << (rx * 0.16f) << " " << (-ry * 0.42f) << "' "
               << "fill='none' stroke='" << deepSilvHex << "' stroke-width='2.6' stroke-linecap='round'/>";
            ss << "<path d='M 0 0 C " << (rx * 0.25f) << " " << (-ry * 0.08f) << " " << (rx * 0.48f) << " " << (-ry * 0.28f) << " " << (rx * 0.36f) << " " << (-ry * 0.48f)
               << " C " << (rx * 0.26f) << " " << (-ry * 0.62f) << " " << (rx * 0.08f) << " " << (-ry * 0.54f) << " " << (rx * 0.16f) << " " << (-ry * 0.42f) << "' "
               << "fill='none' stroke='" << silvHex << "' stroke-width='1.5' stroke-linecap='round'/>";

            // Secondary lateral scroll tendril
            ss << "<path d='M " << (rx * 0.18f) << " " << (-ry * 0.18f)
               << " C " << (rx * 0.56f) << " " << (-ry * 0.12f) << " " << (rx * 0.78f) << " " << (-ry * 0.32f) << " " << (rx * 0.64f) << " " << (-ry * 0.54f) << "' "
               << "fill='none' stroke='" << silvHex << "' stroke-width='1.3' stroke-linecap='round'/>";
            ss << "</g>";
        };
        drawSilverWeb(1.0f, 1.0f);
        drawSilverWeb(-1.0f, 1.0f);
        drawSilverWeb(1.0f, -1.0f);
        drawSilverWeb(-1.0f, -1.0f);
        ss << "</g></g></svg>";
        rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
    }

    // PASS 2 (Tier 1B: Sculpted Antique-Bronze Structural S-Scroll Trellis Bridges, z = 0.52, bulge = 0.82)
    currentElevation_ = 0.52f;
    currentBulge_ = 0.82f;
    currentMaterial_ = 3;
    {
        std::ostringstream ss;
        ss << header;

        auto drawQuadBridge = [&](float sxSign, float sySign) {
            ss << "<g transform='scale(" << sxSign << " " << sySign << ")'>";
            if (rank == 2) {
                // Rank 2: Open negative-space diamond window in center with inward-curling cusp volutes
                ss << "<path d='M 0 " << (-ry * 0.58f)
                   << " C " << (rx * 0.38f) << " " << (-ry * 0.52f) << " " << (rx * 0.66f) << " " << (-ry * 0.24f) << " " << (rx * 0.74f) << " 0' "
                   << "fill='none' stroke='" << deepGoldHex << "' stroke-width='4.2' stroke-linecap='round'/>";
                ss << "<path d='M 0 " << (-ry * 0.58f)
                   << " C " << (rx * 0.38f) << " " << (-ry * 0.52f) << " " << (rx * 0.66f) << " " << (-ry * 0.24f) << " " << (rx * 0.74f) << " 0' "
                   << "fill='none' stroke='" << goldHex << "' stroke-width='2.6' stroke-linecap='round'/>";
                // Cusp volute curling into the open window
                ss << "<path d='M " << (rx * 0.42f) << " " << (-ry * 0.34f)
                   << " C " << (rx * 0.22f) << " " << (-ry * 0.28f) << " " << (rx * 0.18f) << " " << (-ry * 0.12f) << " " << (rx * 0.30f) << " " << (-ry * 0.14f) << "' "
                   << "fill='none' stroke='" << goldHex << "' stroke-width='2.2' stroke-linecap='round'/>";
                if (suit == Suit::Clubs) {
                    // Horizontal ornate bridge across the waist on 2 of Clubs
                    ss << "<path d='M 0 0 L " << (rx * 0.72f) << " 0' stroke='" << goldHex << "' stroke-width='3.0'/>";
                    ss << "<path d='M " << (rx * 0.18f) << " 0 C " << (rx * 0.28f) << " -14 " << (rx * 0.46f) << " -14 " << (rx * 0.52f) << " 0' fill='none' stroke='" << accGoldHex << "' stroke-width='1.8'/>";
                }
            } else if (rank == 3) {
                // Rank 3: Vertical column of 3 pips flanked by symmetrical C-scroll brackets
                ss << "<path d='M 0 " << (-ry * 0.65f) << " L 0 0' stroke='" << goldHex << "' stroke-width='3.2'/>";
                ss << "<path d='M " << (rx * 0.18f) << " " << (-ry * 0.56f)
                   << " C " << (rx * 0.68f) << " " << (-ry * 0.52f) << " " << (rx * 0.76f) << " " << (-ry * 0.14f) << " " << (rx * 0.22f) << " " << (-ry * 0.06f) << "' "
                   << "fill='none' stroke='" << deepGoldHex << "' stroke-width='4.4' stroke-linecap='round'/>";
                ss << "<path d='M " << (rx * 0.18f) << " " << (-ry * 0.56f)
                   << " C " << (rx * 0.68f) << " " << (-ry * 0.52f) << " " << (rx * 0.76f) << " " << (-ry * 0.14f) << " " << (rx * 0.22f) << " " << (-ry * 0.06f) << "' "
                   << "fill='none' stroke='" << goldHex << "' stroke-width='2.8' stroke-linecap='round'/>";
                ss << "<path d='M " << (rx * 0.20f) << " " << (-ry * 0.54f)
                   << " C " << (rx * 0.64f) << " " << (-ry * 0.50f) << " " << (rx * 0.72f) << " " << (-ry * 0.16f) << " " << (rx * 0.24f) << " " << (-ry * 0.08f) << "' "
                   << "fill='none' stroke='" << accGoldHex << "' stroke-width='1.1' stroke-linecap='round'/>";
            } else {
                // Ranks 4-10: Interlocking S-scroll filigree cradles connecting quadrant pips to center & arch wall
                ss << "<path d='M 0 " << (-ry * 0.72f)
                   << " C " << (rx * 0.18f) << " " << (-ry * 0.72f) << " " << (rx * 0.36f) << " " << (-ry * 0.62f) << " " << (rx * 0.42f) << " " << (-ry * 0.48f)
                   << " C " << (rx * 0.48f) << " " << (-ry * 0.32f) << " " << (rx * 0.22f) << " " << (-ry * 0.16f) << " 0 0' "
                   << "fill='none' stroke='" << deepGoldHex << "' stroke-width='4.0' stroke-linecap='round'/>";
                ss << "<path d='M 0 " << (-ry * 0.72f)
                   << " C " << (rx * 0.18f) << " " << (-ry * 0.72f) << " " << (rx * 0.36f) << " " << (-ry * 0.62f) << " " << (rx * 0.42f) << " " << (-ry * 0.48f)
                   << " C " << (rx * 0.48f) << " " << (-ry * 0.32f) << " " << (rx * 0.22f) << " " << (-ry * 0.16f) << " 0 0' "
                   << "fill='none' stroke='" << goldHex << "' stroke-width='2.5' stroke-linecap='round'/>";
                ss << "<path d='M 0 " << (-ry * 0.72f)
                   << " C " << (rx * 0.18f) << " " << (-ry * 0.72f) << " " << (rx * 0.36f) << " " << (-ry * 0.62f) << " " << (rx * 0.42f) << " " << (-ry * 0.48f) << "' "
                   << "fill='none' stroke='" << accGoldHex << "' stroke-width='1.0' stroke-linecap='round'/>";

                // Outer arch anchor scroll
                ss << "<path d='M " << (rx * 0.42f) << " " << (-ry * 0.48f)
                   << " C " << (rx * 0.66f) << " " << (-ry * 0.46f) << " " << (rx * 0.78f) << " " << (-ry * 0.24f) << " " << (rx * 0.76f) << " 0' "
                   << "fill='none' stroke='" << deepGoldHex << "' stroke-width='3.8' stroke-linecap='round'/>";
                ss << "<path d='M " << (rx * 0.42f) << " " << (-ry * 0.48f)
                   << " C " << (rx * 0.66f) << " " << (-ry * 0.46f) << " " << (rx * 0.78f) << " " << (-ry * 0.24f) << " " << (rx * 0.76f) << " 0' "
                   << "fill='none' stroke='" << goldHex << "' stroke-width='2.3' stroke-linecap='round'/>";
            }
            ss << "</g>";
        };
        drawQuadBridge(1.0f, 1.0f);
        drawQuadBridge(-1.0f, 1.0f);
        drawQuadBridge(1.0f, -1.0f);
        drawQuadBridge(-1.0f, -1.0f);

        // Central rosette clasp on even ranks (4, 6, 8, 10) where no central pip sits at (0,0)
        if (rank % 2 == 0 && rank >= 4) {
            ss << "<circle cx='0' cy='0' r='6.5' fill='" << goldHex << "' stroke='" << deepGoldHex << "' stroke-width='1.4'/>";
            ss << "<circle cx='-0.6' cy='-0.6' r='2.8' fill='" << accGoldHex << "'/>";
        }

        ss << "</g></g></svg>";
        rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
    }

    currentElevation_ = prevElev;
    currentBulge_ = prevBulge;
    currentMaterial_ = prevMat;
}

void CardCanvas::drawBaroqueCourtBust(const std::string& rank, Suit suit, float cx, float cy, float rx, float ry,
                                      uint32_t goldColor, uint32_t silverColor, uint32_t gemColor) {
    if (rx <= 8.0f || ry <= 8.0f) return;
    if (goldColor == 0) goldColor = 0xFFC5A869;
    if (silverColor == 0) silverColor = 0xFFB8BDC4;
    if (gemColor == 0) gemColor = 0xFFA80C18;

    std::string goldHex, deepGoldHex, accGoldHex;
    computeBaroquePalette(goldColor, 0xFFFFF3D1, goldHex, deepGoldHex, accGoldHex);
    std::string silvHex, deepSilvHex, accSilvHex;
    computeBaroquePalette(silverColor, 0xFFF2F5FA, silvHex, deepSilvHex, accSilvHex);

    const float prevElev = currentElevation_;
    const float prevBulge = currentBulge_;
    const uint8_t prevMat = currentMaterial_;

    // 1. Suit-Specific Recessed Sanctum Backdrop inside the Oval Medallion (z = 0.18, bulge = 0.22)
    uint32_t sanctumCol = (suit == Suit::Hearts) ? 0xFF4A080E : 0xFF14161B;
    fillOval(cx, cy, rx * 0.84f, ry * 0.85f, sanctumCol);

    float sc = std::min(rx, ry) / 100.0f;

    // Helper to render one half-bust (upright when yDir = 1.0, inverted when yDir = -1.0)
    auto renderHalfBust = [&](float yDir) {
        std::ostringstream hdr;
        hdr << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
            << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
        hdr << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
            << " " << state_.tx << " " << state_.ty << ")'>";
        hdr << "<g transform='translate(" << cx << " " << cy << ") scale(" << sc << " " << (sc * yDir) << ")'>";
        const std::string header = hdr.str();

        // PASS A (Background Sunburst Halo on Hearts / Cape & Pleated Ruff Collar, z = 0.46, bulge = 0.78)
        currentElevation_ = 0.46f;
        currentBulge_ = 0.78f;
        currentMaterial_ = 3;
        {
            std::ostringstream ss;
            ss << header;
            if (suit == Suit::Hearts) {
                // Radiant Golden Sunburst Rays behind the head (especially iconic on King/Queen of Hearts)
                for (int r = -6; r <= 6; ++r) {
                    float a = static_cast<float>(r) * 0.16f - kPi * 0.5f;
                    float x1 = std::cos(a) * 24.0f, y1 = -52.0f + std::sin(a) * 24.0f;
                    float x2 = std::cos(a) * 66.0f, y2 = -52.0f + std::sin(a) * 62.0f;
                    float xL = std::cos(a - 0.06f) * 36.0f, yL = -52.0f + std::sin(a - 0.06f) * 36.0f;
                    float xR = std::cos(a + 0.06f) * 36.0f, yR = -52.0f + std::sin(a + 0.06f) * 36.0f;
                    ss << "<polygon points='" << x1 << "," << y1 << " " << xL << "," << yL << " " << x2 << "," << y2 << " " << xR << "," << yR
                       << "' fill='" << goldHex << "' stroke='" << deepGoldHex << "' stroke-width='0.9'/>";
                }
            }
            if (rank == "Q" || rank == "q") {
                // High Renaissance Pleated Medici Fan Collar behind Queen's shoulders
                for (int p = -5; p <= 5; ++p) {
                    float a = static_cast<float>(p) * 0.19f - kPi * 0.5f;
                    float px = std::cos(a) * 44.0f;
                    float py = -44.0f + std::sin(a) * 36.0f;
                    ss << "<path d='M 0 -42 L " << (px - 6.0f) << " " << py << " Q " << px << " " << (py - 8.0f) << " " << (px + 6.0f) << " " << py << " Z' "
                       << "fill='" << silvHex << "' stroke='" << deepSilvHex << "' stroke-width='1.2'/>";
                }
            }
            ss << "</g></g></svg>";
            rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
        }

        // PASS B (Sculpted Repoussé Armor Torso, Pauldrons & Brocade Mantle, z = 0.78, bulge = 1.15)
        currentElevation_ = 0.78f;
        currentBulge_ = 1.15f;
        currentMaterial_ = 0;
        {
            std::ostringstream ss;
            ss << header;
            // Broad torso breastplate / royal bodice tapering to waist divider (y = 0)
            ss << "<path d='M -48 0 C -52 -24 -40 -42 -22 -46 L 22 -46 C 40 -42 52 -24 48 0 Z' "
               << "fill='" << silvHex << "' stroke='" << deepSilvHex << "' stroke-width='2.0' stroke-linejoin='round'/>";
            // Articulated Shoulder Pauldrons (Left & Right)
            for (float xSign : {-1.0f, 1.0f}) {
                ss << "<g transform='scale(" << xSign << " 1)'>";
                ss << "<path d='M 20 -44 C 42 -46 58 -32 54 -12 C 44 -8 30 -16 22 -28 Z' "
                   << "fill='" << goldHex << "' stroke='" << deepGoldHex << "' stroke-width='1.6'/>";
                ss << "<path d='M 24 -38 C 38 -38 48 -28 46 -16' fill='none' stroke='" << accGoldHex << "' stroke-width='1.8' stroke-linecap='round'/>";
                // Engraved breastplate volutes
                ss << "<path d='M 6 -10 C 20 -12 30 -24 24 -34 C 18 -38 10 -30 14 -24' fill='none' stroke='" << goldHex << "' stroke-width='2.2' stroke-linecap='round'/>";
                ss << "</g>";
            }
            // Central vertical armor/bodice ridge & waist belt
            ss << "<path d='M 0 -44 L 0 -2' stroke='" << goldHex << "' stroke-width='3.2' stroke-linecap='round'/>";
            ss << "<path d='M -50 0 L 50 0' stroke='" << goldHex << "' stroke-width='3.6' stroke-linecap='round'/>";
            ss << "</g></g></svg>";
            rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
        }

        // PASS C (High-Relief Sculpted Face, Hair/Beard Volutes, Crown & Weapons, z = 1.12, bulge = 1.45)
        currentElevation_ = 1.12f;
        currentBulge_ = 1.45f;
        currentMaterial_ = 0;
        {
            std::ostringstream ss;
            ss << header;
            // Neck column
            ss << "<rect x='-9' y='-52' width='18' height='14' rx='5' fill='" << silvHex << "' stroke='" << deepSilvHex << "' stroke-width='1.4'/>";

            // Flowing Hair Curls (Left & Right)
            for (float xSign : {-1.0f, 1.0f}) {
                ss << "<g transform='scale(" << xSign << " 1)'>";
                ss << "<path d='M 12 -74 C 24 -72 28 -58 22 -48 C 16 -42 10 -48 14 -54' fill='" << goldHex << "' stroke='" << deepGoldHex << "' stroke-width='1.5'/>";
                ss << "<path d='M 14 -64 C 26 -60 28 -46 20 -38' fill='none' stroke='" << accGoldHex << "' stroke-width='1.6' stroke-linecap='round'/>";
                ss << "</g>";
            }

            // Sculpted Renaissance Cranium & Facial Mask
            ss << "<path d='M -15 -72 C -16 -56 -11 -44 0 -43 C 11 -44 16 -56 15 -72 C 14 -84 -14 -84 -15 -72 Z' "
               << "fill='" << accSilvHex << "' stroke='" << deepSilvHex << "' stroke-width='1.6'/>";
            // Brow ridge, nose bridge & cheekbones (chiseled relief detail)
            ss << "<path d='M -10 -67 Q -5 -70 0 -67 Q 5 -70 10 -67' fill='none' stroke='" << deepSilvHex << "' stroke-width='1.6' stroke-linecap='round'/>";
            ss << "<ellipse cx='-5.5' cy='-64' rx='2.4' ry='1.4' fill='" << deepSilvHex << "'/>";
            ss << "<ellipse cx='5.5' cy='-64' rx='2.4' ry='1.4' fill='" << deepSilvHex << "'/>";
            ss << "<path d='M 0 -67 L -1.8 -56 L 0 -54.5 L 1.8 -56 Z' fill='" << accSilvHex << "' stroke='" << deepSilvHex << "' stroke-width='0.9'/>";

            if (rank == "K" || rank == "k") {
                // Bearded Imperial Sovereign: Lush symmetrical mustache & flowing volute beard
                ss << "<path d='M 0 -52 C -8 -54 -16 -48 -14 -38 C -10 -30 -4 -28 0 -26 C 4 -28 10 -30 14 -38 C 16 -48 8 -54 0 -52 Z' "
                   << "fill='" << silvHex << "' stroke='" << deepSilvHex << "' stroke-width='1.5'/>";
                ss << "<path d='M 0 -53 C -6 -55 -12 -52 -15 -48 M 0 -53 C 6 -55 12 -52 15 -48' fill='none' stroke='" << accSilvHex << "' stroke-width='1.8' stroke-linecap='round'/>";
                ss << "<path d='M -5 -46 C -10 -40 -8 -32 -2 -30 M 5 -46 C 10 -40 8 -32 2 -30' fill='none' stroke='" << accSilvHex << "' stroke-width='1.4' stroke-linecap='round'/>";
            } else {
                // Sculpted classical lips & chin
                ss << "<path d='M -4.5 -51 Q 0 -49.5 4.5 -51' fill='none' stroke='" << deepSilvHex << "' stroke-width='1.3' stroke-linecap='round'/>";
            }

            // Royal Crown / Tiara / Knight Plume Crest (z = 1.24)
            if (rank == "K" || rank == "k") {
                // Heavy Imperial Arched Crown
                ss << "<path d='M -18 -75 L -22 -94 L -10 -84 L 0 -98 L 10 -84 L 22 -94 L 18 -75 Z' "
                   << "fill='" << goldHex << "' stroke='" << deepGoldHex << "' stroke-width='1.6' stroke-linejoin='round'/>";
                ss << "<path d='M -18 -75 Q 0 -79 18 -75' fill='none' stroke='" << accGoldHex << "' stroke-width='2.4' stroke-linecap='round'/>";
            } else if (rank == "Q" || rank == "q") {
                // Scalloped Renaissance Tiara
                ss << "<path d='M -16 -75 C -14 -88 -6 -84 0 -95 C 6 -84 14 -88 16 -75 Z' "
                   << "fill='" << goldHex << "' stroke='" << deepGoldHex << "' stroke-width='1.5' stroke-linejoin='round'/>";
            } else {
                // Cavalier / Knight Visor Fillet & Plume
                ss << "<path d='M -16 -74 Q 0 -82 16 -74 L 14 -79 Q 0 -88 -14 -79 Z' fill='" << goldHex << "' stroke='" << deepGoldHex << "' stroke-width='1.4'/>";
            }

            // Suit-Specific Weapons & Royal Props
            if (rank == "J" || rank == "j") {
                // Halberd / Lance / Sword rising beside the right shoulder
                ss << "<line x1='38' y1='0' x2='48' y2='-92' stroke='" << goldHex << "' stroke-width='3.0' stroke-linecap='round'/>";
                ss << "<path d='M 48 -98 L 56 -78 L 46 -74 L 40 -80 Z' fill='" << accSilvHex << "' stroke='" << deepSilvHex << "' stroke-width='1.3'/>";
            } else if (rank == "K" || rank == "k") {
                // Royal Scepter
                ss << "<line x1='-38' y1='0' x2='-46' y2='-82' stroke='" << goldHex << "' stroke-width='3.2' stroke-linecap='round'/>";
                ss << "<circle cx='-46' cy='-86' r='5.5' fill='" << goldHex << "' stroke='" << deepGoldHex << "' stroke-width='1.3'/>";
            }

            ss << "</g></g></svg>";
            rasterizeVectorFragment(ss.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
        }

        // PASS D (Chest & Crown Gem Inlays using drawGemPip so they glow in 3D!)
        drawGemPip(suit, cx, cy - yDir * (22.0f * sc), 18.0f * sc, gemColor, goldColor);
        if (suit == Suit::Diamonds) {
            // Floating faceted ruby diamonds flanking the character bust (matching J♦, Q♦, K♦ in the reference sheet!)
            drawGemPip(Suit::Diamonds, cx - 54.0f * sc, cy - yDir * (56.0f * sc), 16.0f * sc, gemColor, goldColor, "faceted_gem");
            drawGemPip(Suit::Diamonds, cx + 54.0f * sc, cy - yDir * (56.0f * sc), 16.0f * sc, gemColor, goldColor, "faceted_gem");
        }
    };

    renderHalfBust(1.0f);
    renderHalfBust(-1.0f);

    currentElevation_ = prevElev;
    currentBulge_ = prevBulge;
    currentMaterial_ = prevMat;
}

void CardCanvas::drawSculptedVector(const std::string& evecPayload, float x, float y, float w, float h,
                                    float zMin, float zMax, float bulge) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, evecPayload, x, y, w, h, zMin, zMax, bulge]() {
            drawSculptedVector(evecPayload, x, y, w, h, zMin, zMax, bulge);
        });
    }
    if (evecPayload.empty()) return;

    const VectorImage* img = VectorImage::parseCached(evecPayload);
    if (!img || img->empty()) return;

    const float dstX = state_.tx + state_.a * x;
    const float dstY = state_.ty + state_.d * y;
    const float dstW = (w > 0.0f) ? w * std::abs(state_.a) : img->width * std::abs(state_.a);
    const float dstH = (h > 0.0f) ? h * std::abs(state_.d) : img->height * std::abs(state_.d);

    const float prevElev = currentElevation_;
    const float prevBulge = currentBulge_;
    currentBulge_ = bulge;

    VectorRasterizer::rasterizeShapesTight(
        *img, dstX, dstY, dstW, dstH, false, width_, height_,
        [this, zMin, zMax](int idx, int shapeCount, int boxX, int boxY, int boxW, int boxH, const uint8_t* rgba) {
            float t = (shapeCount > 1) ? (static_cast<float>(idx) / static_cast<float>(shapeCount - 1)) : 0.5f;
            currentElevation_ = zMin + t * (zMax - zMin);
            compositeBuffer(rgba, boxW, boxH, static_cast<float>(boxX), static_cast<float>(boxY),
                            static_cast<float>(boxW), static_cast<float>(boxH));
        });

    currentElevation_ = prevElev;
    currentBulge_ = prevBulge;
}

void CardCanvas::applyFinish(const std::string& style, float lightAzimuth, float lightElevation,
                             float aoIntensity, float reliefDepth, uint32_t patinaColor,
                             uint32_t highlightColor, float paperGrain, float inkBleed) {
    if (rgba_.empty() || width_ <= 0 || height_ <= 0) return;

    if (style == "flat" || style == "none" || style.empty()) {
        return;
    }

    if (style == "hand_sketched") {
        const size_t totalPixels = static_cast<size_t>(width_ * height_);
        for (size_t i = 0; i < totalPixels; ++i) {
            uint8_t a = rgba_[i * 4 + 3];
            if (a == 0) continue;

            int px = static_cast<int>(i % width_);
            int py = static_cast<int>(i / width_);

            uint32_t h = static_cast<uint32_t>(px * 374761393 + py * 668265263);
            h = (h ^ (h >> 13)) * 1274126177;
            float n = static_cast<float>(h & 0xFFFF) / 65535.0f;

            float grainMod = 1.0f + (n - 0.5f) * paperGrain;
            rgba_[i * 4 + 0] = static_cast<uint8_t>(std::clamp(static_cast<float>(rgba_[i * 4 + 0]) * grainMod, 0.0f, 255.0f));
            rgba_[i * 4 + 1] = static_cast<uint8_t>(std::clamp(static_cast<float>(rgba_[i * 4 + 1]) * grainMod, 0.0f, 255.0f));
            rgba_[i * 4 + 2] = static_cast<uint8_t>(std::clamp(static_cast<float>(rgba_[i * 4 + 2]) * grainMod, 0.0f, 255.0f));

            if (inkBleed > 0.0f && a > 10 && a < 245) {
                float bleedOffset = (n - 0.5f) * inkBleed * 40.0f;
                rgba_[i * 4 + 3] = static_cast<uint8_t>(std::clamp(static_cast<float>(a) + bleedOffset, 0.0f, 255.0f));
            }
        }
        return;
    }

    if (style == "relief") {
        const int w = width_;
        const int h = height_;
        const size_t totalPixels = static_cast<size_t>(w * h);
        const float scaleFactor = std::clamp(static_cast<float>(std::min(w, h)) / 360.0f, 0.5f, 4.0f);

        if (reliefMask_.size() < totalPixels) {
            reliefMask_.assign(totalPixels, 0.0f);
            reliefLobeMask_.assign(totalPixels, 0.0f);
            reliefDetail_.assign(totalPixels, 0.0f);
            reliefElevation_.assign(totalPixels, 0.0f);
            reliefBulge_.assign(totalPixels, 0.0f);
            reliefMaterial_.assign(totalPixels, 0);
        }

        // Check whether foreground primitives were recorded in reliefMask_.
        // If not (e.g. raw buffer composite), synthesize mask from color distance to card plate.
        bool hasRecordedMask = false;
        for (size_t i = 0; i < totalPixels; i += 16) {
            if (reliefMask_[i] > 0.05f) {
                hasRecordedMask = true;
                break;
            }
        }
        if (!hasRecordedMask) {
            size_t sampleIdx = static_cast<size_t>((h / 8) * w + (w / 2));
            float bgR = static_cast<float>(rgba_[sampleIdx * 4 + 0]);
            float bgG = static_cast<float>(rgba_[sampleIdx * 4 + 1]);
            float bgB = static_cast<float>(rgba_[sampleIdx * 4 + 2]);
            for (size_t i = 0; i < totalPixels; ++i) {
                float r = static_cast<float>(rgba_[i * 4 + 0]);
                float g = static_cast<float>(rgba_[i * 4 + 1]);
                float b = static_cast<float>(rgba_[i * 4 + 2]);
                float a = static_cast<float>(rgba_[i * 4 + 3]) / 255.0f;
                float diff = (std::abs(r - bgR) + std::abs(g - bgG) + std::abs(b - bgB)) / (3.0f * 255.0f);
                float m = std::clamp(diff * 4.5f, 0.0f, 1.0f) * a;
                reliefMask_[i] = m;
                float lum = (0.299f * r + 0.587f * g + 0.114f * b) / 255.0f;
                reliefLobeMask_[i] = (lum > 0.18f) ? m : 0.0f;
                reliefDetail_[i] = (lum - 0.35f) * 0.6f * m;
                reliefElevation_[i] = m * 0.75f;
                reliefBulge_[i] = m * 1.0f;
            }
        }

        thread_local static std::vector<float> lobeSeed;
        thread_local static std::vector<float> distLobe;
        thread_local static std::vector<float> distMacro;
        thread_local static std::vector<float> blur1;
        thread_local static std::vector<float> blur2;
        thread_local static std::vector<float> blur3;
        thread_local static std::vector<float> elevBlur;
        thread_local static std::vector<float> detailSmooth;
        thread_local static std::vector<float> heightRaw;
        thread_local static std::vector<float> height;
        thread_local static std::vector<float> tmpBuf;
        thread_local static std::vector<float> pingBuf;

        if (blur1.size() < totalPixels) {
            lobeSeed.resize(totalPixels);
            distLobe.resize(totalPixels);
            distMacro.resize(totalPixels);
            blur1.resize(totalPixels);
            blur2.resize(totalPixels);
            blur3.resize(totalPixels);
            elevBlur.resize(totalPixels);
            detailSmooth.resize(totalPixels);
            heightRaw.resize(totalPixels);
            height.resize(totalPixels);
            tmpBuf.resize(totalPixels);
            pingBuf.resize(totalPixels);
        }

        // Build lobeSeed from reliefLobeMask_ AND intra-layer Z-elevation cliffs:
        // Wherever a higher-elevation scroll overhangs a lower-elevation layer (z - zNbr > 0.12),
        // zero out lobeSeed along the cliff so the upper scroll domes into a full 3D cushion right at the overlap!
        for (int y = 0; y < h; ++y) {
            size_t row = static_cast<size_t>(y * w);
            size_t rowUp = static_cast<size_t>(std::max(0, y - 1) * w);
            size_t rowDn = static_cast<size_t>(std::min(h - 1, y + 1) * w);
            for (int x = 0; x < w; ++x) {
                size_t idx = row + x;
                float seed = reliefLobeMask_[idx];
                float zCur = reliefElevation_[idx];
                int xm1 = std::max(0, x - 1);
                int xp1 = std::min(w - 1, x + 1);
                if (zCur - reliefElevation_[row + xm1] > 0.12f ||
                    zCur - reliefElevation_[row + xp1] > 0.12f ||
                    zCur - reliefElevation_[rowUp + x] > 0.12f ||
                    zCur - reliefElevation_[rowDn + x] > 0.12f) {
                    seed = 0.0f;
                }
                lobeSeed[idx] = seed;
            }
        }

        // 1. Eikonal Distance-Transform Domes + Multi-Tier Elevation & Bulge Pyramid
        const float maxLobeDist = 8.5f * scaleFactor;
        const float maxMacroDist = 20.0f * scaleFactor;
        chamferDistance2Pass(lobeSeed, distLobe, w, h, maxLobeDist);
        chamferDistance2Pass(reliefMask_, distMacro, w, h, maxMacroDist);

        const int r1 = std::max(1, static_cast<int>(std::round(2.0f * scaleFactor)));
        const int r2 = std::max(2, static_cast<int>(std::round(6.0f * scaleFactor)));
        const int r3 = std::max(4, static_cast<int>(std::round(15.0f * scaleFactor)));

        separableTentBlur(lobeSeed, blur1, tmpBuf, pingBuf, w, h, r1);
        separableTentBlur(reliefMask_, blur2, tmpBuf, pingBuf, w, h, r2);
        separableTentBlur(reliefMask_, blur3, tmpBuf, pingBuf, w, h, r3);
        separableTentBlur(reliefElevation_, elevBlur, tmpBuf, pingBuf, w, h, r2);
        separableBoxBlur(reliefDetail_, detailSmooth, tmpBuf, w, h, std::max(1, static_cast<int>(std::round(1.0f * scaleFactor))));

        for (size_t i = 0; i < totalPixels; ++i) {
            float m = reliefMask_[i];
            float zElev = reliefElevation_[i];
            float bulge = reliefBulge_[i];
            float dLobe = std::clamp(distLobe[i] / maxLobeDist, 0.0f, 1.0f);
            float dMacro = std::clamp(distMacro[i] / maxMacroDist, 0.0f, 1.0f);

            // True circular / parabolic dome profile: sqrt(d * (2 - d)) rises steeply at edges and rounds over the crest
            float domeLobe = std::sqrt(std::max(0.0f, dLobe * (2.0f - dLobe)));
            float domeMacro = std::sqrt(std::max(0.0f, dMacro * (2.0f - dMacro)));

            float b1 = blur1[i];
            float b2 = blur2[i];

            float skirtBevel = 0.12f * b1;
            // Multi-tier base elevation (zElev) + bulge-scaled spherical dome inflation
            float tierBase = m * (0.42f * zElev + 0.12f * elevBlur[i]);
            float cushionVolume = m * bulge * (0.58f * domeLobe + 0.24f * domeMacro + 0.16f * b2);
            float carvedDetail = 0.50f * detailSmooth[i] + 0.26f * reliefDetail_[i];

            heightRaw[i] = skirtBevel + tierBase + cushionVolume + carvedDetail;
        }

        // Smooth the combined heightfield with a 2px tent filter for smooth C1-continuous normals
        separableTentBlur(heightRaw, height, tmpBuf, pingBuf, w, h, std::max(1, static_cast<int>(std::round(1.6f * scaleFactor))));
        // Also compute a 3px-blurred height reference in heightRaw for local curvature/ridge detection
        separableBoxBlur(height, heightRaw, tmpBuf, w, h, std::max(2, static_cast<int>(std::round(3.0f * scaleFactor))));

        // 2. Lighting Setup (Screen-space Y points down, so +sin(az) in math is -Y in screen space)
        const float azRad = lightAzimuth * (kPi / 180.0f);
        const float elRad = std::clamp(lightElevation, 12.0f, 82.0f) * (kPi / 180.0f);
        const float lx = std::cos(elRad) * std::cos(azRad);
        const float ly = -std::cos(elRad) * std::sin(azRad);
        const float lz = std::sin(elRad);

        float hx = lx, hy = ly, hz = lz + 1.0f;
        float hLen = std::sqrt(hx * hx + hy * hy + hz * hz);
        hx /= hLen; hy /= hLen; hz /= hLen;

        // Secondary rim / counter-fill light from opposite azimuth for studio 3D edge definition
        float lx2 = -lx * 0.85f;
        float ly2 = -ly * 0.85f;
        float lz2 = 0.52f;
        float l2Len = std::sqrt(lx2 * lx2 + ly2 * ly2 + lz2 * lz2);
        lx2 /= l2Len; ly2 /= l2Len; lz2 /= l2Len;

        float hx2 = lx2, hy2 = ly2, hz2 = lz2 + 1.0f;
        float h2Len = std::sqrt(hx2 * hx2 + hy2 * hy2 + hz2 * hz2);
        hx2 /= h2Len; hy2 /= h2Len; hz2 /= h2Len;

        const float rayHorizLen = std::hypot(lx, ly);
        const float rayDirX = (rayHorizLen > 1e-4f) ? (lx / rayHorizLen) : -0.707f;
        const float rayDirY = (rayHorizLen > 1e-4f) ? (ly / rayHorizLen) : -0.707f;
        const float rayTanEl = std::tan(elRad) * 0.055f / scaleFactor;

        const bool hasCustomPatina = (patinaColor != 0);
        const float patR = hasCustomPatina ? static_cast<float>((patinaColor >> 16) & 0xFF) / 255.0f : 0.04f;
        const float patG = hasCustomPatina ? static_cast<float>((patinaColor >> 8) & 0xFF) / 255.0f : 0.045f;
        const float patB = hasCustomPatina ? static_cast<float>(patinaColor & 0xFF) / 255.0f : 0.06f;

        const bool hasCustomHl = (highlightColor != 0);
        const float hlR = hasCustomHl ? static_cast<float>((highlightColor >> 16) & 0xFF) / 255.0f : 1.0f;
        const float hlG = hasCustomHl ? static_cast<float>((highlightColor >> 8) & 0xFF) / 255.0f : 0.96f;
        const float hlB = hasCustomHl ? static_cast<float>(highlightColor & 0xFF) / 255.0f : 0.86f;

        const float normalStrength = (reliefDepth * 2.85f) / scaleFactor;
        const float aoStrength = aoIntensity / 1.35f;

        // 3. Per-Pixel 3D Relief & Material-Aware PBR Shading
        // Capture raw pointers from this thread's thread_local scratch buffers before entering OpenMP
        const float* heightPtr    = height.data();
        const float* heightRawPtr = heightRaw.data();
        const float* lobeSeedPtr  = lobeSeed.data();
        const float* distLobePtr  = distLobe.data();
        const float* blur1Ptr     = blur1.data();
        const float* blur2Ptr     = blur2.data();
        const float* blur3Ptr     = blur3.data();
        const float* elevBlurPtr  = elevBlur.data();

        #pragma omp parallel for schedule(static)
        for (int y = 0; y < h; ++y) {
            int ym1 = std::max(0, y - 1);
            int yp1 = std::min(h - 1, y + 1);
            int ym2 = std::max(0, y - 2);
            int yp2 = std::min(h - 1, y + 2);

            size_t rowIdx = static_cast<size_t>(y * w);
            size_t rowM1 = static_cast<size_t>(ym1 * w);
            size_t rowP1 = static_cast<size_t>(yp1 * w);
            size_t rowM2 = static_cast<size_t>(ym2 * w);
            size_t rowP2 = static_cast<size_t>(yp2 * w);

            for (int x = 0; x < w; ++x) {
                size_t idx = rowIdx + x;
                uint8_t curA = rgba_[idx * 4 + 3];
                if (curA <= 2) continue;

                int xm1 = std::max(0, x - 1);
                int xp1 = std::min(w - 1, x + 1);
                int xm2 = std::max(0, x - 2);
                int xp2 = std::min(w - 1, x + 2);

                float hCenter = heightPtr[idx];

                // Dual-scale gradient for crisp filigree details + smooth broad domes
                float gx1 = (heightPtr[rowIdx + xp1] - heightPtr[rowIdx + xm1]) * 0.5f;
                float gy1 = (heightPtr[rowP1 + x] - heightPtr[rowM1 + x]) * 0.5f;
                float gx2 = (heightPtr[rowIdx + xp2] - heightPtr[rowIdx + xm2]) * 0.25f;
                float gy2 = (heightPtr[rowP2 + x] - heightPtr[rowM2 + x]) * 0.25f;

                float dzdx = (gx1 * 0.65f + gx2 * 0.35f) * normalStrength;
                float dzdy = (gy1 * 0.65f + gy2 * 0.35f) * normalStrength;

                float nx = -dzdx;
                float ny = -dzdy;
                float nz = 1.0f;
                float invLen = 1.0f / std::sqrt(nx * nx + ny * ny + nz * nz);
                nx *= invLen; ny *= invLen; nz *= invLen;

                // Local convexity / ridge curvature (+ on sculpted crests, - in carved creases)
                float localMeanH = heightRawPtr[idx];
                float curvature = (hCenter - localMeanH) * 6.0f;
                float ridge = std::clamp(curvature, -1.0f, 1.0f);
                float crevice = std::max(0.0f, -curvature);

                // Multi-scale Ambient Occlusion (tight crevices + elevation step overhang + base-plate contact halo)
                float m = reliefMask_[idx];
                float mLobe = lobeSeedPtr[idx];
                float zElev = reliefElevation_[idx];
                float bulge = reliefBulge_[idx];
                float undercutCrease = m * (1.0f - mLobe) * 0.62f;
                float stepOverhangOcc = std::max(0.0f, elevBlurPtr[idx] - zElev) * 1.45f;
                float pocketOcc = std::max(0.0f, blur2Ptr[idx] * 0.68f - hCenter) * 1.15f;
                float baseContact = (1.0f - m * 0.88f) * (0.48f * blur1Ptr[idx] + 0.36f * blur2Ptr[idx] + 0.16f * blur3Ptr[idx]);
                float aoOcc = (crevice * 0.78f + undercutCrease + stepOverhangOcc + pocketOcc + baseContact * 0.85f) * aoStrength;
                float aoVal = std::clamp(1.0f - aoOcc, 0.10f, 1.0f);

                // Ray-marched directional horizon shadow along the key light vector
                float shadowAccum = 0.0f;
                constexpr float kRaySteps[6] = {1.5f, 3.2f, 5.5f, 8.5f, 12.0f, 16.5f};
                for (float stepBase : kRaySteps) {
                    float d = stepBase * scaleFactor;
                    int sx = std::clamp(static_cast<int>(std::round(static_cast<float>(x) + rayDirX * d)), 0, w - 1);
                    int sy = std::clamp(static_cast<int>(std::round(static_cast<float>(y) + rayDirY * d)), 0, h - 1);
                    float hSample = heightPtr[static_cast<size_t>(sy * w + sx)];
                    float blocker = (hSample - hCenter) - d * rayTanEl;
                    if (blocker > 0.0f) {
                        shadowAccum = std::max(shadowAccum, std::clamp(blocker * 3.2f, 0.0f, 1.0f));
                    }
                }
                float castShadow = shadowAccum * std::clamp(aoStrength * 0.85f, 0.0f, 1.0f);

                // Base unlit color & material classification
                float r0 = static_cast<float>(rgba_[idx * 4 + 0]) / 255.0f;
                float g0 = static_cast<float>(rgba_[idx * 4 + 1]) / 255.0f;
                float b0 = static_cast<float>(rgba_[idx * 4 + 2]) / 255.0f;
                float lum0 = 0.299f * r0 + 0.587f * g0 + 0.114f * b0;
                uint8_t matTag = reliefMaterial_[idx];

                // 1) Gold / Warm Metallicity weight (preserves warm gold tone in highlights & bronze shadows)
                float warmChroma = (r0 - b0) + 0.55f * (g0 - b0);
                float wGold = std::clamp((warmChroma - 0.06f) / 0.28f, 0.0f, 1.0f) *
                              std::clamp((lum0 - 0.10f) / 0.22f, 0.0f, 1.0f) *
                              std::clamp(1.4f - std::abs(r0 - g0 * 1.26f) * 2.2f, 0.0f, 1.0f);
                if (matTag == 3) wGold = std::max(wGold, 0.92f);

                // 2) Dark Carved Onyx / Polished Obsidian weight (lets dark foregrounds gleam in 3D)
                float wDark = std::clamp((0.36f - lum0) / 0.26f, 0.0f, 1.0f) *
                              std::clamp(m * 1.4f + blur1Ptr[idx] * 0.4f, 0.0f, 1.0f);
                if (matTag == 4) wDark = std::max(wDark, 0.92f);

                // 3) Translucent Cabochon / Faceted Gemstone weight (Material Branch D: wGem)
                float redChroma = r0 - std::max(g0, b0);
                float wGem = (matTag == 1 || matTag == 2)
                    ? std::clamp(m * 1.25f, 0.0f, 1.0f)
                    : (std::clamp((redChroma - 0.28f) / 0.22f, 0.0f, 1.0f) *
                       std::clamp((bulge - 1.38f) / 0.25f, 0.0f, 1.0f) * m);
                if (wGem > 0.05f) {
                    wGold *= (1.0f - wGem);
                    wDark *= (1.0f - wGem);
                }

                // Lighting dot products
                float nDotL1 = std::max(0.0f, nx * lx + ny * ly + nz * lz);
                float nDotL2 = std::max(0.0f, nx * lx2 + ny * ly2 + nz * lz2);
                float nDotH1 = std::max(0.0f, nx * hx + ny * hy + nz * hz);
                float nDotH2 = std::max(0.0f, nx * hx2 + ny * hy2 + nz * hz2);
                float fresnel = std::clamp(1.0f - nz, 0.0f, 1.0f);
                float slopeMag = std::hypot(nx, ny);

                // Camera-proximity exposure factor: high-elevation / high-bulge C-scrolls catch brighter
                // studio light, while low-elevation under-foliage and sunken basins sit deeper in space.
                float elevProximity = (m > 0.05f) ? std::clamp(0.84f + 0.22f * zElev, 0.72f, 1.24f) : 1.0f;

                float directLight = nDotL1 * (1.0f - castShadow * 0.84f);
                float relSlopeLight = (directLight - lz * 0.74f) * 1.45f + nDotL2 * 0.24f + std::max(0.0f, ridge) * 0.22f;
                float diffMod = std::clamp(0.88f + relSlopeLight, 0.12f, 1.62f) * elevProximity * aoVal * (1.0f - castShadow * 0.48f);

                // Apply diffuse lighting with warm bronze shadow roll-off for gold-ish colors
                float rDiff = r0 * diffMod;
                float gDiff = g0 * diffMod;
                float bDiff = b0 * diffMod;

                if (wGold > 0.01f) {
                    float clMod = std::max(0.05f, diffMod);
                    float goldR = r0 * std::pow(clMod, 0.80f);
                    float goldG = g0 * std::pow(clMod, 1.04f);
                    float goldB = b0 * std::pow(clMod, 1.52f);
                    rDiff = rDiff * (1.0f - wGold) + goldR * wGold;
                    gDiff = gDiff * (1.0f - wGold) + goldG * wGold;
                    bDiff = bDiff * (1.0f - wGold) + goldB * wGold;
                }

                // Multi-lobe Specular & Grazing Rim Reflections
                // Gate specular by slope/curvature and active material weights so flat/background pixels skip pows
                float wOther = std::max(0.0f, 1.0f - wDark - wGold - wGem) * std::clamp(m * 1.2f, 0.0f, 1.0f);
                float slopeGate = std::clamp(slopeMag * 2.3f + std::max(0.0f, ridge) * 0.7f, 0.0f, 1.0f);
                float specBroad = 0.0f, specMid = 0.0f, specSharp = 0.0f, specRim = 0.0f, ridgeGlint = 0.0f;
                if (wDark > 0.01f || wGold > 0.01f || wOther > 0.01f) {
                    float bulgeSpecBoost = std::clamp(0.75f + 0.30f * bulge, 0.60f, 1.35f);
                    float shadowVis = (1.0f - castShadow * 0.88f) * (0.25f + 0.75f * aoVal) * bulgeSpecBoost;
                    float h1_2 = nDotH1 * nDotH1;
                    float h1_4 = h1_2 * h1_2;
                    float h1_7 = h1_4 * h1_2 * nDotH1;
                    float h1_8 = h1_4 * h1_4;
                    float h1_16 = h1_8 * h1_8;
                    float h1_20 = h1_16 * h1_4;
                    float h1_52 = (h1_16 * h1_16) * h1_16 * h1_4;
                    float h2_2 = nDotH2 * nDotH2;
                    float h2_5 = h2_2 * h2_2 * nDotH2;
                    specBroad = h1_7 * slopeGate * (0.35f + 0.65f * fresnel) * shadowVis;
                    specMid   = h1_20 * slopeGate * shadowVis;
                    specSharp = h1_52 * (0.25f + 0.75f * slopeGate) * shadowVis;
                    specRim   = h2_5 * fresnel * aoVal * 0.65f;
                    ridgeGlint = std::max(0.0f, ridge) * h1_4 * shadowVis * 0.45f;
                }

                float rOut = rDiff;
                float gOut = gDiff;
                float bOut = bDiff;

                // A) Dark Carved Onyx / Burnished Pewter Specular (Additive so black shines with 3D depth)
                if (wDark > 0.01f) {
                    float onyxSheen = wDark * (specBroad * 0.36f + specMid * 0.48f + specRim * 0.32f + ridgeGlint * 0.65f);
                    float onyxGlint = wDark * (specSharp * 0.62f);
                    // Warm silver-pewter studio reflection on slopes + crisp highlight on peak ridges
                    rOut += onyxSheen * 0.84f + onyxGlint * hlR;
                    gOut += onyxSheen * 0.80f + onyxGlint * hlG;
                    bOut += onyxSheen * 0.76f + onyxGlint * hlB;
                }

                // B) Metallic Gold Specular (Self-tinted warm 24k gold sheen + champagne peak glint)
                if (wGold > 0.01f) {
                    float maxC = std::max({r0, g0, b0, 0.01f});
                    float metalTintR = std::min(1.0f, (r0 / maxC) * 0.5f + 0.50f);
                    float metalTintG = std::min(1.0f, (g0 / maxC) * 0.5f + 0.42f);
                    float metalTintB = std::min(1.0f, (b0 / maxC) * 0.4f + 0.16f);

                    float goldSheen = wGold * (specBroad * 0.28f + specMid * 0.46f + specRim * 0.24f + ridgeGlint * 0.55f);
                    float goldSparkle = wGold * (specSharp * 0.52f);

                    rOut += goldSheen * metalTintR + goldSparkle * hlR;
                    gOut += goldSheen * metalTintG + goldSparkle * hlG;
                    bOut += goldSheen * metalTintB + goldSparkle * hlB;
                }

                // D) Translucent Cabochon & Faceted Gemstones (Beer-Lambert Rim + Subsurface Caustic Belly Glow + Fresnel Window)
                if (wGem > 0.01f) {
                    float dLobeNorm = std::clamp(distLobePtr[idx] / maxLobeDist, 0.0f, 1.0f);
                    // 1. Beer-Lambert optical edge absorption near the collet bezel (dLobeNorm -> 0)
                    float edgeTrans = std::pow( std::clamp(dLobeNorm * 2.2f, 0.06f, 1.0f), 0.65f );
                    // 2. Internal subsurface caustic belly glow on the slope opposite the key light (-N_xy . L_xy > 0)
                    float oppLight = std::clamp(-(nx * lx + ny * ly) * 1.45f, 0.0f, 1.0f);
                    float causticBell = std::sin(std::clamp(dLobeNorm * 1.25f, 0.0f, 1.0f) * kPi);
                    float causticGlow = std::pow(oppLight, 1.25f) * causticBell * (1.0f - castShadow * 0.45f);
                    // 3. Faceted crystal planar sheet refraction (when matTag == 2)
                    float facetGlow = (matTag == 2)
                        ? (std::clamp(oppLight * 0.85f + nDotL2 * 0.65f, 0.0f, 1.0f) * 0.55f + std::max(0.0f, ridge) * 0.45f)
                        : 0.0f;
                    // 4. Razor-sharp dielectric crystal window reflection on upper-left crown
                    float gh1_2 = nDotH1 * nDotH1;
                    float gh1_4 = gh1_2 * gh1_2;
                    float gh1_8 = gh1_4 * gh1_4;
                    float gh1_16 = gh1_8 * gh1_8;
                    float gh1_18 = gh1_16 * gh1_2;
                    float gh1_32 = gh1_16 * gh1_16;
                    float gh1_76 = (gh1_32 * gh1_32) * gh1_8 * gh1_4;
                    float gh2_2 = nDotH2 * nDotH2;
                    float gh2_6 = gh2_2 * gh2_2 * gh2_2;
                    float gemWindowSpec = (gh1_76 * 0.92f + gh1_18 * 0.28f * slopeGate) *
                                          (1.0f - castShadow * 0.75f);
                    float gemRimBounce = gh2_6 * fresnel * 0.48f;

                    float gemR = r0 * (0.28f + 0.78f * edgeTrans * aoVal) + (causticGlow * 0.95f + facetGlow * 0.70f + gemRimBounce * 0.45f) * std::min(1.0f, r0 * 1.55f + 0.25f);
                    float gemG = g0 * (0.18f + 0.65f * edgeTrans * aoVal) + (causticGlow * 0.24f + facetGlow * 0.18f) * std::min(1.0f, r0 * 1.2f) + (causticGlow + facetGlow) * g0 * 0.85f;
                    float gemB = b0 * (0.18f + 0.65f * edgeTrans * aoVal) + (causticGlow * 0.20f + facetGlow * 0.16f) * std::min(1.0f, b0 * 1.3f + 0.08f);

                    gemR += gemWindowSpec * 1.0f;
                    gemG += gemWindowSpec * 0.97f;
                    gemB += gemWindowSpec * 0.94f;

                    rOut = rOut * (1.0f - wGem) + gemR * wGem;
                    gOut = gOut * (1.0f - wGem) + gemG * wGem;
                    bOut = bOut * (1.0f - wGem) + gemB * wGem;
                }

                // C) Standard Dielectric Specular (e.g. Painted Enamel, Ivory, Silver/Pewter)
                if (wOther > 0.01f) {
                    float coatSpec = wOther * (specBroad * 0.14f + specMid * 0.32f + specSharp * 0.45f + specRim * 0.16f + ridgeGlint * 0.35f);
                    rOut += coatSpec * hlR;
                    gOut += coatSpec * hlG;
                    bOut += coatSpec * hlB;
                }

                // Deep crevice patina tinting in recessed pockets
                if (aoVal < 0.68f && hasCustomPatina) {
                    float pw = ((0.68f - aoVal) / 0.68f) * 0.45f;
                    rOut = rOut * (1.0f - pw) + patR * pw;
                    gOut = gOut * (1.0f - pw) + patG * pw;
                    bOut = bOut * (1.0f - pw) + patB * pw;
                }

                if (rgba_[idx * 4 + 3] == 0) {
                    // Transparent overlay canvas: convert contact AO & cast shadow into translucent shadow alpha
                    // so embossed ornaments cast authentic soft shadows onto GPU-baked backgrounds.
                    const float shadowFactor = std::clamp(1.0f - aoVal * (1.0f - castShadow * 0.48f), 0.0f, 0.88f);
                    if (shadowFactor > 0.008f) {
                        rgba_[idx * 4 + 0] = static_cast<uint8_t>(std::clamp(patR * 255.0f, 0.0f, 255.0f));
                        rgba_[idx * 4 + 1] = static_cast<uint8_t>(std::clamp(patG * 255.0f, 0.0f, 255.0f));
                        rgba_[idx * 4 + 2] = static_cast<uint8_t>(std::clamp(patB * 255.0f, 0.0f, 255.0f));
                        rgba_[idx * 4 + 3] = static_cast<uint8_t>(shadowFactor * 255.0f + 0.5f);
                    }
                } else {
                    rgba_[idx * 4 + 0] = static_cast<uint8_t>(std::clamp(rOut * 255.0f, 0.0f, 255.0f));
                    rgba_[idx * 4 + 1] = static_cast<uint8_t>(std::clamp(gOut * 255.0f, 0.0f, 255.0f));
                    rgba_[idx * 4 + 2] = static_cast<uint8_t>(std::clamp(bOut * 255.0f, 0.0f, 255.0f));
                }
            }
        }
        return;
    }
}

void CardCanvas::applyFilter(const std::string& effect, float intensity, float param1, float param2, uint32_t tintColor) {
    if (effect.empty() || effect == "none") return;
    const int w = width_;
    const int h = height_;
    if (w <= 2 || h <= 2 || rgba_.size() < static_cast<size_t>(w * h * 4)) return;

    const float mixW = std::clamp(intensity, 0.0f, 2.0f);
    if (mixW <= 1e-4f) return;

    const size_t totalPixels = static_cast<size_t>(w * h);
    const float scaleFactor = static_cast<float>(w) / 360.0f;

    thread_local static std::vector<uint8_t> srcCopy;
    thread_local static std::vector<float> chR;
    thread_local static std::vector<float> chG;
    thread_local static std::vector<float> chB;
    thread_local static std::vector<float> blurR;
    thread_local static std::vector<float> blurG;
    thread_local static std::vector<float> blurB;
    thread_local static std::vector<float> tmp1;
    thread_local static std::vector<float> tmp2;

    srcCopy = rgba_;
    if (chR.size() < totalPixels) {
        chR.resize(totalPixels);
        chG.resize(totalPixels);
        chB.resize(totalPixels);
        blurR.resize(totalPixels);
        blurG.resize(totalPixels);
        blurB.resize(totalPixels);
        tmp1.resize(totalPixels);
        tmp2.resize(totalPixels);
    }

    auto lumAt = [&](int x, int y) -> float {
        int cx = std::clamp(x, 0, w - 1);
        int cy = std::clamp(y, 0, h - 1);
        size_t i = static_cast<size_t>(cy * w + cx) * 4;
        return (0.299f * srcCopy[i + 0] + 0.587f * srcCopy[i + 1] + 0.114f * srcCopy[i + 2]) / 255.0f;
    };

    auto sobelAt = [&](int x, int y) -> float {
        float tl = lumAt(x - 1, y - 1), tc = lumAt(x, y - 1), tr = lumAt(x + 1, y - 1);
        float ml = lumAt(x - 1, y),                           mr = lumAt(x + 1, y);
        float bl = lumAt(x - 1, y + 1), bc = lumAt(x, y + 1), br = lumAt(x + 1, y + 1);
        float gx = (tr + 2.0f * mr + br) - (tl + 2.0f * ml + bl);
        float gy = (bl + 2.0f * bc + br) - (tl + 2.0f * tc + tr);
        float edge = std::hypot(gx, gy);
        if (reliefElevation_.size() == totalPixels) {
            int xm1 = std::max(0, x - 1), xp1 = std::min(w - 1, x + 1);
            int ym1 = std::max(0, y - 1), yp1 = std::min(h - 1, y + 1);
            float ezx = reliefElevation_[y * w + xp1] - reliefElevation_[y * w + xm1];
            float ezy = reliefElevation_[yp1 * w + x] - reliefElevation_[ym1 * w + x];
            edge = std::max(edge, std::hypot(ezx, ezy) * 1.35f);
        }
        return edge;
    };

    // 1. TOON / CEL SHADER
    if (effect == "toon" || effect == "cel" || effect == "cell_shaded") {
        const float levels = (param1 > 0.5f) ? std::clamp(param1, 2.0f, 16.0f) : 4.0f;
        const float edgeStrength = (param2 >= 0.0f) ? param2 : 1.0f;
        const uint32_t inkCol = (tintColor != 0) ? tintColor : 0xFF0E1015;
        const float inkR = static_cast<float>((inkCol >> 16) & 0xFF) / 255.0f;
        const float inkG = static_cast<float>((inkCol >> 8) & 0xFF) / 255.0f;
        const float inkB = static_cast<float>(inkCol & 0xFF) / 255.0f;

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                size_t idx = static_cast<size_t>(y * w + x);
                if (srcCopy[idx * 4 + 3] <= 2) continue;

                float r = srcCopy[idx * 4 + 0] / 255.0f;
                float g = srcCopy[idx * 4 + 1] / 255.0f;
                float b = srcCopy[idx * 4 + 2] / 255.0f;
                float lum = std::max(1e-4f, 0.299f * r + 0.587f * g + 0.114f * b);

                // Quantize luminance into discrete cel bands with crisp specular rim step
                float qLum = std::floor(lum * levels + 0.35f) / levels;
                if (lum > 0.82f) qLum = 1.05f;
                float ratio = std::clamp(qLum / lum, 0.15f, 1.85f);

                float tr = std::clamp(r * ratio, 0.0f, 1.0f);
                float tg = std::clamp(g * ratio, 0.0f, 1.0f);
                float tb = std::clamp(b * ratio, 0.0f, 1.0f);

                // Boost cel chroma slightly
                float qL = 0.299f * tr + 0.587f * tg + 0.114f * tb;
                tr = std::clamp(qL + (tr - qL) * 1.18f, 0.0f, 1.0f);
                tg = std::clamp(qL + (tg - qL) * 1.18f, 0.0f, 1.0f);
                tb = std::clamp(qL + (tb - qL) * 1.18f, 0.0f, 1.0f);

                // Sobel comic/cel ink outline
                float edge = sobelAt(x, y);
                float inkW = std::clamp((edge - 0.18f) * 3.8f * edgeStrength, 0.0f, 1.0f);
                tr = tr * (1.0f - inkW) + inkR * inkW;
                tg = tg * (1.0f - inkW) + inkG * inkW;
                tb = tb * (1.0f - inkW) + inkB * inkW;

                rgba_[idx * 4 + 0] = static_cast<uint8_t>(std::clamp((r * (1.0f - mixW) + tr * mixW) * 255.0f, 0.0f, 255.0f));
                rgba_[idx * 4 + 1] = static_cast<uint8_t>(std::clamp((g * (1.0f - mixW) + tg * mixW) * 255.0f, 0.0f, 255.0f));
                rgba_[idx * 4 + 2] = static_cast<uint8_t>(std::clamp((b * (1.0f - mixW) + tb * mixW) * 255.0f, 0.0f, 255.0f));
            }
        }
        return;
    }

    // 2. TILT-SHIFT (Per-Card Miniature Selective Focus / DoF)
    if (effect == "tilt_shift") {
        const float focusY = (param1 >= 0.0f && param1 <= 1.0f) ? param1 : 0.50f;
        const float focusHalfW = (param2 > 0.0f && param2 <= 1.0f) ? param2 : 0.22f;
        const int blurRad = std::max(2, static_cast<int>(std::round(5.5f * scaleFactor * std::clamp(mixW, 0.5f, 2.0f))));

        for (size_t i = 0; i < totalPixels; ++i) {
            chR[i] = srcCopy[i * 4 + 0] / 255.0f;
            chG[i] = srcCopy[i * 4 + 1] / 255.0f;
            chB[i] = srcCopy[i * 4 + 2] / 255.0f;
        }
        separableTentBlur(chR, blurR, tmp1, tmp2, w, h, blurRad);
        separableTentBlur(chG, blurG, tmp1, tmp2, w, h, blurRad);
        separableTentBlur(chB, blurB, tmp1, tmp2, w, h, blurRad);

        for (int y = 0; y < h; ++y) {
            float ny = static_cast<float>(y) / static_cast<float>(h - 1);
            float distFocus = std::max(0.0f, std::abs(ny - focusY) - focusHalfW * 0.5f);
            float dofT = std::clamp(distFocus / std::max(0.08f, 0.35f - focusHalfW * 0.3f), 0.0f, 1.0f);
            dofT = dofT * dofT * (3.0f - 2.0f * dofT); // Smoothstep CoC transition
            float effT = std::clamp(dofT * mixW, 0.0f, 1.0f);

            for (int x = 0; x < w; ++x) {
                size_t i = static_cast<size_t>(y * w + x);
                if (srcCopy[i * 4 + 3] <= 2) continue;

                float r = chR[i] * (1.0f - effT) + blurR[i] * effT;
                float g = chG[i] * (1.0f - effT) + blurG[i] * effT;
                float b = chB[i] * (1.0f - effT) + blurB[i] * effT;

                // Subtle miniature-diorama saturation & contrast boost
                float lum = 0.299f * r + 0.587f * g + 0.114f * b;
                float sat = 1.0f + 0.24f * std::min(1.0f, mixW);
                r = std::clamp(lum + (r - lum) * sat, 0.0f, 1.0f);
                g = std::clamp(lum + (g - lum) * sat, 0.0f, 1.0f);
                b = std::clamp(lum + (b - lum) * sat, 0.0f, 1.0f);

                rgba_[i * 4 + 0] = static_cast<uint8_t>(r * 255.0f);
                rgba_[i * 4 + 1] = static_cast<uint8_t>(g * 255.0f);
                rgba_[i * 4 + 2] = static_cast<uint8_t>(b * 255.0f);
            }
        }
        return;
    }

    // 3. DITHER (Ordered 4x4 Bayer Matrix Dithering)
    if (effect == "dither" || effect == "bayer") {
        constexpr float kBayer4x4[4][4] = {
            {  0.0f / 16.0f - 0.5f,  8.0f / 16.0f - 0.5f,  2.0f / 16.0f - 0.5f, 10.0f / 16.0f - 0.5f },
            { 12.0f / 16.0f - 0.5f,  4.0f / 16.0f - 0.5f, 14.0f / 16.0f - 0.5f,  6.0f / 16.0f - 0.5f },
            {  3.0f / 16.0f - 0.5f, 11.0f / 16.0f - 0.5f,  1.0f / 16.0f - 0.5f,  9.0f / 16.0f - 0.5f },
            { 15.0f / 16.0f - 0.5f,  7.0f / 16.0f - 0.5f, 13.0f / 16.0f - 0.5f,  5.0f / 16.0f - 0.5f }
        };
        const float levels = (param1 >= 2.0f) ? std::clamp(param1, 2.0f, 32.0f) : 4.0f;
        const int pxScale = (param2 >= 1.0f) ? std::clamp(static_cast<int>(std::round(param2)), 1, 8) : 1;
        const float spread = 1.0f / levels;

        for (int y = 0; y < h; ++y) {
            int sy = (y / pxScale) * pxScale;
            int by = (y / pxScale) & 3;
            for (int x = 0; x < w; ++x) {
                size_t idx = static_cast<size_t>(y * w + x);
                if (srcCopy[idx * 4 + 3] <= 2) continue;

                int sx = (x / pxScale) * pxScale;
                int bx = (x / pxScale) & 3;
                size_t sIdx = static_cast<size_t>(sy * w + sx);

                float bayer = kBayer4x4[by][bx] * spread;
                float r0 = srcCopy[sIdx * 4 + 0] / 255.0f;
                float g0 = srcCopy[sIdx * 4 + 1] / 255.0f;
                float b0 = srcCopy[sIdx * 4 + 2] / 255.0f;

                float dr = std::floor(std::clamp(r0 + bayer, 0.0f, 0.999f) * levels) / (levels - 1.0f);
                float dg = std::floor(std::clamp(g0 + bayer, 0.0f, 0.999f) * levels) / (levels - 1.0f);
                float db = std::floor(std::clamp(b0 + bayer, 0.0f, 0.999f) * levels) / (levels - 1.0f);

                float origR = srcCopy[idx * 4 + 0] / 255.0f;
                float origG = srcCopy[idx * 4 + 1] / 255.0f;
                float origB = srcCopy[idx * 4 + 2] / 255.0f;

                rgba_[idx * 4 + 0] = static_cast<uint8_t>(std::clamp((origR * (1.0f - mixW) + dr * mixW) * 255.0f, 0.0f, 255.0f));
                rgba_[idx * 4 + 1] = static_cast<uint8_t>(std::clamp((origG * (1.0f - mixW) + dg * mixW) * 255.0f, 0.0f, 255.0f));
                rgba_[idx * 4 + 2] = static_cast<uint8_t>(std::clamp((origB * (1.0f - mixW) + db * mixW) * 255.0f, 0.0f, 255.0f));
            }
        }
        return;
    }

    // 4. CRT (Per-Card Trinitron CRT Scanlines, Barrel Curvature & RGB Phosphor Mask)
    if (effect == "crt") {
        const float curvature = (param1 >= 0.0f) ? param1 : 0.10f;
        const float scanStrength = (param2 >= 0.0f) ? param2 : 0.42f;

        for (int y = 0; y < h; ++y) {
            float ny = (static_cast<float>(y) / static_cast<float>(h - 1)) * 2.0f - 1.0f;
            for (int x = 0; x < w; ++x) {
                size_t idx = static_cast<size_t>(y * w + x);
                if (srcCopy[idx * 4 + 3] <= 2) continue;

                float nx = (static_cast<float>(x) / static_cast<float>(w - 1)) * 2.0f - 1.0f;
                float r2 = nx * nx + ny * ny;
                float barrel = 1.0f + curvature * r2;
                float u = (nx * barrel + 1.0f) * 0.5f * static_cast<float>(w - 1);
                float v = (ny * barrel + 1.0f) * 0.5f * static_cast<float>(h - 1);

                float cr = 0.02f, cg = 0.02f, cb = 0.025f;
                if (u >= 0.0f && u <= static_cast<float>(w - 1) && v >= 0.0f && v <= static_cast<float>(h - 1)) {
                    int sx = static_cast<int>(std::round(u));
                    int sy = static_cast<int>(std::round(v));
                    int sxR = std::clamp(sx - 1, 0, w - 1);
                    int sxB = std::clamp(sx + 1, 0, w - 1);

                    // Subtle RGB phosphor triad subpixel separation + scanline wave
                    cr = (srcCopy[static_cast<size_t>(sy * w + sxR) * 4 + 0] * 0.45f +
                          srcCopy[static_cast<size_t>(sy * w + sx)  * 4 + 0] * 0.55f) / 255.0f;
                    cg =  srcCopy[static_cast<size_t>(sy * w + sx)  * 4 + 1] / 255.0f;
                    cb = (srcCopy[static_cast<size_t>(sy * w + sxB) * 4 + 2] * 0.45f +
                          srcCopy[static_cast<size_t>(sy * w + sx)  * 4 + 2] * 0.55f) / 255.0f;

                    float scanWave = 0.5f + 0.5f * std::sin(v * kPi);
                    float scanMod = 1.0f - scanStrength * (1.0f - scanWave);

                    // Aperture grille vertical triad tint
                    int triad = x % 3;
                    float mR = (triad == 0) ? 1.12f : 0.94f;
                    float mG = (triad == 1) ? 1.12f : 0.94f;
                    float mB = (triad == 2) ? 1.12f : 0.94f;

                    // CRT corner tube vignette
                    float tubeVig = std::clamp(1.18f - 0.32f * r2, 0.25f, 1.0f);
                    cr = std::clamp(cr * scanMod * mR * tubeVig * 1.12f, 0.0f, 1.0f);
                    cg = std::clamp(cg * scanMod * mG * tubeVig * 1.12f, 0.0f, 1.0f);
                    cb = std::clamp(cb * scanMod * mB * tubeVig * 1.12f, 0.0f, 1.0f);
                }

                float origR = srcCopy[idx * 4 + 0] / 255.0f;
                float origG = srcCopy[idx * 4 + 1] / 255.0f;
                float origB = srcCopy[idx * 4 + 2] / 255.0f;
                rgba_[idx * 4 + 0] = static_cast<uint8_t>(std::clamp((origR * (1.0f - mixW) + cr * mixW) * 255.0f, 0.0f, 255.0f));
                rgba_[idx * 4 + 1] = static_cast<uint8_t>(std::clamp((origG * (1.0f - mixW) + cg * mixW) * 255.0f, 0.0f, 255.0f));
                rgba_[idx * 4 + 2] = static_cast<uint8_t>(std::clamp((origB * (1.0f - mixW) + cb * mixW) * 255.0f, 0.0f, 255.0f));
            }
        }
        return;
    }

    // 5. PENCIL SKETCH (Graphite Contours & Diagonal Cross-Hatching on Sketchbook Paper)
    if (effect == "pencil_sketch" || effect == "sketch") {
        const float hatchFreq = (param1 > 0.1f) ? param1 : 1.0f;
        const float colorBleed = (param2 >= 0.0f) ? std::clamp(param2, 0.0f, 1.0f) : 0.18f;
        const uint32_t paperCol = (tintColor != 0) ? tintColor : 0xFFF4EFE6;
        const float pR = static_cast<float>((paperCol >> 16) & 0xFF) / 255.0f;
        const float pG = static_cast<float>((paperCol >> 8) & 0xFF) / 255.0f;
        const float pB = static_cast<float>(paperCol & 0xFF) / 255.0f;

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                size_t idx = static_cast<size_t>(y * w + x);
                if (srcCopy[idx * 4 + 3] <= 2) continue;

                float r = srcCopy[idx * 4 + 0] / 255.0f;
                float g = srcCopy[idx * 4 + 1] / 255.0f;
                float b = srcCopy[idx * 4 + 2] / 255.0f;
                float lum = 0.299f * r + 0.587f * g + 0.114f * b;

                float edge = sobelAt(x, y);
                float darkness = 1.0f - lum;

                // Two-way diagonal graphite cross-hatching
                float freq = (1.35f * hatchFreq) / scaleFactor;
                float h1 = 0.5f + 0.5f * std::sin((static_cast<float>(x) + static_cast<float>(y)) * freq);
                float h2 = 0.5f + 0.5f * std::sin((static_cast<float>(x) - static_cast<float>(y)) * freq * 1.15f);

                float stroke = std::clamp(edge * 1.65f, 0.0f, 1.0f);
                if (darkness > 0.32f) {
                    stroke = std::max(stroke, (1.0f - h1) * std::clamp((darkness - 0.30f) * 1.8f, 0.0f, 0.78f));
                }
                if (darkness > 0.58f) {
                    stroke = std::max(stroke, (1.0f - h2) * std::clamp((darkness - 0.55f) * 2.1f, 0.0f, 0.88f));
                }

                // Subtle tooth noise
                uint32_t hsh = static_cast<uint32_t>(x * 374761393u + y * 668265263u);
                hsh = (hsh ^ (hsh >> 13)) * 1274126177u;
                float grain = (static_cast<float>(hsh & 0xFF) / 255.0f - 0.5f) * 0.06f;

                float graphite = std::clamp(1.0f - stroke * 0.86f + grain, 0.10f, 1.0f);
                float sr = pR * graphite * (1.0f - colorBleed) + r * graphite * colorBleed;
                float sg = pG * graphite * (1.0f - colorBleed) + g * graphite * colorBleed;
                float sb = pB * graphite * (1.0f - colorBleed) + b * graphite * colorBleed;

                rgba_[idx * 4 + 0] = static_cast<uint8_t>(std::clamp((r * (1.0f - mixW) + sr * mixW) * 255.0f, 0.0f, 255.0f));
                rgba_[idx * 4 + 1] = static_cast<uint8_t>(std::clamp((g * (1.0f - mixW) + sg * mixW) * 255.0f, 0.0f, 255.0f));
                rgba_[idx * 4 + 2] = static_cast<uint8_t>(std::clamp((b * (1.0f - mixW) + sb * mixW) * 255.0f, 0.0f, 255.0f));
            }
        }
        return;
    }

    // 6. VHS GLITCH (Chromatic Aberration, Scanline Tracking Jitter & Tape Grain)
    if (effect == "vhs_glitch" || effect == "vhs" || effect == "glitch") {
        const float chromaShift = ((param1 >= 0.0f) ? param1 : 3.5f) * scaleFactor * mixW;
        const float jitterAmp = ((param2 >= 0.0f) ? param2 : 1.0f) * scaleFactor * mixW;

        for (int y = 0; y < h; ++y) {
            // Deterministic scanline tracking tear & horizontal wobble
            uint32_t rowHash = static_cast<uint32_t>((y / 2) * 2654435761u);
            rowHash ^= (rowHash >> 15);
            float rand01 = static_cast<float>(rowHash & 0xFFFF) / 65535.0f;
            float lineJitter = (rand01 - 0.5f) * 1.8f * jitterAmp;
            if (rand01 > 0.94f) {
                lineJitter += (rand01 - 0.94f) * 140.0f * jitterAmp; // Tracking tear bar
            }

            for (int x = 0; x < w; ++x) {
                size_t idx = static_cast<size_t>(y * w + x);
                if (srcCopy[idx * 4 + 3] <= 2) continue;

                int xBase = std::clamp(static_cast<int>(std::round(static_cast<float>(x) + lineJitter)), 0, w - 1);
                int xR = std::clamp(static_cast<int>(std::round(static_cast<float>(xBase) - chromaShift)), 0, w - 1);
                int xB = std::clamp(static_cast<int>(std::round(static_cast<float>(xBase) + chromaShift)), 0, w - 1);

                float vr = srcCopy[static_cast<size_t>(y * w + xR) * 4 + 0] / 255.0f;
                float vg = srcCopy[static_cast<size_t>(y * w + xBase) * 4 + 1] / 255.0f;
                float vb = srcCopy[static_cast<size_t>(y * w + xB) * 4 + 2] / 255.0f;

                // Tape static & interlace line
                uint32_t pxHash = static_cast<uint32_t>(x * 1597334677u + y * 3812015801u);
                float noise = (static_cast<float>((pxHash >> 16) & 0xFF) / 255.0f - 0.5f) * 0.07f * mixW;
                float interlace = (y & 1) ? (1.0f - 0.08f * mixW) : 1.0f;

                rgba_[idx * 4 + 0] = static_cast<uint8_t>(std::clamp((vr * interlace + noise) * 255.0f, 0.0f, 255.0f));
                rgba_[idx * 4 + 1] = static_cast<uint8_t>(std::clamp((vg * interlace + noise) * 255.0f, 0.0f, 255.0f));
                rgba_[idx * 4 + 2] = static_cast<uint8_t>(std::clamp((vb * interlace + noise) * 255.0f, 0.0f, 255.0f));
            }
        }
        return;
    }

    // 7. VIGNETTE (Optical Edge Falloff)
    if (effect == "vignette") {
        const float radius = (param1 > 0.0f) ? param1 : 0.72f;
        const float softness = (param2 > 0.01f) ? param2 : 0.48f;
        const uint32_t vigCol = (tintColor != 0) ? tintColor : 0xFF06070A;
        const float vR = static_cast<float>((vigCol >> 16) & 0xFF) / 255.0f;
        const float vG = static_cast<float>((vigCol >> 8) & 0xFF) / 255.0f;
        const float vB = static_cast<float>(vigCol & 0xFF) / 255.0f;

        for (int y = 0; y < h; ++y) {
            float ny = (static_cast<float>(y) / static_cast<float>(h - 1)) * 2.0f - 1.0f;
            for (int x = 0; x < w; ++x) {
                size_t idx = static_cast<size_t>(y * w + x);
                if (srcCopy[idx * 4 + 3] <= 2) continue;

                float nx = (static_cast<float>(x) / static_cast<float>(w - 1)) * 2.0f - 1.0f;
                float d = std::hypot(nx, ny);
                float vig = std::clamp((d - radius) / softness, 0.0f, 1.0f);
                vig = vig * vig * (3.0f - 2.0f * vig) * std::clamp(mixW, 0.0f, 1.0f);

                float r = srcCopy[idx * 4 + 0] / 255.0f;
                float g = srcCopy[idx * 4 + 1] / 255.0f;
                float b = srcCopy[idx * 4 + 2] / 255.0f;

                rgba_[idx * 4 + 0] = static_cast<uint8_t>(std::clamp((r * (1.0f - vig) + vR * vig) * 255.0f, 0.0f, 255.0f));
                rgba_[idx * 4 + 1] = static_cast<uint8_t>(std::clamp((g * (1.0f - vig) + vG * vig) * 255.0f, 0.0f, 255.0f));
                rgba_[idx * 4 + 2] = static_cast<uint8_t>(std::clamp((b * (1.0f - vig) + vB * vig) * 255.0f, 0.0f, 255.0f));
            }
        }
        return;
    }

    // 8. BLOOM (Specular & Gemstone Halation Glow)
    if (effect == "bloom" || effect == "glow") {
        const float threshold = (param1 >= 0.0f && param1 <= 1.0f) ? param1 : 0.58f;
        const int radius = std::max(2, static_cast<int>(std::round(((param2 > 0.5f) ? param2 : 10.0f) * scaleFactor)));

        for (size_t i = 0; i < totalPixels; ++i) {
            float r = srcCopy[i * 4 + 0] / 255.0f;
            float g = srcCopy[i * 4 + 1] / 255.0f;
            float b = srcCopy[i * 4 + 2] / 255.0f;
            float maxC = std::max({r, g, b});
            float br = std::max(0.0f, (maxC - threshold) / std::max(0.05f, 1.0f - threshold));
            chR[i] = r * br;
            chG[i] = g * br;
            chB[i] = b * br;
        }
        separableTentBlur(chR, blurR, tmp1, tmp2, w, h, radius);
        separableTentBlur(chG, blurG, tmp1, tmp2, w, h, radius);
        separableTentBlur(chB, blurB, tmp1, tmp2, w, h, radius);

        for (size_t i = 0; i < totalPixels; ++i) {
            if (srcCopy[i * 4 + 3] <= 2) continue;
            float r = srcCopy[i * 4 + 0] / 255.0f + blurR[i] * mixW * 1.15f;
            float g = srcCopy[i * 4 + 1] / 255.0f + blurG[i] * mixW * 1.15f;
            float b = srcCopy[i * 4 + 2] / 255.0f + blurB[i] * mixW * 1.15f;
            rgba_[i * 4 + 0] = static_cast<uint8_t>(std::clamp(r * 255.0f, 0.0f, 255.0f));
            rgba_[i * 4 + 1] = static_cast<uint8_t>(std::clamp(g * 255.0f, 0.0f, 255.0f));
            rgba_[i * 4 + 2] = static_cast<uint8_t>(std::clamp(b * 255.0f, 0.0f, 255.0f));
        }
        return;
    }

    // 9. WATERCOLOR (4-Quadrant Kuwahara Brush Pooling + Wet-Edge Pigment Darkening)
    if (effect == "watercolor" || effect == "kuwahara") {
        const int kRad = std::clamp(static_cast<int>(std::round(((param1 >= 1.0f) ? param1 : 3.0f) * scaleFactor)), 1, 6);
        const float wetEdge = (param2 >= 0.0f) ? param2 : 0.65f;

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                size_t idx = static_cast<size_t>(y * w + x);
                if (srcCopy[idx * 4 + 3] <= 2) continue;

                // Evaluate 4 overlapping Kuwahara quadrants around (x, y)
                float bestVar = 1e9f;
                float bestR = srcCopy[idx * 4 + 0] / 255.0f;
                float bestG = srcCopy[idx * 4 + 1] / 255.0f;
                float bestB = srcCopy[idx * 4 + 2] / 255.0f;

                const int qx0[4] = {-kRad, 0, -kRad, 0};
                const int qx1[4] = {0, kRad, 0, kRad};
                const int qy0[4] = {-kRad, -kRad, 0, 0};
                const int qy1[4] = {0, 0, kRad, kRad};

                for (int q = 0; q < 4; ++q) {
                    float sumR = 0.0f, sumG = 0.0f, sumB = 0.0f, sumL = 0.0f, sumL2 = 0.0f;
                    int count = 0;
                    for (int dy = qy0[q]; dy <= qy1[q]; ++dy) {
                        int sy = std::clamp(y + dy, 0, h - 1);
                        for (int dx = qx0[q]; dx <= qx1[q]; ++dx) {
                            int sx = std::clamp(x + dx, 0, w - 1);
                            size_t sIdx = static_cast<size_t>(sy * w + sx) * 4;
                            float sr = srcCopy[sIdx + 0] / 255.0f;
                            float sg = srcCopy[sIdx + 1] / 255.0f;
                            float sb = srcCopy[sIdx + 2] / 255.0f;
                            float sl = 0.299f * sr + 0.587f * sg + 0.114f * sb;
                            sumR += sr; sumG += sg; sumB += sb;
                            sumL += sl; sumL2 += sl * sl;
                            ++count;
                        }
                    }
                    float invN = 1.0f / static_cast<float>(count);
                    float meanL = sumL * invN;
                    float varL = sumL2 * invN - meanL * meanL;
                    if (varL < bestVar) {
                        bestVar = varL;
                        bestR = sumR * invN;
                        bestG = sumG * invN;
                        bestB = sumB * invN;
                    }
                }

                // Wet pigment pooling darkening along color boundaries + cold-press paper granulation
                float edge = sobelAt(x, y);
                float pool = std::clamp(1.0f - edge * wetEdge * 0.55f, 0.45f, 1.0f);
                float paper = 1.0f + 0.035f * std::sin(static_cast<float>(x) * 0.7f) * std::cos(static_cast<float>(y) * 0.7f);

                float wr = std::clamp(bestR * pool * paper, 0.0f, 1.0f);
                float wg = std::clamp(bestG * pool * paper, 0.0f, 1.0f);
                float wb = std::clamp(bestB * pool * paper, 0.0f, 1.0f);

                float origR = srcCopy[idx * 4 + 0] / 255.0f;
                float origG = srcCopy[idx * 4 + 1] / 255.0f;
                float origB = srcCopy[idx * 4 + 2] / 255.0f;

                rgba_[idx * 4 + 0] = static_cast<uint8_t>(std::clamp((origR * (1.0f - mixW) + wr * mixW) * 255.0f, 0.0f, 255.0f));
                rgba_[idx * 4 + 1] = static_cast<uint8_t>(std::clamp((origG * (1.0f - mixW) + wg * mixW) * 255.0f, 0.0f, 255.0f));
                rgba_[idx * 4 + 2] = static_cast<uint8_t>(std::clamp((origB * (1.0f - mixW) + wb * mixW) * 255.0f, 0.0f, 255.0f));
            }
        }
        return;
    }
}

void CardCanvas::applyShader(eatsbits::eatscript::FunctionDef* funcDef, const std::string& inlineSource,
                             int rank, Suit suit, float intensity,
                             float u0, float u1, float u2, float u3) {
    const int w = width_;
    const int h = height_;
    if (w <= 2 || h <= 2 || rgba_.size() < static_cast<size_t>(w * h * 4)) return;
    if (!funcDef && inlineSource.empty()) return;

    const float mixW = std::clamp(intensity, 0.0f, 1.0f);
    if (mixW <= 1e-4f) return;

    std::shared_ptr<eatsbits::eatscript::VM> vmPtr;
    if (funcDef) {
        vmPtr = std::make_shared<eatsbits::eatscript::VM>();
        if (!vmPtr->compileShaderFunction(funcDef)) return;
    } else if (!inlineSource.empty()) {
        static std::mutex sShaderCacheMutex;
        static std::unordered_map<std::string, std::shared_ptr<eatsbits::eatscript::VM>> sInlineShaderCache;
        {
            std::lock_guard<std::mutex> lock(sShaderCacheMutex);
            auto it = sInlineShaderCache.find(inlineSource);
            if (it != sInlineShaderCache.end()) {
                vmPtr = it->second;
            }
        }
        if (!vmPtr) {
            auto compiledVm = std::make_shared<eatsbits::eatscript::VM>();
            if (!compiledVm->compileShaderSource(inlineSource)) return;
            std::lock_guard<std::mutex> lock(sShaderCacheMutex);
            if (sInlineShaderCache.size() >= 32) {
                sInlineShaderCache.clear();
            }
            sInlineShaderCache[inlineSource] = compiledVm;
            vmPtr = std::move(compiledVm);
        }
    }
    if (!vmPtr) return;
    const eatsbits::eatscript::VM& vm = *vmPtr;

    const size_t totalPixels = static_cast<size_t>(w * h);
    static thread_local std::vector<uint8_t> srcCopy;
    srcCopy.assign(rgba_.begin(), rgba_.end());
    const uint8_t* srcData = srcCopy.data();

    const double dSuit = static_cast<double>(static_cast<int>(suit));
    const double dRank = static_cast<double>(rank);
    const double dIsRed = (suit == Suit::Hearts || suit == Suit::Diamonds) ? 1.0 : 0.0;
    const double aspect = static_cast<double>(h) / static_cast<double>(w);
    const double lightX = hasLightSource_ ? static_cast<double>(lightX_) : (static_cast<double>(w) * 0.5);
    const double lightY = hasLightSource_ ? static_cast<double>(lightY_) : (static_cast<double>(h) * 0.28);
    const double lightZ = hasLightSource_ ? static_cast<double>(lightZ_) : 550.0;
    const double lightIntensity = hasLightSource_ ? static_cast<double>(lightIntensity_) : 1.0;
    const double lightU = lightX / static_cast<double>(std::max(1, w - 1));
    const double lightV = lightY / static_cast<double>(std::max(1, h - 1));
    const double lightNx = lightU * 2.0 - 1.0;
    const double lightNy = (lightV * 2.0 - 1.0) * aspect;
    const double lightNz = (lightZ * 2.0) / static_cast<double>(std::max(1, w));
    const float cr = (cornerRadius_ <= 0.0f) ? 0.0f : std::max(1.0f, cornerRadius_ * (static_cast<float>(w) / 360.0f));
    const float halfW = static_cast<float>(w) * 0.5f;
    const float halfH = static_cast<float>(h) * 0.5f;

    const bool hasElev = (reliefElevation_.size() == totalPixels);
    const bool hasMask = (reliefMask_.size() == totalPixels);

    #pragma omp parallel for schedule(static)
    for (int y = 0; y < h; ++y) {
        const double v = static_cast<double>(y) / static_cast<double>(h - 1);
        const double ny = (v * 2.0 - 1.0) * aspect;
        const float dyCard = std::abs((static_cast<float>(y) + 0.5f) - halfH) - (halfH - cr);

        for (int x = 0; x < w; ++x) {
            size_t idx = static_cast<size_t>(y * w + x);
            uint8_t origA = srcData[idx * 4 + 3];

            float cardCov = 1.0f;
            if (cr > 0.0f) {
                // Compute rounded card silhouette coverage so pure shader-drawn cards clip cleanly at corners
                float dxCard = std::abs((static_cast<float>(x) + 0.5f) - halfW) - (halfW - cr);
                float sdfCard = std::hypot(std::max(dxCard, 0.0f), std::max(dyCard, 0.0f)) +
                                std::min(std::max(dxCard, dyCard), 0.0f) - cr;
                cardCov = std::clamp(0.5f - sdfCard, 0.0f, 1.0f);
                if (origA <= 2 && cardCov <= 0.01f) continue;
            }

            const double u = static_cast<double>(x) / static_cast<double>(w - 1);
            const double nx = u * 2.0 - 1.0;

            eatsbits::eatscript::ShaderPixelContext pCtx;
            pCtx.u       = u;
            pCtx.v       = v;
            pCtx.nx      = nx;
            pCtx.ny      = ny;
            pCtx.px      = static_cast<double>(x);
            pCtx.py      = static_cast<double>(y);
            pCtx.inR     = static_cast<double>(srcData[idx * 4 + 0]) / 255.0;
            pCtx.inG     = static_cast<double>(srcData[idx * 4 + 1]) / 255.0;
            pCtx.inB     = static_cast<double>(srcData[idx * 4 + 2]) / 255.0;
            pCtx.inA     = (origA > 0) ? (static_cast<double>(origA) / 255.0) : static_cast<double>(cardCov);
            pCtx.height  = hasElev ? static_cast<double>(reliefElevation_[idx]) : 0.0;
            pCtx.mask    = hasMask ? static_cast<double>(reliefMask_[idx]) : 0.0;
            pCtx.rank    = dRank;
            pCtx.suit    = dSuit;
            pCtx.isRed   = dIsRed;
            pCtx.u0      = static_cast<double>(u0);
            pCtx.u1      = static_cast<double>(u1);
            pCtx.u2      = static_cast<double>(u2);
            pCtx.u3      = static_cast<double>(u3);
            pCtx.lightX  = lightX;
            pCtx.lightY  = lightY;
            pCtx.lightZ  = lightZ;
            pCtx.lightIntensity = lightIntensity;
            pCtx.lightU  = lightU;
            pCtx.lightV  = lightV;
            pCtx.lightNx = lightNx;
            pCtx.lightNy = lightNy;
            pCtx.lightNz = lightNz;
            pCtx.srcRgba = srcData;
            pCtx.width   = w;
            pCtx.heightPx = h;

            double outR = pCtx.inR, outG = pCtx.inG, outB = pCtx.inB, outA = pCtx.inA;
            vm.executePixelShader(pCtx, outR, outG, outB, outA);

            float fR = std::clamp(static_cast<float>(pCtx.inR * (1.0 - mixW) + outR * mixW), 0.0f, 1.0f);
            float fG = std::clamp(static_cast<float>(pCtx.inG * (1.0 - mixW) + outG * mixW), 0.0f, 1.0f);
            float fB = std::clamp(static_cast<float>(pCtx.inB * (1.0 - mixW) + outB * mixW), 0.0f, 1.0f);
            float fA = (origA > 2)
                ? static_cast<float>(origA) / 255.0f
                : std::clamp(static_cast<float>(outA) * cardCov, 0.0f, 1.0f);

            rgba_[idx * 4 + 0] = static_cast<uint8_t>(fR * 255.0f);
            rgba_[idx * 4 + 1] = static_cast<uint8_t>(fG * 255.0f);
            rgba_[idx * 4 + 2] = static_cast<uint8_t>(fB * 255.0f);
            rgba_[idx * 4 + 3] = static_cast<uint8_t>(fA * 255.0f);
        }
    }
}

void CardCanvas::drawCornerIndices(const std::string& rank, Suit suit, float cardW, float cardH, uint32_t color, float fontSize) {
    if (color == 0) {
        color = (suit == Suit::Hearts || suit == Suit::Diamonds) ? 0xFFCC0000 : 0xFF1A1A1A;
    }

    float pipSize = fontSize * 0.85f;
    float marginX = cardW * 0.085f;
    float marginY = cardH * 0.05f;

    // Top-left index with 3px vertical padding between rank and suit pip
    float rankY = marginY + fontSize * 0.5f;
    float suitY = rankY + (fontSize * 0.5f) + (pipSize * 0.5f) + 3.0f;
    drawRank(rank, marginX, rankY, fontSize, color);
    drawSuit(suit, marginX, suitY, pipSize, color);

    // Bottom-right inverted index (180 degree rotation)
    push();
    translate(cardW, cardH);
    rotate180();
    drawRank(rank, marginX, rankY, fontSize, color);
    drawSuit(suit, marginX, suitY, pipSize, color);
    pop();
}

void CardCanvas::drawPipLayout(int rank, Suit suit, float cardW, float cardH, uint32_t color, const std::string& variant) {
    if (rank < 1 || rank > 10) return;
    if (color == 0) {
        color = (suit == Suit::Hearts || suit == Suit::Diamonds) ? 0xFFB81424 : 0xFF1A1A1A;
    }

    const bool useGemPips = (variant == "gem" || variant == "baroque" || variant == "baroque_gem" || variant == "relief");
    const auto& layout = getStandardPipLayout(rank);
    float basePipSize = cardW * (useGemPips ? 0.16f : 0.185f);

    for (const auto& item : layout) {
        float px = item.x * cardW;
        float py = item.y * cardH;
        float pSize = basePipSize * item.scale;

        if (useGemPips) {
            // Map classic outer pip columns (0.32..0.68) slightly inward so they sit comfortably inside the baroque arch
            px = cardW * 0.5f + (item.x - 0.5f) * cardW * 0.80f;
            py = cardH * 0.5f + (item.y - 0.5f) * cardH * 0.84f;
        }

        if (item.flipY) {
            push();
            translate(px, py);
            rotate180();
            if (useGemPips) {
                drawGemPip(suit, 0.0f, 0.0f, pSize, color, 0xFFC5A869);
            } else {
                drawSuit(suit, 0.0f, 0.0f, pSize, color);
            }
            pop();
        } else {
            if (useGemPips) {
                drawGemPip(suit, px, py, pSize, color, 0xFFC5A869);
            } else {
                drawSuit(suit, px, py, pSize, color);
            }
        }
    }
}

void CardCanvas::drawCourt(const std::string& rank, Suit suit, float x, float y, float w, float h, float /*opacity*/, uint32_t tint) {
    push();
    translate(x, y);

    const int rInt = parseRank(rank);
    const uint32_t suitColor = (suit == Suit::Hearts || suit == Suit::Diamonds) ? 0xFFCC0000 : 0xFF14151A;

    size_t eveczSize = 0;
    const uint8_t* eveczData = getClassicMinimalCourtEvecz(suit, rInt, eveczSize);
    if (eveczData && eveczSize > 0 && w > 1.0f && h > 1.0f) {
        static std::mutex s_courtCacheMutex;
        static std::array<VectorImage, 12> s_courtCache;
        static std::array<bool, 12> s_courtReady{};

        const size_t cacheIdx = static_cast<size_t>(suit) * 3 + static_cast<size_t>(rInt - 11);
        const VectorImage* vecPtr = nullptr;
        {
            std::lock_guard<std::mutex> lock(s_courtCacheMutex);
            if (!s_courtReady[cacheIdx]) {
                if (VectorImage::parseAuto(eveczData, eveczSize, s_courtCache[cacheIdx])) {
                    s_courtReady[cacheIdx] = true;
                }
            }
            if (s_courtReady[cacheIdx]) {
                vecPtr = &s_courtCache[cacheIdx];
            }
        }

        if (vecPtr && !vecPtr->empty()) {
            const float dstW = w * std::abs(state_.a);
            const float dstH = h * std::abs(state_.d);
            const int iw = std::max(1, static_cast<int>(std::round(dstW)));
            const int ih = std::max(1, static_cast<int>(std::round(dstH)));

            std::vector<uint8_t> topBuf(static_cast<size_t>(iw * ih * 4), 0);
            VectorRasterizer::rasterizeToRgba(
                *vecPtr, topBuf.data(), iw, ih,
                0.0f, 0.0f, static_cast<float>(iw), static_cast<float>(ih), false
            );

            // Mirror top half 180 degrees for the bottom half
            std::vector<uint8_t> botBuf(static_cast<size_t>(iw * ih * 4), 0);
            const size_t totalPx = static_cast<size_t>(iw) * static_cast<size_t>(ih);
            for (size_t p = 0; p < totalPx; ++p) {
                const uint8_t* src = &topBuf[p * 4];
                if (src[3] == 0) continue;
                uint8_t* dst = &botBuf[(totalPx - 1 - p) * 4];
                dst[0] = src[0];
                dst[1] = src[1];
                dst[2] = src[2];
                dst[3] = src[3];
            }

            // Composite mirrored bottom first, then edited top half on top
            compositeBuffer(botBuf.data(), iw, ih, state_.tx, state_.ty, static_cast<float>(iw), static_cast<float>(ih));
            compositeBuffer(topBuf.data(), iw, ih, state_.tx, state_.ty, static_cast<float>(iw), static_cast<float>(ih));

            // Draw uniform court-box corner suit symbols using CardCanvas::drawSuit
            const float courtPipSize = std::min(w, h) * 0.16f;
            drawSuit(suit, w * 0.12f, h * 0.105f, courtPipSize, suitColor);
            push();
            translate(w * 0.88f, h * 0.895f);
            rotate180();
            drawSuit(suit, 0.0f, 0.0f, courtPipSize, suitColor);
            pop();

            pop();
            return;
        }
    }

    // Fallback minimalist crest if rank is out of range or EVECZ decode fails
    float cx = w * 0.5f;
    uint32_t gold = (tint != 0) ? tint : 0xFFD4AF37;

    strokeRoundedRect(4.0f, 4.0f, w - 8.0f, h - 8.0f, 6.0f, gold, 1.8f);
    strokeRoundedRect(8.0f, 8.0f, w - 16.0f, h - 16.0f, 4.0f, gold, 0.8f);

    float crownW = w * 0.44f;
    float crownH = crownW * 0.55f;
    float crownY = h * 0.14f;

    std::string goldHex = formatColorHex(gold);
    std::ostringstream crownSvg;
    crownSvg << "<svg xmlns='http://www.w3.org/2000/svg' width='" << crownW << "' height='" << crownH << "' viewBox='0 0 100 55'>"
             << "<path d='M 10 50 L 5 15 L 30 32 L 50 8 L 70 32 L 95 15 L 90 50 Z' fill='" << goldHex << "' stroke='#8C7220' stroke-width='2'/>"
             << "<circle cx='5' cy='15' r='4' fill='#FFF8DC'/>"
             << "<circle cx='50' cy='8' r='5' fill='#FFF8DC'/>"
             << "<circle cx='95' cy='15' r='4' fill='#FFF8DC'/>"
             << "<circle cx='30' cy='32' r='3.5' fill='#FFF8DC'/>"
             << "<circle cx='70' cy='32' r='3.5' fill='#FFF8DC'/>"
             << "</svg>";
    rasterizeVectorFragment(crownSvg.str(), state_.tx + state_.a * (cx - crownW * 0.5f), state_.ty + state_.d * crownY, crownW * std::abs(state_.a), crownH * std::abs(state_.d));

    float pipSize = std::min(w, h) * 0.38f;
    drawOrnateSuit(suit, cx, h * 0.52f, pipSize, suitColor, gold);
    drawRank(rank, cx, h * 0.86f, std::min(w, h) * 0.28f, gold);

    pop();
}

void CardCanvas::drawCardFace(const std::string& rank, Suit suit, float cardW, float cardH, uint32_t color, const std::string& layout) {
    float r = (cornerRadius_ <= 0.0f) ? 0.0f : cornerRadius_ * (cardW / 360.0f);
    fillRoundedRect(0, 0, cardW, cardH, r, 0xFFFFFFFF);
    strokeRoundedRect(0, 0, cardW, cardH, r, 0xFFE0DACF, 1.0f);

    int rInt = parseRank(rank);
    if (color == 0) {
        color = (suit == Suit::Hearts || suit == Suit::Diamonds) ? 0xFFCC0000 : 0xFF1A1A1A;
    }

    drawCornerIndices(rank, suit, cardW, cardH, color, cardW * 0.105f);

    if (rInt >= 11 && rInt <= 13) {
        float marginX = cardW * 0.16f;
        float marginY = cardH * 0.12f;
        float innerW = cardW - marginX * 2.0f;
        float innerH = cardH - marginY * 2.0f;
        drawCourt(rank, suit, marginX, marginY, innerW, innerH);
        strokeRect(marginX, marginY, innerW, innerH, color, 1.2f);
    } else {
        drawPipLayout(rInt, suit, cardW, cardH, color, layout);
    }
}

void CardCanvas::drawPixelSprite(
    const std::vector<std::string>& spriteLines,
    float cx, float cy,
    float pixelSize,
    uint32_t color,
    char onChar,
    bool flipY,
    bool flipX
) {
    if (spriteLines.empty() || pixelSize <= 0.0f) return;
    int h = static_cast<int>(spriteLines.size());
    int w = 0;
    for (const auto& line : spriteLines) {
        w = std::max(w, static_cast<int>(line.size()));
    }
    if (w <= 0 || h <= 0) return;

    float totalW = static_cast<float>(w) * pixelSize;
    float totalH = static_cast<float>(h) * pixelSize;
    float startX = cx - totalW * 0.5f;
    float startY = cy - totalH * 0.5f;

    uint8_t cr = static_cast<uint8_t>((color >> 16) & 0xFF);
    uint8_t cg = static_cast<uint8_t>((color >> 8) & 0xFF);
    uint8_t cb = static_cast<uint8_t>(color & 0xFF);
    uint8_t ca = static_cast<uint8_t>((color >> 24) & 0xFF);
    if (ca == 0 && (cr != 0 || cg != 0 || cb != 0)) ca = 255;

    for (int y = 0; y < h; ++y) {
        int srcY = flipY ? (h - 1 - y) : y;
        const auto& line = spriteLines[srcY];
        int lineLen = static_cast<int>(line.size());

        for (int x = 0; x < w; ++x) {
            int srcX = flipX ? (w - 1 - x) : x;
            if (srcX < lineLen && line[srcX] == onChar) {
                int px0 = static_cast<int>(std::round(startX + static_cast<float>(x) * pixelSize));
                int py0 = static_cast<int>(std::round(startY + static_cast<float>(y) * pixelSize));
                int px1 = static_cast<int>(std::round(startX + static_cast<float>(x + 1) * pixelSize));
                int py1 = static_cast<int>(std::round(startY + static_cast<float>(y + 1) * pixelSize));

                px0 = std::clamp(px0, 0, width_);
                px1 = std::clamp(px1, 0, width_);
                py0 = std::clamp(py0, 0, height_);
                py1 = std::clamp(py1, 0, height_);

                for (int py = py0; py < py1; ++py) {
                    uint8_t* row = &rgba_[static_cast<size_t>(py * width_ + px0) * 4];
                    for (int px = px0; px < px1; ++px) {
                        row[0] = cr;
                        row[1] = cg;
                        row[2] = cb;
                        row[3] = ca;
                        row += 4;
                    }
                }
            }
        }
    }
}

namespace {

inline void blendPixelRgba(std::vector<uint8_t>& rgba, int width, int height,
                           int x, int y, uint8_t cr, uint8_t cg, uint8_t cb, uint8_t ca) noexcept {
    if (x < 0 || y < 0 || x >= width || y >= height || ca == 0) return;
    uint8_t* dst = &rgba[static_cast<size_t>(y * width + x) * 4];
    if (ca == 255 || dst[3] == 0) {
        dst[0] = cr;
        dst[1] = cg;
        dst[2] = cb;
        dst[3] = ca;
        return;
    }
    const uint32_t a = ca;
    const uint32_t invA = 255u - a;
    const uint32_t outA = a + ((static_cast<uint32_t>(dst[3]) * invA + 127u) / 255u);
    if (outA == 0) return;
    dst[0] = static_cast<uint8_t>((cr * a + dst[0] * (dst[3] * invA / 255u)) / outA);
    dst[1] = static_cast<uint8_t>((cg * a + dst[1] * (dst[3] * invA / 255u)) / outA);
    dst[2] = static_cast<uint8_t>((cb * a + dst[2] * (dst[3] * invA / 255u)) / outA);
    dst[3] = static_cast<uint8_t>(std::min<uint32_t>(255u, outA));
}

inline void unpackArgb(uint32_t color, uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& a) noexcept {
    r = static_cast<uint8_t>((color >> 16) & 0xFF);
    g = static_cast<uint8_t>((color >> 8) & 0xFF);
    b = static_cast<uint8_t>(color & 0xFF);
    a = static_cast<uint8_t>((color >> 24) & 0xFF);
    if (a == 0 && (r != 0 || g != 0 || b != 0)) a = 255;
}

inline void blitBitmask(std::vector<uint8_t>& rgba, int canvasW, int canvasH,
                        const char* const* rows, int h, int cx, int cy, int scale,
                        uint32_t color, bool flipY = false, bool flipX = false) noexcept {
    if (!rows || h <= 0 || scale <= 0) return;
    int w = 0;
    for (int i = 0; i < h; ++i) {
        w = std::max(w, static_cast<int>(std::strlen(rows[i])));
    }
    if (w <= 0) return;
    uint8_t cr, cg, cb, ca;
    unpackArgb(color, cr, cg, cb, ca);
    const int x0 = cx - (w * scale) / 2;
    const int y0 = cy - (h * scale) / 2;
    for (int y = 0; y < h; ++y) {
        const char* row = rows[flipY ? (h - 1 - y) : y];
        const int rlen = static_cast<int>(std::strlen(row));
        for (int x = 0; x < w; ++x) {
            const int sx = flipX ? (w - 1 - x) : x;
            if (sx < rlen && row[sx] == '#') {
                for (int sy = 0; sy < scale; ++sy) {
                    for (int sxx = 0; sxx < scale; ++sxx) {
                        blendPixelRgba(rgba, canvasW, canvasH, x0 + x * scale + sxx, y0 + y * scale + sy, cr, cg, cb, ca);
                    }
                }
            }
        }
    }
}

inline void blitBitmaskTopLeft(std::vector<uint8_t>& rgba, int canvasW, int canvasH,
                               const char* const* rows, int h, int x0, int y0, int scale,
                               uint32_t color, bool flipY = false, bool flipX = false) noexcept {
    if (!rows || h <= 0 || scale <= 0) return;
    int w = 0;
    for (int i = 0; i < h; ++i) {
        w = std::max(w, static_cast<int>(std::strlen(rows[i])));
    }
    if (w <= 0) return;
    uint8_t cr, cg, cb, ca;
    unpackArgb(color, cr, cg, cb, ca);
    for (int y = 0; y < h; ++y) {
        const char* row = rows[flipY ? (h - 1 - y) : y];
        const int rlen = static_cast<int>(std::strlen(row));
        for (int x = 0; x < w; ++x) {
            const int sx = flipX ? (w - 1 - x) : x;
            if (sx < rlen && row[sx] == '#') {
                for (int sy = 0; sy < scale; ++sy) {
                    for (int sxx = 0; sxx < scale; ++sxx) {
                        blendPixelRgba(rgba, canvasW, canvasH, x0 + x * scale + sxx, y0 + y * scale + sy, cr, cg, cb, ca);
                    }
                }
            }
        }
    }
}

void getCompactRankGlyph(const std::string& rank, const char* const*& outRows, int& outW, int& outH) noexcept {
    outH = 5;
    static const char* kA[]  = { " # ", "# #", "###", "# #", "# #" };
    static const char* k2[]  = { "## ", "  #", " # ", "#  ", "###" };
    static const char* k3[]  = { "## ", "  #", " # ", "  #", "## " };
    static const char* k4[]  = { "# #", "# #", "###", "  #", "  #" };
    static const char* k5[]  = { "###", "#  ", "## ", "  #", "## " };
    static const char* k6[]  = { " ##", "#  ", "###", "# #", "###" };
    static const char* k7[]  = { "###", "  #", " # ", " # ", " # " };
    static const char* k8[]  = { "###", "# #", "###", "# #", "###" };
    static const char* k9[]  = { "###", "# #", "###", "  #", "## " };
    static const char* k10[] = { "# ###", "# # #", "# # #", "# # #", "# ###" };
    static const char* kJ[]  = { "  #", "  #", "  #", "# #", " # " };
    static const char* kQ[]  = { " ## ", "#  #", "#  #", "# ##", " ###" };
    static const char* kK[]  = { "# # ", "# # ", "##  ", "# # ", "#  #" };
    if (rank == "A" || rank == "1") { outRows = kA;  outW = 3; return; }
    if (rank == "2")                { outRows = k2;  outW = 3; return; }
    if (rank == "3")                { outRows = k3;  outW = 3; return; }
    if (rank == "4")                { outRows = k4;  outW = 3; return; }
    if (rank == "5")                { outRows = k5;  outW = 3; return; }
    if (rank == "6")                { outRows = k6;  outW = 3; return; }
    if (rank == "7")                { outRows = k7;  outW = 3; return; }
    if (rank == "8")                { outRows = k8;  outW = 3; return; }
    if (rank == "9")                { outRows = k9;  outW = 3; return; }
    if (rank == "10")               { outRows = k10; outW = 5; return; }
    if (rank == "J")                { outRows = kJ;  outW = 3; return; }
    if (rank == "Q")                { outRows = kQ;  outW = 4; return; }
    if (rank == "K")                { outRows = kK;  outW = 4; return; }
    outRows = kA; outW = 3;
}

void getStdRankGlyph(const std::string& rank, const char* const*& outRows, int& outW, int& outH) noexcept {
    outH = 7;
    static const char* kA[]  = { "  #  ", " ### ", "#   #", "#   #", "#####", "#   #", "#   #" };
    static const char* k2[]  = { " ### ", "#   #", "    #", "  ## ", " #   ", "#    ", "#####" };
    static const char* k3[]  = { "#### ", "    #", "    #", " ### ", "    #", "    #", "#### " };
    static const char* k4[]  = { "#   #", "#   #", "#   #", "#####", "    #", "    #", "    #" };
    static const char* k5[]  = { "#####", "#    ", "#### ", "    #", "    #", "#   #", " ### " };
    static const char* k6[]  = { " ### ", "#    ", "#### ", "#   #", "#   #", "#   #", " ### " };
    static const char* k7[]  = { "#####", "    #", "   # ", "  #  ", " #   ", " #   ", " #   " };
    static const char* k8[]  = { " ### ", "#   #", "#   #", " ### ", "#   #", "#   #", " ### " };
    static const char* k9[]  = { " ### ", "#   #", "#   #", " ####", "    #", "   # ", " ##  " };
    static const char* k10[] = { " #  ## ", "## #  #", " # #  #", " # #  #", " # #  #", " # #  #", "### ## " };
    static const char* kJ[]  = { "  ###", "   # ", "   # ", "   # ", "#  # ", "#  # ", " ##  " };
    static const char* kQ[]  = { " ### ", "#   #", "#   #", "#   #", "# # #", "#  # ", " ## #" };
    static const char* kK[]  = { "#   #", "#  # ", "# #  ", "##   ", "# #  ", "#  # ", "#   #" };
    if (rank == "A" || rank == "1") { outRows = kA;  outW = 5; return; }
    if (rank == "2")                { outRows = k2;  outW = 5; return; }
    if (rank == "3")                { outRows = k3;  outW = 5; return; }
    if (rank == "4")                { outRows = k4;  outW = 5; return; }
    if (rank == "5")                { outRows = k5;  outW = 5; return; }
    if (rank == "6")                { outRows = k6;  outW = 5; return; }
    if (rank == "7")                { outRows = k7;  outW = 5; return; }
    if (rank == "8")                { outRows = k8;  outW = 5; return; }
    if (rank == "9")                { outRows = k9;  outW = 5; return; }
    if (rank == "10")               { outRows = k10; outW = 7; return; }
    if (rank == "J")                { outRows = kJ;  outW = 5; return; }
    if (rank == "Q")                { outRows = kQ;  outW = 5; return; }
    if (rank == "K")                { outRows = kK;  outW = 5; return; }
    outRows = kA; outW = 5;
}

void getSuitGlyph(Suit suit, int sizePx, const char* const*& outRows, int& outDim) noexcept {
    static const char* kSpade5[] = {
        "  #  ",
        " ### ",
        "#####",
        "#####",
        "  #  "
    };
    static const char* kHeart5[] = {
        " # # ",
        "#####",
        "#####",
        " ### ",
        "  #  "
    };
    static const char* kDiam5[] = {
        "  #  ",
        " ### ",
        "#####",
        " ### ",
        "  #  "
    };
    static const char* kClub5[] = {
        " ### ",
        "  #  ",
        "#####",
        "# # #",
        " ### "
    };

    static const char* kSpade7[] = {
        "   #   ",
        "  ###  ",
        " ##### ",
        "#######",
        "#######",
        " ## ## ",
        "  ###  "
    };
    static const char* kHeart7[] = {
        " ## ## ",
        "#######",
        "#######",
        " ##### ",
        "  ###  ",
        "   #   ",
        "       "
    };
    static const char* kDiam7[] = {
        "   #   ",
        "  ###  ",
        " ##### ",
        "#######",
        " ##### ",
        "  ###  ",
        "   #   "
    };
    static const char* kClub7[] = {
        "  ###  ",
        "  ###  ",
        "## # ##",
        "#######",
        "## # ##",
        "   #   ",
        "  ###  "
    };

    static const char* kSpade9[] = {
        "    #    ",
        "   ###   ",
        "  #####  ",
        " ####### ",
        "#########",
        "#########",
        "#### ####",
        "  # # #  ",
        "  #####  "
    };
    static const char* kHeart9[] = {
        " ### ### ",
        "#########",
        "#########",
        "#########",
        " ####### ",
        "  #####  ",
        "   ###   ",
        "    #    ",
        "         "
    };
    static const char* kDiam9[] = {
        "    #    ",
        "   ###   ",
        "  #####  ",
        " ####### ",
        "#########",
        " ####### ",
        "  #####  ",
        "   ###   ",
        "    #    "
    };
    static const char* kClub9[] = {
        "   ###   ",
        "  #####  ",
        "  #####  ",
        " ## # ## ",
        "#########",
        "#########",
        " ## # ## ",
        "    #    ",
        "  #####  "
    };

    static const char* kSpade13[] = {
        "      #      ",
        "     ###     ",
        "    #####    ",
        "   #######   ",
        "  #########  ",
        " ########### ",
        "#############",
        "#############",
        "#############",
        " ##### ##### ",
        "  ##  #  ##  ",
        "     ###     ",
        "   #######   "
    };
    static const char* kHeart13[] = {
        "  #### ####  ",
        " ########### ",
        "#############",
        "#############",
        "#############",
        " ########### ",
        "  #########  ",
        "   #######   ",
        "    #####    ",
        "     ###     ",
        "      #      ",
        "             ",
        "             "
    };
    static const char* kDiam13[] = {
        "      #      ",
        "     ###     ",
        "    #####    ",
        "   #######   ",
        "  #########  ",
        " ########### ",
        "#############",
        " ########### ",
        "  #########  ",
        "   #######   ",
        "    #####    ",
        "     ###     ",
        "      #      "
    };
    static const char* kClub13[] = {
        "    #####    ",
        "   #######   ",
        "   #######   ",
        "    #####    ",
        "  ### # ###  ",
        " ########### ",
        "#############",
        "#############",
        " ###  #  ### ",
        "      #      ",
        "     ###     ",
        "    #####    ",
        "   #######   "
    };

    if (sizePx >= 12) {
        outDim = 13;
        switch (suit) {
            case Suit::Spades:   outRows = kSpade13; return;
            case Suit::Hearts:   outRows = kHeart13; return;
            case Suit::Diamonds: outRows = kDiam13;  return;
            case Suit::Clubs:    outRows = kClub13;  return;
        }
    } else if (sizePx >= 8) {
        outDim = 9;
        switch (suit) {
            case Suit::Spades:   outRows = kSpade9; return;
            case Suit::Hearts:   outRows = kHeart9; return;
            case Suit::Diamonds: outRows = kDiam9;  return;
            case Suit::Clubs:    outRows = kClub9;  return;
        }
    } else if (sizePx >= 6) {
        outDim = 7;
        switch (suit) {
            case Suit::Spades:   outRows = kSpade7; return;
            case Suit::Hearts:   outRows = kHeart7; return;
            case Suit::Diamonds: outRows = kDiam7;  return;
            case Suit::Clubs:    outRows = kClub7;  return;
        }
    }
    outDim = 5;
    switch (suit) {
        case Suit::Spades:   outRows = kSpade5; return;
        case Suit::Hearts:   outRows = kHeart5; return;
        case Suit::Diamonds: outRows = kDiam5;  return;
        case Suit::Clubs:    outRows = kClub5;  return;
    }
    outRows = kSpade5;
}

struct CachedPixelBitmap {
    int width{0};
    int height{0};
    std::vector<uint8_t> rgba;
};

uint64_t fnv1a64(const std::string& s) noexcept {
    uint64_t h = 14695981039346656037ull;
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ull;
    }
    return h;
}

std::shared_ptr<CachedPixelBitmap> getOrDecodePixelBitmap(const std::string& b64Data) {
    static std::mutex sMutex;
    static std::unordered_map<uint64_t, std::shared_ptr<CachedPixelBitmap>> sCache;
    const uint64_t key = fnv1a64(b64Data) ^ (static_cast<uint64_t>(b64Data.size()) * 0x9e3779b97f4a7c15ull);
    {
        std::lock_guard<std::mutex> lock(sMutex);
        auto it = sCache.find(key);
        if (it != sCache.end()) return it->second;
    }
    std::vector<uint8_t> raw = decodeBase64(b64Data);
    if (raw.empty()) return nullptr;
    int imgW = 0, imgH = 0, comp = 0;
    stbi_uc* pixels = stbi_load_from_memory(raw.data(), static_cast<int>(raw.size()), &imgW, &imgH, &comp, 4);
    if (!pixels || imgW <= 0 || imgH <= 0 || imgW > 2048 || imgH > 2048) {
        if (pixels) stbi_image_free(pixels);
        return nullptr;
    }
    auto bmp = std::make_shared<CachedPixelBitmap>();
    bmp->width = imgW;
    bmp->height = imgH;
    bmp->rgba.assign(pixels, pixels + static_cast<size_t>(imgW) * imgH * 4);
    stbi_image_free(pixels);
    {
        std::lock_guard<std::mutex> lock(sMutex);
        if (sCache.size() >= 64) sCache.clear();
        sCache[key] = bmp;
    }
    return bmp;
}

} // namespace

void CardCanvas::drawPixelCardBase(int w, int h, uint32_t bgColor, uint32_t borderColor,
                                   int cornerPx, uint32_t shadeColor, uint32_t highlightColor) {
    if (w <= 0) w = width_;
    if (h <= 0) h = height_;
    cornerPx = std::clamp(cornerPx, 0, std::min(w, h) / 4);

    auto inside = [&](int x, int y) noexcept -> bool {
        if (x < 0 || y < 0 || x >= w || y >= h) return false;
        const int dx = std::min(x, w - 1 - x);
        const int dy = std::min(y, h - 1 - y);
        if (cornerPx <= 0) return true;
        if (cornerPx == 1) return !(dx == 0 && dy == 0);
        if (cornerPx == 2) return (dx + dy) >= 2;
        return (dx + dy) >= cornerPx;
    };

    uint8_t bgr, bgg, bgb, bga;
    uint8_t bdr, bdg, bdb, bda;
    uint8_t shr, shg, shb, sha;
    uint8_t hlr, hlg, hlb, hla;
    unpackArgb(bgColor, bgr, bgg, bgb, bga);
    unpackArgb(borderColor, bdr, bdg, bdb, bda);
    unpackArgb(shadeColor, shr, shg, shb, sha);
    unpackArgb(highlightColor, hlr, hlg, hlb, hla);

    const bool hasShade = (shadeColor != 0 && sha > 0);
    const bool hasHi = (highlightColor != 0 && hla > 0);
    const bool hasBorder = (borderColor != 0 && bda > 0);

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (!inside(x, y)) continue;
            const bool isEdge = !inside(x - 1, y) || !inside(x + 1, y) ||
                                !inside(x, y - 1) || !inside(x, y + 1);
            if (isEdge && hasBorder) {
                blendPixelRgba(rgba_, width_, height_, x, y, bdr, bdg, bdb, bda);
                continue;
            }
            blendPixelRgba(rgba_, width_, height_, x, y, bgr, bgg, bgb, bga);
            if (hasHi && (!inside(x, y - 2) || !inside(x - 2, y))) {
                blendPixelRgba(rgba_, width_, height_, x, y, hlr, hlg, hlb, hla);
            } else if (hasShade && (!inside(x, y + 2) || !inside(x + 2, y))) {
                blendPixelRgba(rgba_, width_, height_, x, y, shr, shg, shb, sha);
            }
        }
    }
}

void CardCanvas::drawPixelRank(const std::string& rank, int cx, int cy, int scale, uint32_t color,
                               bool compact, bool flipY, bool flipX) {
    const char* const* rows = nullptr;
    int gw = 0, gh = 0;
    if (compact) getCompactRankGlyph(rank, rows, gw, gh);
    else getStdRankGlyph(rank, rows, gw, gh);
    blitBitmask(rgba_, width_, height_, rows, gh, cx, cy, std::max(1, scale), color, flipY, flipX);
}

void CardCanvas::drawPixelSuit(Suit suit, int cx, int cy, int sizePx, uint32_t color, bool flipY) {
    const char* const* rows = nullptr;
    int dim = 0;
    getSuitGlyph(suit, sizePx, rows, dim);
    const int scale = (sizePx >= 24) ? 2 : 1;
    blitBitmask(rgba_, width_, height_, rows, dim, cx, cy, scale, color, flipY, false);
}

CardCanvas::PixelRect CardCanvas::drawPixelIndices(const std::string& rank, Suit suit, int cardW, int cardH,
                                                   uint32_t color, const std::string& style) {
    if (cardW <= 0) cardW = width_;
    if (cardH <= 0) cardH = height_;
    if (color == 0) {
        const bool isRed = (suit == Suit::Hearts || suit == Suit::Diamonds);
        color = isRed ? 0xFFD62828u : 0xFF1C1917u;
    }

    const bool compact = (cardW < 55);
    const int scale = (cardW >= 140) ? 2 : 1;
    const char* const* rankRows = nullptr;
    int rw = 0, rh = 0;
    if (compact) getCompactRankGlyph(rank, rankRows, rw, rh);
    else getStdRankGlyph(rank, rankRows, rw, rh);

    const int pipSize = (cardW < 55) ? 5 : 7;
    const char* const* pipRows = nullptr;
    int pd = 0;
    getSuitGlyph(suit, pipSize, pipRows, pd);

    const int padX = (cardW < 45) ? 2 : 3;
    const int padY = (cardH < 63) ? 2 : 3;
    const bool isInline = (style == "inline");

    if (isInline) {
        // Top-left: rank + mini-suit side by side (fits in a single tight cascade strip)
        const int rx0 = padX;
        const int ry0 = padY;
        const int px0 = rx0 + rw * scale + 1;
        const int py0 = ry0 + ((rh - pd) * scale) / 2;
        blitBitmaskTopLeft(rgba_, width_, height_, rankRows, rh, rx0, ry0, scale, color, false, false);
        blitBitmaskTopLeft(rgba_, width_, height_, pipRows, pd, px0, py0, scale, color, false, false);

        // Bottom-right: rotated 180
        const int brx0 = cardW - padX - rw * scale;
        const int bry0 = cardH - padY - rh * scale;
        const int bpx0 = brx0 - 1 - pd * scale;
        const int bpy0 = bry0 + ((rh - pd) * scale) / 2;
        blitBitmaskTopLeft(rgba_, width_, height_, rankRows, rh, brx0, bry0, scale, color, true, true);
        blitBitmaskTopLeft(rgba_, width_, height_, pipRows, pd, bpx0, bpy0, scale, color, true, true);

        const int insetX = std::max(padX + 2, (cardW >= 65) ? 8 : 5);
        const int insetY = padY + std::max(rh, pd) * scale + 2;
        return PixelRect{ insetX, insetY, std::max(4, cardW - insetX * 2), std::max(4, cardH - insetY * 2) };
    }

    // Standard stacked top-left / rotated bottom-right
    const int colW = std::max(rw, pd) * scale;
    const int rx0 = padX + (colW - rw * scale) / 2;
    const int ry0 = padY;
    const int px0 = padX + (colW - pd * scale) / 2;
    const int py0 = ry0 + rh * scale + 1;
    blitBitmaskTopLeft(rgba_, width_, height_, rankRows, rh, rx0, ry0, scale, color, false, false);
    blitBitmaskTopLeft(rgba_, width_, height_, pipRows, pd, px0, py0, scale, color, false, false);

    const int brColX = cardW - padX - colW;
    const int brx0 = brColX + (colW - rw * scale) / 2;
    const int bry0 = cardH - padY - rh * scale;
    const int bpx0 = brColX + (colW - pd * scale) / 2;
    const int bpy0 = bry0 - 1 - pd * scale;
    blitBitmaskTopLeft(rgba_, width_, height_, rankRows, rh, brx0, bry0, scale, color, true, true);
    blitBitmaskTopLeft(rgba_, width_, height_, pipRows, pd, bpx0, bpy0, scale, color, true, true);

    const int insetX = padX + colW + ((cardW >= 65) ? 2 : 1);
    const int insetY = padY + ((cardH >= 91) ? 4 : 3);
    return PixelRect{ insetX, insetY, std::max(4, cardW - insetX * 2), std::max(4, cardH - insetY * 2) };
}

void CardCanvas::drawPixelPips(int rank, Suit suit, int cardW, int cardH, uint32_t color) {
    if (cardW <= 0) cardW = width_;
    if (cardH <= 0) cardH = height_;
    if (color == 0) {
        const bool isRed = (suit == Suit::Hearts || suit == Suit::Diamonds);
        color = isRed ? 0xFFD62828u : 0xFF1C1917u;
    }
    const int cx = cardW / 2;
    const int cy = cardH / 2;
    if (rank == 1) {
        const int aceSize = (cardW >= 55) ? 13 : ((cardW >= 45) ? 9 : 7);
        drawPixelSuit(suit, cx, cy, aceSize, color, false);
        return;
    }
    if (rank < 2 || rank > 10) return;

    const int pipSize = (cardW >= 65) ? 9 : ((cardW >= 45) ? 7 : 5);
    const int sidePad = (cardW >= 65) ? 19 : ((cardW >= 55) ? 15 : ((cardW >= 45) ? 12 : 10));
    const int topPad  = (cardH >= 91) ? 16 : ((cardH >= 77) ? 13 : ((cardH >= 63) ? 10 : 9));

    const int lx = sidePad;
    const int rx = cardW - 1 - sidePad;
    const int ty = topPad;
    const int by = cardH - 1 - topPad;
    const int my = cy;
    const int q1y = ty + (by - ty) / 3;
    const int q2y = by - (by - ty) / 3;
    const int u1y = ty + (my - ty) / 2;
    const int l1y = by - (by - my) / 2;

    auto pip = [&](int x, int y, bool flip) {
        drawPixelSuit(suit, x, y, pipSize, color, flip);
    };

    switch (rank) {
        case 2:
            pip(cx, ty, false); pip(cx, by, true);
            break;
        case 3:
            pip(cx, ty, false); pip(cx, my, false); pip(cx, by, true);
            break;
        case 4:
            pip(lx, ty, false); pip(rx, ty, false);
            pip(lx, by, true);  pip(rx, by, true);
            break;
        case 5:
            pip(lx, ty, false); pip(rx, ty, false);
            pip(cx, my, false);
            pip(lx, by, true);  pip(rx, by, true);
            break;
        case 6:
            pip(lx, ty, false); pip(rx, ty, false);
            pip(lx, my, false); pip(rx, my, false);
            pip(lx, by, true);  pip(rx, by, true);
            break;
        case 7:
            pip(lx, ty, false); pip(rx, ty, false);
            pip(cx, u1y, false);
            pip(lx, my, false); pip(rx, my, false);
            pip(lx, by, true);  pip(rx, by, true);
            break;
        case 8:
            pip(lx, ty, false); pip(rx, ty, false);
            pip(cx, u1y, false);
            pip(lx, my, false); pip(rx, my, false);
            pip(cx, l1y, true);
            pip(lx, by, true);  pip(rx, by, true);
            break;
        case 9:
            pip(lx, ty, false);  pip(rx, ty, false);
            pip(lx, q1y, false); pip(rx, q1y, false);
            pip(cx, my, false);
            pip(lx, q2y, true);  pip(rx, q2y, true);
            pip(lx, by, true);   pip(rx, by, true);
            break;
        case 10:
            pip(lx, ty, false);  pip(rx, ty, false);
            pip(cx, u1y - 1, false);
            pip(lx, q1y, false); pip(rx, q1y, false);
            pip(lx, q2y, true);  pip(rx, q2y, true);
            pip(cx, l1y + 1, true);
            pip(lx, by, true);   pip(rx, by, true);
            break;
        default:
            break;
    }
}

void CardCanvas::drawPixelSpritePalette(const std::vector<std::string>& spriteLines, int cx, int cy, int scale,
                                        const std::unordered_map<char, uint32_t>& palette,
                                        bool flipY, bool flipX) {
    if (spriteLines.empty() || scale <= 0) return;
    const int h = static_cast<int>(spriteLines.size());
    int w = 0;
    for (const auto& line : spriteLines) {
        w = std::max(w, static_cast<int>(line.size()));
    }
    if (w <= 0) return;
    const int x0 = cx - (w * scale) / 2;
    const int y0 = cy - (h * scale) / 2;
    for (int y = 0; y < h; ++y) {
        const auto& line = spriteLines[flipY ? (h - 1 - y) : y];
        const int rlen = static_cast<int>(line.size());
        for (int x = 0; x < w; ++x) {
            const int sx = flipX ? (w - 1 - x) : x;
            if (sx >= rlen) continue;
            const char ch = line[sx];
            if (ch == ' ' || ch == '.') {
                if (palette.find(ch) == palette.end()) continue;
            }
            auto it = palette.find(ch);
            if (it == palette.end()) continue;
            uint8_t cr, cg, cb, ca;
            unpackArgb(it->second, cr, cg, cb, ca);
            for (int sy = 0; sy < scale; ++sy) {
                for (int sxx = 0; sxx < scale; ++sxx) {
                    blendPixelRgba(rgba_, width_, height_, x0 + x * scale + sxx, y0 + y * scale + sy, cr, cg, cb, ca);
                }
            }
        }
    }
}

void CardCanvas::drawPixelBitmap(const std::string& b64Data, int cx, int cy, int scale,
                                 int srcX, int srcY, int srcW, int srcH,
                                 bool flipX, bool flipY,
                                 const std::string& fit, int boxW, int boxH,
                                 const std::unordered_map<uint32_t, uint32_t>* paletteRemap) {
    auto bmp = getOrDecodePixelBitmap(b64Data);
    if (!bmp) return;
    scale = std::max(1, scale);
    srcX = std::clamp(srcX, 0, bmp->width - 1);
    srcY = std::clamp(srcY, 0, bmp->height - 1);
    if (srcW <= 0) srcW = bmp->width - srcX;
    if (srcH <= 0) srcH = bmp->height - srcY;
    srcW = std::min(srcW, bmp->width - srcX);
    srcH = std::min(srcH, bmp->height - srcY);
    if (srcW <= 0 || srcH <= 0) return;

    int dstW = srcW * scale;
    int dstH = srcH * scale;
    int clipX0 = 0, clipY0 = 0, clipX1 = width_, clipY1 = height_;

    if (fit == "scale" && boxW > 0 && boxH > 0) {
        const float sx = static_cast<float>(boxW) / static_cast<float>(srcW);
        const float sy = static_cast<float>(boxH) / static_cast<float>(srcH);
        const float s = std::min(sx, sy);
        dstW = std::max(1, static_cast<int>(std::round(srcW * s)));
        dstH = std::max(1, static_cast<int>(std::round(srcH * s)));
    } else if (fit == "crop" && boxW > 0 && boxH > 0) {
        clipX0 = std::max(0, cx - boxW / 2);
        clipY0 = std::max(0, cy - boxH / 2);
        clipX1 = std::min(width_, clipX0 + boxW);
        clipY1 = std::min(height_, clipY0 + boxH);
    }

    const int dstX0 = cx - dstW / 2;
    const int dstY0 = cy - dstH / 2;

    for (int dy = 0; dy < dstH; ++dy) {
        const int py = dstY0 + dy;
        if (py < clipY0 || py >= clipY1) continue;
        const int ry = (dy * srcH) / dstH;
        const int sy = srcY + (flipY ? (srcH - 1 - ry) : ry);
        for (int dx = 0; dx < dstW; ++dx) {
            const int px = dstX0 + dx;
            if (px < clipX0 || px >= clipX1) continue;
            const int rx = (dx * srcW) / dstW;
            const int sx = srcX + (flipX ? (srcW - 1 - rx) : rx);
            const uint8_t* sp = &bmp->rgba[static_cast<size_t>(sy * bmp->width + sx) * 4];
            uint8_t cr = sp[0], cg = sp[1], cb = sp[2], ca = sp[3];
            if (ca == 0) continue;
            if (paletteRemap && !paletteRemap->empty()) {
                const uint32_t rgb = (static_cast<uint32_t>(cr) << 16) | (static_cast<uint32_t>(cg) << 8) | cb;
                auto it = paletteRemap->find(rgb);
                if (it != paletteRemap->end()) {
                    unpackArgb(it->second, cr, cg, cb, ca);
                }
            }
            blendPixelRgba(rgba_, width_, height_, px, py, cr, cg, cb, ca);
        }
    }
}

uint32_t CardCanvas::parseColor(const std::string& colorStr) {
    if (colorStr.empty()) return 0xFFFFFFFF;
    if (colorStr[0] == '#') {
        std::string hex = colorStr.substr(1);
        if (hex.size() == 3) {
            uint32_t r = std::stoul(hex.substr(0, 1) + hex.substr(0, 1), nullptr, 16);
            uint32_t g = std::stoul(hex.substr(1, 1) + hex.substr(1, 1), nullptr, 16);
            uint32_t b = std::stoul(hex.substr(2, 1) + hex.substr(2, 1), nullptr, 16);
            return 0xFF000000 | (r << 16) | (g << 8) | b;
        } else if (hex.size() == 6) {
            uint32_t rgb = std::stoul(hex, nullptr, 16);
            return 0xFF000000 | rgb;
        } else if (hex.size() == 8) {
            return std::stoul(hex, nullptr, 16);
        }
    }
    if (colorStr == "red") return 0xFFCC0000;
    if (colorStr == "black") return 0xFF1A1A1A;
    if (colorStr == "white") return 0xFFFFFFFF;
    if (colorStr == "gold") return 0xFFD4AF37;
    return 0xFFFFFFFF;
}

Suit CardCanvas::parseSuit(const std::string& suitStr) {
    if (suitStr == "hearts" || suitStr == "Hearts") return Suit::Hearts;
    if (suitStr == "diamonds" || suitStr == "Diamonds") return Suit::Diamonds;
    if (suitStr == "clubs" || suitStr == "Clubs") return Suit::Clubs;
    return Suit::Spades;
}

int CardCanvas::parseRank(const std::string& rankStr) {
    if (rankStr == "A" || rankStr == "a" || rankStr == "1") return 1;
    if (rankStr == "J" || rankStr == "j" || rankStr == "11") return 11;
    if (rankStr == "Q" || rankStr == "q" || rankStr == "12") return 12;
    if (rankStr == "K" || rankStr == "k" || rankStr == "13") return 13;
    try {
        return std::stoi(rankStr);
    } catch (...) {
        return 1;
    }
}

namespace {

uint32_t resolveColorVal(const eatsbits::eatscript::Value& val) {
    if (val.isString()) return CardCanvas::parseColor(val.asString());
    if (val.isList()) {
        const auto& l = val.asList();
        if (l.size() >= 3) {
            float r = l[0].asFloat();
            float g = l[1].asFloat();
            float b = l[2].asFloat();
            float a = (l.size() > 3) ? l[3].asFloat(1.0f) : 1.0f;
            uint32_t ir = static_cast<uint32_t>(std::clamp(r <= 1.0f ? r * 255.0f : r, 0.0f, 255.0f));
            uint32_t ig = static_cast<uint32_t>(std::clamp(g <= 1.0f ? g * 255.0f : g, 0.0f, 255.0f));
            uint32_t ib = static_cast<uint32_t>(std::clamp(b <= 1.0f ? b * 255.0f : b, 0.0f, 255.0f));
            uint32_t ia = static_cast<uint32_t>(std::clamp(a <= 1.0f ? a * 255.0f : a, 0.0f, 255.0f));
            return (ia << 24) | (ir << 16) | (ig << 8) | ib;
        }
    }
    return static_cast<uint32_t>(val.asInt(0xFFFFFFFF));
}

uint32_t parseColorArg(const eatsbits::eatscript::Value& v, uint32_t defVal) {
    if (v.isString()) return CardCanvas::parseColor(v.asString());
    if (v.isNumber()) return static_cast<uint32_t>(v.asInt(static_cast<int>(defVal)));
    return defVal;
}

} // namespace

void CardCanvas::bindToEvaluator(eatsbits::eatscript::Evaluator& eval, CardCanvas* canvas) {
    // 0. General canvas properties & clear
    eval.registerNativeMemberFunction("ctx", "clear", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        uint32_t col = 0;
        if (!args.empty()) {
            col = args[0].isString() ? CardCanvas::parseColor(args[0].asString()) : static_cast<uint32_t>(args[0].asInt());
        }
        canvas->clear(col);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "set_corner_radius", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.empty()) return eatsbits::eatscript::Value(false);
        canvas->setCornerRadius(args[0].asFloat(0.0f));
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "width", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& , const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        return eatsbits::eatscript::Value(canvas ? static_cast<double>(canvas->width()) : 0.0);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "height", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& , const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        return eatsbits::eatscript::Value(canvas ? static_cast<double>(canvas->height()) : 0.0);
    }, canvas);

    // 1. ctx.fill_rect(x, y, w, h, color)
    eval.registerNativeMemberFunction("ctx", "fill_rect", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.size() < 5) return eatsbits::eatscript::Value(false);
        uint32_t col = resolveColorVal(args[4]);
        canvas->fillRect(args[0].asFloat(), args[1].asFloat(), args[2].asFloat(), args[3].asFloat(), col);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    // 2. ctx.stroke_rect(x, y, w, h, color, width)
    eval.registerNativeMemberFunction("ctx", "stroke_rect", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.size() < 5) return eatsbits::eatscript::Value(false);
        uint32_t col = resolveColorVal(args[4]);
        float lw = (args.size() > 5) ? args[5].asFloat(1.0f) : 1.0f;
        canvas->strokeRect(args[0].asFloat(), args[1].asFloat(), args[2].asFloat(), args[3].asFloat(), col, lw);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    // 3. ctx.fill_rounded_rect(x, y, w, h, radius, color)
    eval.registerNativeMemberFunction("ctx", "fill_rounded_rect", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float x = eatsbits::eatscript::resolveArg(args, kwargs, 0, "x", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float y = eatsbits::eatscript::resolveArg(args, kwargs, 1, "y", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float w = eatsbits::eatscript::resolveArg(args, kwargs, 2, "w", eatsbits::eatscript::Value(360.0)).asFloat(360.0f);
        float h = eatsbits::eatscript::resolveArg(args, kwargs, 3, "h", eatsbits::eatscript::Value(504.0)).asFloat(504.0f);
        float defR = canvas ? canvas->cornerRadius() : 8.0f;
        float rad = eatsbits::eatscript::resolveArg(args, kwargs, 4, "radius", eatsbits::eatscript::Value(defR)).asFloat(defR);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 5, "color", eatsbits::eatscript::Value("#ffffff"));
        uint32_t col = resolveColorVal(colVal);
        canvas->fillRoundedRect(x, y, w, h, rad, col);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    // 4. ctx.stroke_rounded_rect(x, y, w, h, radius, color, width)
    eval.registerNativeMemberFunction("ctx", "stroke_rounded_rect", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float x = eatsbits::eatscript::resolveArg(args, kwargs, 0, "x", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float y = eatsbits::eatscript::resolveArg(args, kwargs, 1, "y", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float w = eatsbits::eatscript::resolveArg(args, kwargs, 2, "w", eatsbits::eatscript::Value(360.0)).asFloat(360.0f);
        float h = eatsbits::eatscript::resolveArg(args, kwargs, 3, "h", eatsbits::eatscript::Value(504.0)).asFloat(504.0f);
        float defR = canvas ? canvas->cornerRadius() : 8.0f;
        float rad = eatsbits::eatscript::resolveArg(args, kwargs, 4, "radius", eatsbits::eatscript::Value(defR)).asFloat(defR);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 5, "color", eatsbits::eatscript::Value("#ffffff"));
        uint32_t col = resolveColorVal(colVal);
        float lw = eatsbits::eatscript::resolveArg(args, kwargs, 6, "line_width", eatsbits::eatscript::Value(1.0)).asFloat(1.0f);
        canvas->strokeRoundedRect(x, y, w, h, rad, col, lw);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    // 5. ctx.fill_circle(cx, cy, radius, color)
    eval.registerNativeMemberFunction("ctx", "fill_circle", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.size() < 4) return eatsbits::eatscript::Value(false);
        uint32_t col = resolveColorVal(args[3]);
        canvas->fillCircle(args[0].asFloat(), args[1].asFloat(), args[2].asFloat(), col);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    // 6. ctx.stroke_circle(cx, cy, radius, color, width)
    eval.registerNativeMemberFunction("ctx", "stroke_circle", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.size() < 4) return eatsbits::eatscript::Value(false);
        uint32_t col = resolveColorVal(args[3]);
        float lw = (args.size() > 4) ? args[4].asFloat(1.0f) : 1.0f;
        canvas->strokeCircle(args[0].asFloat(), args[1].asFloat(), args[2].asFloat(), col, lw);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    // 6b. ctx.fill_oval(cx, cy, rx, ry, color)
    eval.registerNativeMemberFunction("ctx", "fill_oval", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.size() < 5) return eatsbits::eatscript::Value(false);
        uint32_t col = resolveColorVal(args[4]);
        canvas->fillOval(args[0].asFloat(), args[1].asFloat(), args[2].asFloat(), args[3].asFloat(), col);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    // 6c. ctx.stroke_oval(cx, cy, rx, ry, color, width)
    eval.registerNativeMemberFunction("ctx", "stroke_oval", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.size() < 5) return eatsbits::eatscript::Value(false);
        uint32_t col = resolveColorVal(args[4]);
        float lw = (args.size() > 5) ? args[5].asFloat(1.0f) : 1.0f;
        canvas->strokeOval(args[0].asFloat(), args[1].asFloat(), args[2].asFloat(), args[3].asFloat(), col, lw);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    // 6d. ctx.fill_triangle(x0, y0, x1, y1, x2, y2, color)
    eval.registerNativeMemberFunction("ctx", "fill_triangle", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.size() < 7) return eatsbits::eatscript::Value(false);
        uint32_t col = resolveColorVal(args[6]);
        canvas->fillTriangle(args[0].asFloat(), args[1].asFloat(), args[2].asFloat(), args[3].asFloat(),
                             args[4].asFloat(), args[5].asFloat(), col);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    // 7. ctx.draw_line(x0, y0, x1, y1, color, width)
    eval.registerNativeMemberFunction("ctx", "draw_line", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.size() < 5) return eatsbits::eatscript::Value(false);
        uint32_t col = resolveColorVal(args[4]);
        float lw = (args.size() > 5) ? args[5].asFloat(1.0f) : 1.0f;
        canvas->drawLine(args[0].asFloat(), args[1].asFloat(), args[2].asFloat(), args[3].asFloat(), col, lw);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    // 8. ctx.draw_svg(svg_xml, x, y, w, h)
    eval.registerNativeMemberFunction("ctx", "draw_svg", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.empty()) return eatsbits::eatscript::Value(false);
        float x = (args.size() > 1) ? args[1].asFloat(0.0f) : 0.0f;
        float y = (args.size() > 2) ? args[2].asFloat(0.0f) : 0.0f;
        float w = (args.size() > 3) ? args[3].asFloat(-1.0f) : -1.0f;
        float h = (args.size() > 4) ? args[4].asFloat(-1.0f) : -1.0f;
        canvas->drawVector(args[0].asString(), x, y, w, h);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    // 9. ctx.draw_svg_path(path_d, cx, cy, scale, color)
    eval.registerNativeMemberFunction("ctx", "draw_svg_path", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.size() < 5) return eatsbits::eatscript::Value(false);
        uint32_t col = args[4].isString() ? CardCanvas::parseColor(args[4].asString()) : static_cast<uint32_t>(args[4].asInt());
        canvas->drawVectorPath(args[0].asString(), args[1].asFloat(), args[2].asFloat(), args[3].asFloat(), col);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    // 10. Transforms
    eval.registerNativeMemberFunction("ctx", "push", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& , const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (canvas) canvas->push();
        return eatsbits::eatscript::Value(true);
    }, canvas);
    eval.registerNativeMemberFunction("ctx", "pop", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& , const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (canvas) canvas->pop();
        return eatsbits::eatscript::Value(true);
    }, canvas);
    eval.registerNativeMemberFunction("ctx", "translate", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (canvas && args.size() >= 2) canvas->translate(args[0].asFloat(), args[1].asFloat());
        return eatsbits::eatscript::Value(true);
    }, canvas);
    eval.registerNativeMemberFunction("ctx", "rotate", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (canvas && !args.empty()) canvas->rotateDegrees(args[0].asFloat());
        return eatsbits::eatscript::Value(true);
    }, canvas);
    eval.registerNativeMemberFunction("ctx", "rotate_degrees", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (canvas && !args.empty()) canvas->rotateDegrees(args[0].asFloat());
        return eatsbits::eatscript::Value(true);
    }, canvas);
    eval.registerNativeMemberFunction("ctx", "scale", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (canvas && args.size() >= 2) canvas->scale(args[0].asFloat(), args[1].asFloat());
        return eatsbits::eatscript::Value(true);
    }, canvas);
    eval.registerNativeMemberFunction("ctx", "rotate_180", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& , const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (canvas) canvas->rotate180();
        return eatsbits::eatscript::Value(true);
    }, canvas);
    eval.registerNativeMemberFunction("ctx", "flip_x", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& , const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (canvas) canvas->flipX();
        return eatsbits::eatscript::Value(true);
    }, canvas);
    eval.registerNativeMemberFunction("ctx", "flip_y", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& , const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (canvas) canvas->flipY();
        return eatsbits::eatscript::Value(true);
    }, canvas);
    eval.registerNativeMemberFunction("ctx", "set_opacity", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (canvas && !args.empty()) canvas->setOpacity(args[0].asFloat());
        return eatsbits::eatscript::Value(true);
    }, canvas);
    eval.registerNativeMemberFunction("ctx", "set_tint", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (canvas && !args.empty()) {
            uint32_t col = args[0].isString() ? CardCanvas::parseColor(args[0].asString()) : static_cast<uint32_t>(args[0].asInt());
            canvas->setTint(col);
        }
        return eatsbits::eatscript::Value(true);
    }, canvas);
    eval.registerNativeMemberFunction("ctx", "set_corner_radius", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (canvas) {
            float r = eatsbits::eatscript::resolveArg(args, kwargs, 0, "radius", eatsbits::eatscript::Value(24.0)).asFloat(24.0f);
            canvas->setCornerRadius(r);
            CardTextureCache::instance().setDeckCornerRadius(r);
        }
        return eatsbits::eatscript::Value(true);
    }, canvas);

    // 11. High-Level Classic Deck Functions
    eatsbits::eatscript::RawHostFunction drawSuitFn = +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.size() < 4) return eatsbits::eatscript::Value(false);
        Suit s = CardCanvas::parseSuit(args[0].asString());
        uint32_t col = (args.size() > 4) ? (args[4].isString() ? CardCanvas::parseColor(args[4].asString()) : static_cast<uint32_t>(args[4].asInt())) : 0;
        canvas->drawSuit(s, args[1].asFloat(), args[2].asFloat(), args[3].asFloat(), col);
        return eatsbits::eatscript::Value(true);
    };

    eatsbits::eatscript::RawHostFunction drawCornerIndicesFn = +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto rankVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "rank", eatsbits::eatscript::Value("A"));
        auto suitVal = eatsbits::eatscript::resolveArg(args, kwargs, 1, "suit", eatsbits::eatscript::Value("spades"));
        float w = eatsbits::eatscript::resolveArg(args, kwargs, 2, "card_w", eatsbits::eatscript::Value(360.0)).asFloat(360.0f);
        float h = eatsbits::eatscript::resolveArg(args, kwargs, 3, "card_h", eatsbits::eatscript::Value(504.0)).asFloat(504.0f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 4, "color", eatsbits::eatscript::Value());
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0));
        float fSize = eatsbits::eatscript::resolveArg(args, kwargs, 5, "font_size", eatsbits::eatscript::Value(28.0)).asFloat(28.0f);
        canvas->drawCornerIndices(rankVal.asString(), CardCanvas::parseSuit(suitVal.asString()), w, h, col, fSize);
        return eatsbits::eatscript::Value(true);
    };

    eatsbits::eatscript::RawHostFunction drawPipLayoutFn = +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto rankVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "rank", eatsbits::eatscript::Value("1"));
        int r = rankVal.isString() ? CardCanvas::parseRank(rankVal.asString()) : rankVal.asInt();
        auto suitVal = eatsbits::eatscript::resolveArg(args, kwargs, 1, "suit", eatsbits::eatscript::Value("spades"));
        Suit s = CardCanvas::parseSuit(suitVal.asString());
        float w = eatsbits::eatscript::resolveArg(args, kwargs, 2, "card_w", eatsbits::eatscript::Value(360.0)).asFloat(360.0f);
        float h = eatsbits::eatscript::resolveArg(args, kwargs, 3, "card_h", eatsbits::eatscript::Value(504.0)).asFloat(504.0f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 4, "color", eatsbits::eatscript::Value());
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0));
        std::string variant = eatsbits::eatscript::resolveArg(args, kwargs, 5, "variant", eatsbits::eatscript::Value("classic")).asString();
        canvas->drawPipLayout(r, s, w, h, col, variant);
        return eatsbits::eatscript::Value(true);
    };

    eatsbits::eatscript::RawHostFunction drawCourtFn = +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto rankVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "rank", eatsbits::eatscript::Value("K"));
        auto suitVal = eatsbits::eatscript::resolveArg(args, kwargs, 1, "suit", eatsbits::eatscript::Value("spades"));
        Suit s = CardCanvas::parseSuit(suitVal.asString());
        float x = eatsbits::eatscript::resolveArg(args, kwargs, 2, "x", eatsbits::eatscript::Value(0.0)).asFloat();
        float y = eatsbits::eatscript::resolveArg(args, kwargs, 3, "y", eatsbits::eatscript::Value(0.0)).asFloat();
        float w = eatsbits::eatscript::resolveArg(args, kwargs, 4, "w", eatsbits::eatscript::Value(200.0)).asFloat(200.0f);
        float h = eatsbits::eatscript::resolveArg(args, kwargs, 5, "h", eatsbits::eatscript::Value(300.0)).asFloat(300.0f);
        float op = eatsbits::eatscript::resolveArg(args, kwargs, 6, "opacity", eatsbits::eatscript::Value(1.0)).asFloat(1.0f);
        auto tintVal = eatsbits::eatscript::resolveArg(args, kwargs, 7, "tint", eatsbits::eatscript::Value());
        uint32_t tint = tintVal.isString() ? CardCanvas::parseColor(tintVal.asString()) : static_cast<uint32_t>(tintVal.asInt(0));
        canvas->drawCourt(rankVal.asString(), s, x, y, w, h, op, tint);
        return eatsbits::eatscript::Value(true);
    };

    eatsbits::eatscript::RawHostFunction drawCardFaceFn = +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto rankVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "rank", eatsbits::eatscript::Value("A"));
        auto suitVal = eatsbits::eatscript::resolveArg(args, kwargs, 1, "suit", eatsbits::eatscript::Value("spades"));
        Suit s = CardCanvas::parseSuit(suitVal.asString());
        float w = eatsbits::eatscript::resolveArg(args, kwargs, 2, "card_w", eatsbits::eatscript::Value(360.0)).asFloat(360.0f);
        float h = eatsbits::eatscript::resolveArg(args, kwargs, 3, "card_h", eatsbits::eatscript::Value(504.0)).asFloat(504.0f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 4, "color", eatsbits::eatscript::Value());
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0));
        std::string layout = eatsbits::eatscript::resolveArg(args, kwargs, 5, "layout", eatsbits::eatscript::Value("classic")).asString();
        canvas->drawCardFace(rankVal.asString(), s, w, h, col, layout);
        return eatsbits::eatscript::Value(true);
    };

    eatsbits::eatscript::RawHostFunction drawRankFn = +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto rankVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "rank", eatsbits::eatscript::Value("A"));
        float x = eatsbits::eatscript::resolveArg(args, kwargs, 1, "x", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float y = eatsbits::eatscript::resolveArg(args, kwargs, 2, "y", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float size = eatsbits::eatscript::resolveArg(args, kwargs, 3, "size", eatsbits::eatscript::Value(24.0)).asFloat(24.0f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 4, "color", eatsbits::eatscript::Value("#ffffff"));
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0xFFFFFFFF));
        canvas->drawRank(rankVal.asString(), x, y, size, col);
        return eatsbits::eatscript::Value(true);
    };

    eatsbits::eatscript::RawHostFunction drawTextFn = +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto textVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "text", eatsbits::eatscript::Value(""));
        float x = eatsbits::eatscript::resolveArg(args, kwargs, 1, "x", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float y = eatsbits::eatscript::resolveArg(args, kwargs, 2, "y", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float size = eatsbits::eatscript::resolveArg(args, kwargs, 3, "size", eatsbits::eatscript::Value(16.0)).asFloat(16.0f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 4, "color", eatsbits::eatscript::Value("#ffffff"));
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0xFFFFFFFF));
        std::string align = eatsbits::eatscript::resolveArg(args, kwargs, 5, "align", eatsbits::eatscript::Value("left")).asString();
        std::string font = eatsbits::eatscript::resolveArg(args, kwargs, 6, "font", eatsbits::eatscript::Value("")).asString();
        canvas->drawText(textVal.asString(), x, y, size, col, align, font);
        return eatsbits::eatscript::Value(true);
    };

    eatsbits::eatscript::RawHostFunction drawPixelSpriteFn = +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.empty()) return eatsbits::eatscript::Value(false);
        std::vector<std::string> lines;
        const auto& spriteVal = args[0];
        if (spriteVal.isList()) {
            for (const auto& item : spriteVal.asList()) {
                lines.push_back(item.asString());
            }
        } else if (spriteVal.isString()) {
            std::stringstream ss(spriteVal.asString());
            std::string line;
            while (std::getline(ss, line)) {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                lines.push_back(line);
            }
        }
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cx", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 2, "cy", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float pSize = eatsbits::eatscript::resolveArg(args, kwargs, 3, "pixel_size", eatsbits::eatscript::Value(4.0)).asFloat(4.0f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 4, "color", eatsbits::eatscript::Value("#000000"));
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0xFF000000));
        auto onVal = eatsbits::eatscript::resolveArg(args, kwargs, 5, "on_char", eatsbits::eatscript::Value("#"));
        std::string onCharStr = onVal.asString();
        char onChar = onCharStr.empty() ? '#' : onCharStr[0];
        bool flipY = eatsbits::eatscript::resolveArg(args, kwargs, 6, "flip_y", eatsbits::eatscript::Value(false)).asBoolean(false);
        bool flipX = eatsbits::eatscript::resolveArg(args, kwargs, 7, "flip_x", eatsbits::eatscript::Value(false)).asBoolean(false);

        if (colVal.isDict() || (kwargs.find("palette") != kwargs.end() && kwargs.at("palette").isDict())) {
            const auto& palVal = colVal.isDict() ? colVal : kwargs.at("palette");
            std::unordered_map<char, uint32_t> pal;
            for (const auto& kv : palVal.asDict()) {
                if (!kv.first.empty()) {
                    uint32_t c = kv.second.isString() ? CardCanvas::parseColor(kv.second.asString())
                                                      : static_cast<uint32_t>(kv.second.asInt(0));
                    pal[kv.first[0]] = c;
                }
            }
            bool fy = eatsbits::eatscript::resolveArg(args, kwargs, 5, "flip_y", eatsbits::eatscript::Value(flipY)).asBoolean(flipY);
            bool fx = eatsbits::eatscript::resolveArg(args, kwargs, 6, "flip_x", eatsbits::eatscript::Value(flipX)).asBoolean(flipX);
            canvas->drawPixelSpritePalette(lines, static_cast<int>(std::round(cx)), static_cast<int>(std::round(cy)),
                                           std::max(1, static_cast<int>(std::round(pSize))), pal, fy, fx);
            return eatsbits::eatscript::Value(true);
        }
        canvas->drawPixelSprite(lines, cx, cy, pSize, col, onChar, flipY, flipX);
        return eatsbits::eatscript::Value(true);
    };

    eatsbits::eatscript::RawHostFunction drawPixelCardBaseFn = +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        int w = eatsbits::eatscript::resolveArg(args, kwargs, 0, "w", eatsbits::eatscript::Value(canvas->width())).asInt(canvas->width());
        int h = eatsbits::eatscript::resolveArg(args, kwargs, 1, "h", eatsbits::eatscript::Value(canvas->height())).asInt(canvas->height());
        uint32_t bg = parseColorArg(eatsbits::eatscript::resolveArg(args, kwargs, 2, "bg", eatsbits::eatscript::Value("#f6f2e8")), 0xFFF6F2E8u);
        uint32_t border = parseColorArg(eatsbits::eatscript::resolveArg(args, kwargs, 3, "border", eatsbits::eatscript::Value("")), 0u);
        int corner = eatsbits::eatscript::resolveArg(args, kwargs, 4, "corner", eatsbits::eatscript::Value(0)).asInt(0);
        uint32_t shade = parseColorArg(eatsbits::eatscript::resolveArg(args, kwargs, 5, "shade", eatsbits::eatscript::Value("")), 0u);
        uint32_t hi = parseColorArg(eatsbits::eatscript::resolveArg(args, kwargs, 6, "highlight", eatsbits::eatscript::Value("")), 0u);
        canvas->drawPixelCardBase(w, h, bg, border, corner, shade, hi);
        return eatsbits::eatscript::Value(true);
    };

    eatsbits::eatscript::RawHostFunction drawPixelRankFn = +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.empty()) return eatsbits::eatscript::Value(false);
        std::string rank = args[0].asString();
        int cx = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cx", eatsbits::eatscript::Value(0)).asInt(0);
        int cy = eatsbits::eatscript::resolveArg(args, kwargs, 2, "cy", eatsbits::eatscript::Value(0)).asInt(0);
        int sc = eatsbits::eatscript::resolveArg(args, kwargs, 3, "scale", eatsbits::eatscript::Value(1)).asInt(1);
        uint32_t col = parseColorArg(eatsbits::eatscript::resolveArg(args, kwargs, 4, "color", eatsbits::eatscript::Value("#1c1917")), 0xFF1C1917u);
        bool compact = eatsbits::eatscript::resolveArg(args, kwargs, 5, "compact", eatsbits::eatscript::Value(false)).asBoolean(false);
        bool fy = eatsbits::eatscript::resolveArg(args, kwargs, 6, "flip_y", eatsbits::eatscript::Value(false)).asBoolean(false);
        bool fx = eatsbits::eatscript::resolveArg(args, kwargs, 7, "flip_x", eatsbits::eatscript::Value(false)).asBoolean(false);
        canvas->drawPixelRank(rank, cx, cy, sc, col, compact, fy, fx);
        return eatsbits::eatscript::Value(true);
    };

    eatsbits::eatscript::RawHostFunction drawPixelSuitFn = +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.empty()) return eatsbits::eatscript::Value(false);
        Suit suit = CardCanvas::parseSuit(args[0].asString());
        int cx = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cx", eatsbits::eatscript::Value(0)).asInt(0);
        int cy = eatsbits::eatscript::resolveArg(args, kwargs, 2, "cy", eatsbits::eatscript::Value(0)).asInt(0);
        int sz = eatsbits::eatscript::resolveArg(args, kwargs, 3, "size", eatsbits::eatscript::Value(7)).asInt(7);
        uint32_t col = parseColorArg(eatsbits::eatscript::resolveArg(args, kwargs, 4, "color", eatsbits::eatscript::Value("#1c1917")), 0xFF1C1917u);
        bool fy = eatsbits::eatscript::resolveArg(args, kwargs, 5, "flip_y", eatsbits::eatscript::Value(false)).asBoolean(false);
        canvas->drawPixelSuit(suit, cx, cy, sz, col, fy);
        return eatsbits::eatscript::Value(true);
    };

    eatsbits::eatscript::RawHostFunction drawPixelIndicesFn = +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.size() < 2) return eatsbits::eatscript::Value(false);
        std::string rank = args[0].asString();
        Suit suit = CardCanvas::parseSuit(args[1].asString());
        int w = eatsbits::eatscript::resolveArg(args, kwargs, 2, "w", eatsbits::eatscript::Value(canvas->width())).asInt(canvas->width());
        int h = eatsbits::eatscript::resolveArg(args, kwargs, 3, "h", eatsbits::eatscript::Value(canvas->height())).asInt(canvas->height());
        uint32_t col = parseColorArg(eatsbits::eatscript::resolveArg(args, kwargs, 4, "color", eatsbits::eatscript::Value("")), 0u);
        std::string style = eatsbits::eatscript::resolveArg(args, kwargs, 5, "style", eatsbits::eatscript::Value("stacked")).asString();
        auto r = canvas->drawPixelIndices(rank, suit, w, h, col, style);
        std::map<std::string, eatsbits::eatscript::Value> out;
        out["x"] = eatsbits::eatscript::Value(static_cast<double>(r.x));
        out["y"] = eatsbits::eatscript::Value(static_cast<double>(r.y));
        out["w"] = eatsbits::eatscript::Value(static_cast<double>(r.w));
        out["h"] = eatsbits::eatscript::Value(static_cast<double>(r.h));
        out["cx"] = eatsbits::eatscript::Value(static_cast<double>(r.x + r.w / 2));
        out["cy"] = eatsbits::eatscript::Value(static_cast<double>(r.y + r.h / 2));
        return eatsbits::eatscript::Value(out);
    };

    eatsbits::eatscript::RawHostFunction drawPixelPipsFn = +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.size() < 2) return eatsbits::eatscript::Value(false);
        int rank = args[0].isNumber() ? args[0].asInt(1) : CardCanvas::parseRank(args[0].asString());
        Suit suit = CardCanvas::parseSuit(args[1].asString());
        int w = eatsbits::eatscript::resolveArg(args, kwargs, 2, "w", eatsbits::eatscript::Value(canvas->width())).asInt(canvas->width());
        int h = eatsbits::eatscript::resolveArg(args, kwargs, 3, "h", eatsbits::eatscript::Value(canvas->height())).asInt(canvas->height());
        uint32_t col = parseColorArg(eatsbits::eatscript::resolveArg(args, kwargs, 4, "color", eatsbits::eatscript::Value("")), 0u);
        canvas->drawPixelPips(rank, suit, w, h, col);
        return eatsbits::eatscript::Value(true);
    };

    eatsbits::eatscript::RawHostFunction drawPixelBitmapFn = +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.empty() || !args[0].isString()) return eatsbits::eatscript::Value(false);
        int cx = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cx", eatsbits::eatscript::Value(canvas->width() / 2)).asInt(canvas->width() / 2);
        int cy = eatsbits::eatscript::resolveArg(args, kwargs, 2, "cy", eatsbits::eatscript::Value(canvas->height() / 2)).asInt(canvas->height() / 2);
        int sc = eatsbits::eatscript::resolveArg(args, kwargs, 3, "scale", eatsbits::eatscript::Value(1)).asInt(1);
        int srcX = eatsbits::eatscript::resolveArg(args, kwargs, 4, "src_x", eatsbits::eatscript::Value(0)).asInt(0);
        int srcY = eatsbits::eatscript::resolveArg(args, kwargs, 5, "src_y", eatsbits::eatscript::Value(0)).asInt(0);
        int srcW = eatsbits::eatscript::resolveArg(args, kwargs, 6, "src_w", eatsbits::eatscript::Value(-1)).asInt(-1);
        int srcH = eatsbits::eatscript::resolveArg(args, kwargs, 7, "src_h", eatsbits::eatscript::Value(-1)).asInt(-1);
        bool fx = eatsbits::eatscript::resolveArg(args, kwargs, 8, "flip_x", eatsbits::eatscript::Value(false)).asBoolean(false);
        bool fy = eatsbits::eatscript::resolveArg(args, kwargs, 9, "flip_y", eatsbits::eatscript::Value(false)).asBoolean(false);
        std::string fit = eatsbits::eatscript::resolveArg(args, kwargs, 10, "fit", eatsbits::eatscript::Value("none")).asString();
        int boxW = eatsbits::eatscript::resolveArg(args, kwargs, 11, "box_w", eatsbits::eatscript::Value(0)).asInt(0);
        int boxH = eatsbits::eatscript::resolveArg(args, kwargs, 12, "box_h", eatsbits::eatscript::Value(0)).asInt(0);
        std::unordered_map<uint32_t, uint32_t> remap;
        auto palIt = kwargs.find("palette");
        if (palIt != kwargs.end() && palIt->second.isDict()) {
            for (const auto& kv : palIt->second.asDict()) {
                uint32_t fromC = CardCanvas::parseColor(kv.first) & 0x00FFFFFFu;
                uint32_t toC = parseColorArg(kv.second, 0u);
                remap[fromC] = toC;
            }
        }
        canvas->drawPixelBitmap(args[0].asString(), cx, cy, sc, srcX, srcY, srcW, srcH, fx, fy, fit, boxW, boxH,
                                remap.empty() ? nullptr : &remap);
        return eatsbits::eatscript::Value(true);
    };

    eval.setVariable("classic_deck", eatsbits::eatscript::Value(std::map<std::string, eatsbits::eatscript::Value>{}));
    eval.registerNativeMemberFunction("classic_deck", "draw_suit", drawSuitFn, canvas);
    eval.registerNativeMemberFunction("classic_deck", "draw_corner_indices", drawCornerIndicesFn, canvas);
    eval.registerNativeMemberFunction("classic_deck", "draw_pip_layout", drawPipLayoutFn, canvas);
    eval.registerNativeMemberFunction("classic_deck", "draw_court", drawCourtFn, canvas);
    eval.registerNativeMemberFunction("classic_deck", "draw_card_face", drawCardFaceFn, canvas);
    eval.registerNativeMemberFunction("classic_deck", "draw_rank", drawRankFn, canvas);
    eval.registerNativeMemberFunction("classic_deck", "draw_text", drawTextFn, canvas);
    eval.registerNativeMemberFunction("classic_deck", "draw_pixel_sprite", drawPixelSpriteFn, canvas);
    eval.registerNativeMemberFunction("classic_deck", "draw_pixel_card_base", drawPixelCardBaseFn, canvas);
    eval.registerNativeMemberFunction("classic_deck", "draw_pixel_rank", drawPixelRankFn, canvas);
    eval.registerNativeMemberFunction("classic_deck", "draw_pixel_suit", drawPixelSuitFn, canvas);
    eval.registerNativeMemberFunction("classic_deck", "draw_pixel_indices", drawPixelIndicesFn, canvas);
    eval.registerNativeMemberFunction("classic_deck", "draw_pixel_pips", drawPixelPipsFn, canvas);
    eval.registerNativeMemberFunction("classic_deck", "draw_pixel_bitmap", drawPixelBitmapFn, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_suit", drawSuitFn, canvas);
    eval.registerNativeMemberFunction("ctx", "draw_corner_indices", drawCornerIndicesFn, canvas);
    eval.registerNativeMemberFunction("ctx", "draw_pip_layout", drawPipLayoutFn, canvas);
    eval.registerNativeMemberFunction("ctx", "draw_court", drawCourtFn, canvas);
    eval.registerNativeMemberFunction("ctx", "draw_card_face", drawCardFaceFn, canvas);
    eval.registerNativeMemberFunction("ctx", "draw_rank", drawRankFn, canvas);
    eval.registerNativeMemberFunction("ctx", "draw_text", drawTextFn, canvas);
    eval.registerNativeMemberFunction("ctx", "draw_pixel_sprite", drawPixelSpriteFn, canvas);
    eval.registerNativeMemberFunction("ctx", "draw_pixel_card_base", drawPixelCardBaseFn, canvas);
    eval.registerNativeMemberFunction("ctx", "draw_pixel_rank", drawPixelRankFn, canvas);
    eval.registerNativeMemberFunction("ctx", "draw_pixel_suit", drawPixelSuitFn, canvas);
    eval.registerNativeMemberFunction("ctx", "draw_pixel_indices", drawPixelIndicesFn, canvas);
    eval.registerNativeMemberFunction("ctx", "draw_pixel_pips", drawPixelPipsFn, canvas);
    eval.registerNativeMemberFunction("ctx", "draw_pixel_bitmap", drawPixelBitmapFn, canvas);

    // 12. Ovals
    eval.registerNativeMemberFunction("ctx", "fill_oval", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 0, "cx", eatsbits::eatscript::Value(0.0)).asFloat();
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cy", eatsbits::eatscript::Value(0.0)).asFloat();
        float rx = eatsbits::eatscript::resolveArg(args, kwargs, 2, "rx", eatsbits::eatscript::Value(10.0)).asFloat(10.0f);
        float ry = eatsbits::eatscript::resolveArg(args, kwargs, 3, "ry", eatsbits::eatscript::Value(10.0)).asFloat(10.0f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 4, "color", eatsbits::eatscript::Value("#ffffff"));
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0xFFFFFFFF));
        canvas->fillOval(cx, cy, rx, ry, col);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "stroke_oval", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 0, "cx", eatsbits::eatscript::Value(0.0)).asFloat();
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cy", eatsbits::eatscript::Value(0.0)).asFloat();
        float rx = eatsbits::eatscript::resolveArg(args, kwargs, 2, "rx", eatsbits::eatscript::Value(10.0)).asFloat(10.0f);
        float ry = eatsbits::eatscript::resolveArg(args, kwargs, 3, "ry", eatsbits::eatscript::Value(10.0)).asFloat(10.0f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 4, "color", eatsbits::eatscript::Value("#ffffff"));
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0xFFFFFFFF));
        float lw = eatsbits::eatscript::resolveArg(args, kwargs, 5, "line_width", eatsbits::eatscript::Value(1.0)).asFloat(1.0f);
        canvas->strokeOval(cx, cy, rx, ry, col, lw);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    // 13. Symmetry Scope
    eval.registerNativeMemberFunction("ctx", "begin_symmetry", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        bool mx = eatsbits::eatscript::resolveArg(args, kwargs, 0, "mirror_x", eatsbits::eatscript::Value(true)).asBoolean(true);
        bool my = eatsbits::eatscript::resolveArg(args, kwargs, 1, "mirror_y", eatsbits::eatscript::Value(true)).asBoolean(true);
        canvas->beginSymmetry(mx, my);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "end_symmetry", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& , const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (canvas) canvas->endSymmetry();
        return eatsbits::eatscript::Value(true);
    }, canvas);

    // 14. Baroque Architectural Primitives
    eval.registerNativeMemberFunction("ctx", "draw_volute", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 0, "cx", eatsbits::eatscript::Value(0.0)).asFloat();
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cy", eatsbits::eatscript::Value(0.0)).asFloat();
        float r = eatsbits::eatscript::resolveArg(args, kwargs, 2, "radius", eatsbits::eatscript::Value(30.0)).asFloat(30.0f);
        float turns = eatsbits::eatscript::resolveArg(args, kwargs, 3, "turns", eatsbits::eatscript::Value(1.25)).asFloat(1.25f);
        float aStart = eatsbits::eatscript::resolveArg(args, kwargs, 4, "angle_start", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 5, "color", eatsbits::eatscript::Value("#D4AF37"));
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0xFFD4AF37));
        float width = eatsbits::eatscript::resolveArg(args, kwargs, 6, "width", eatsbits::eatscript::Value(3.5)).asFloat(3.5f);
        std::string prof = eatsbits::eatscript::resolveArg(args, kwargs, 7, "profile", eatsbits::eatscript::Value("fluted_ridge")).asString();

        canvas->drawVolute(cx, cy, r, turns, aStart, col, width, prof);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_acanthus", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float x1 = 0.0f, y1 = 0.0f, x2 = 100.0f, y2 = 100.0f;
        if (kwargs.find("from") != kwargs.end()) {
            auto fVal = kwargs.at("from");
            if (fVal.isList() && fVal.asList().size() >= 2) {
                const auto& fl = fVal.asList();
                x1 = fl[0].asFloat();
                y1 = fl[1].asFloat();
            }
        }
        if (kwargs.find("to") != kwargs.end()) {
            auto tVal = kwargs.at("to");
            if (tVal.isList() && tVal.asList().size() >= 2) {
                const auto& tl = tVal.asList();
                x2 = tl[0].asFloat();
                y2 = tl[1].asFloat();
            }
        }
        int lobes = eatsbits::eatscript::resolveArg(args, kwargs, 4, "lobes", eatsbits::eatscript::Value(4)).asInt(4);
        std::string curlDir = eatsbits::eatscript::resolveArg(args, kwargs, 5, "curl_dir", eatsbits::eatscript::Value("left")).asString();
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 6, "color", eatsbits::eatscript::Value("#EDE6D6"));
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0xFFEDE6D6));
        auto sColVal = eatsbits::eatscript::resolveArg(args, kwargs, 7, "stroke", eatsbits::eatscript::Value("#D4AF37"));
        uint32_t sCol = sColVal.isString() ? CardCanvas::parseColor(sColVal.asString()) : static_cast<uint32_t>(sColVal.asInt(0xFFD4AF37));
        float sWidth = eatsbits::eatscript::resolveArg(args, kwargs, 8, "stroke_width", eatsbits::eatscript::Value(1.2)).asFloat(1.2f);

        canvas->drawAcanthus(x1, y1, x2, y2, lobes, curlDir, col, sCol, sWidth);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "repeat_beads", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float inset = eatsbits::eatscript::resolveArg(args, kwargs, 0, "inset", eatsbits::eatscript::Value(12.0)).asFloat(12.0f);
        float radius = eatsbits::eatscript::resolveArg(args, kwargs, 1, "radius", eatsbits::eatscript::Value(3.5)).asFloat(3.5f);
        float spacing = eatsbits::eatscript::resolveArg(args, kwargs, 2, "spacing", eatsbits::eatscript::Value(10.0)).asFloat(10.0f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 3, "color", eatsbits::eatscript::Value("#D4AF37"));
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0xFFD4AF37));

        canvas->repeatBeads(inset, radius, spacing, col);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    // Botanical & Historical Floral Primitives
    eval.registerNativeMemberFunction("ctx", "draw_flower", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 0, "cx", eatsbits::eatscript::Value(0.0)).asFloat();
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cy", eatsbits::eatscript::Value(0.0)).asFloat();
        float radius = eatsbits::eatscript::resolveArg(args, kwargs, 2, "radius", eatsbits::eatscript::Value(20.0)).asFloat(20.0f);
        int petals = eatsbits::eatscript::resolveArg(args, kwargs, 3, "petals", eatsbits::eatscript::Value(8)).asInt(8);
        std::string style = eatsbits::eatscript::resolveArg(args, kwargs, 4, "style", eatsbits::eatscript::Value("rosette")).asString();
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 5, "color", eatsbits::eatscript::Value("#FFFFFF"));
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0xFFFFFFFF));
        auto sColVal = eatsbits::eatscript::resolveArg(args, kwargs, 6, "stroke", eatsbits::eatscript::Value("#B81D2B"));
        uint32_t sCol = sColVal.isString() ? CardCanvas::parseColor(sColVal.asString()) : static_cast<uint32_t>(sColVal.asInt(0xFFB81D2B));
        auto cColVal = eatsbits::eatscript::resolveArg(args, kwargs, 7, "center", eatsbits::eatscript::Value("#B81D2B"));
        uint32_t cCol = cColVal.isString() ? CardCanvas::parseColor(cColVal.asString()) : static_cast<uint32_t>(cColVal.asInt(0xFFB81D2B));
        float sw = eatsbits::eatscript::resolveArg(args, kwargs, 8, "stroke_width", eatsbits::eatscript::Value(1.4)).asFloat(1.4f);
        float angle = eatsbits::eatscript::resolveArg(args, kwargs, 9, "angle", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);

        canvas->drawFlower(cx, cy, radius, petals, style, col, sCol, cCol, sw, angle);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_leaf", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float x = eatsbits::eatscript::resolveArg(args, kwargs, 0, "x", eatsbits::eatscript::Value(0.0)).asFloat();
        float y = eatsbits::eatscript::resolveArg(args, kwargs, 1, "y", eatsbits::eatscript::Value(0.0)).asFloat();
        float length = eatsbits::eatscript::resolveArg(args, kwargs, 2, "length", eatsbits::eatscript::Value(18.0)).asFloat(18.0f);
        float width = eatsbits::eatscript::resolveArg(args, kwargs, 3, "width", eatsbits::eatscript::Value(8.0)).asFloat(8.0f);
        float angle = eatsbits::eatscript::resolveArg(args, kwargs, 4, "angle", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        std::string style = eatsbits::eatscript::resolveArg(args, kwargs, 5, "style", eatsbits::eatscript::Value("lance")).asString();
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 6, "color", eatsbits::eatscript::Value("#5EA872"));
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0xFF5EA872));
        auto sColVal = eatsbits::eatscript::resolveArg(args, kwargs, 7, "stroke", eatsbits::eatscript::Value("#16354D"));
        uint32_t sCol = sColVal.isString() ? CardCanvas::parseColor(sColVal.asString()) : static_cast<uint32_t>(sColVal.asInt(0xFF16354D));
        auto vColVal = eatsbits::eatscript::resolveArg(args, kwargs, 8, "vein", eatsbits::eatscript::Value(""));
        uint32_t vCol = (vColVal.isString() && !vColVal.asString().empty()) ? CardCanvas::parseColor(vColVal.asString()) : 0u;
        float sw = eatsbits::eatscript::resolveArg(args, kwargs, 9, "stroke_width", eatsbits::eatscript::Value(1.2)).asFloat(1.2f);

        canvas->drawLeaf(x, y, length, width, angle, style, col, sCol, vCol, sw);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_vine", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float x0 = 0.0f, y0 = 0.0f, cx1 = 0.0f, cy1 = 0.0f, cx2 = 0.0f, cy2 = 0.0f, x1 = 100.0f, y1 = 100.0f;
        bool hasCp1 = false, hasCp2 = false;
        auto readPt = [](const eatsbits::eatscript::Value& v, float& ox, float& oy) -> bool {
            if (v.isList() && v.asList().size() >= 2) {
                ox = v.asList()[0].asFloat();
                oy = v.asList()[1].asFloat();
                return true;
            }
            return false;
        };
        if (kwargs.count("from")) readPt(kwargs.at("from"), x0, y0);
        else if (args.size() >= 1) readPt(args[0], x0, y0);
        if (kwargs.count("to")) readPt(kwargs.at("to"), x1, y1);
        else if (args.size() >= 4) readPt(args[3], x1, y1);
        if (kwargs.count("cp1")) hasCp1 = readPt(kwargs.at("cp1"), cx1, cy1);
        else if (args.size() >= 2) hasCp1 = readPt(args[1], cx1, cy1);
        if (kwargs.count("cp2")) hasCp2 = readPt(kwargs.at("cp2"), cx2, cy2);
        else if (args.size() >= 3) hasCp2 = readPt(args[2], cx2, cy2);
        if (!hasCp1) { cx1 = x0 + (x1 - x0) * 0.33f; cy1 = y0 + (y1 - y0) * 0.33f; }
        if (!hasCp2) { cx2 = hasCp1 ? cx1 : (x0 + (x1 - x0) * 0.66f); cy2 = hasCp1 ? cy1 : (y0 + (y1 - y0) * 0.66f); }

        float width = eatsbits::eatscript::resolveArg(args, kwargs, 4, "width", eatsbits::eatscript::Value(2.4)).asFloat(2.4f);
        float taper = eatsbits::eatscript::resolveArg(args, kwargs, 5, "taper", eatsbits::eatscript::Value(0.45)).asFloat(0.45f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 6, "color", eatsbits::eatscript::Value("#5EA872"));
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0xFF5EA872));
        auto sColVal = eatsbits::eatscript::resolveArg(args, kwargs, 7, "stroke", eatsbits::eatscript::Value("#142C44"));
        uint32_t sCol = sColVal.isString() ? CardCanvas::parseColor(sColVal.asString()) : static_cast<uint32_t>(sColVal.asInt(0xFF142C44));
        int leaves = eatsbits::eatscript::resolveArg(args, kwargs, 8, "leaves", eatsbits::eatscript::Value(5)).asInt(5);
        float leafLen = eatsbits::eatscript::resolveArg(args, kwargs, 9, "leaf_length", eatsbits::eatscript::Value(16.0)).asFloat(16.0f);
        float leafWid = eatsbits::eatscript::resolveArg(args, kwargs, 10, "leaf_width", eatsbits::eatscript::Value(7.5)).asFloat(7.5f);
        std::string leafStyle = eatsbits::eatscript::resolveArg(args, kwargs, 11, "leaf_style", eatsbits::eatscript::Value("lance")).asString();
        auto lColVal = eatsbits::eatscript::resolveArg(args, kwargs, 12, "leaf_color", eatsbits::eatscript::Value(""));
        uint32_t lCol = (lColVal.isString() && !lColVal.asString().empty()) ? CardCanvas::parseColor(lColVal.asString()) : 0u;
        std::string leafSide = eatsbits::eatscript::resolveArg(args, kwargs, 13, "leaf_side", eatsbits::eatscript::Value("both")).asString();
        float sw = eatsbits::eatscript::resolveArg(args, kwargs, 14, "stroke_width", eatsbits::eatscript::Value(1.1)).asFloat(1.1f);

        canvas->drawVine(x0, y0, cx1, cy1, cx2, cy2, x1, y1, width, taper, col, sCol,
                         leaves, leafLen, leafWid, leafStyle, lCol, leafSide, sw);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_wave_border", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float x = eatsbits::eatscript::resolveArg(args, kwargs, 0, "x", eatsbits::eatscript::Value(20.0)).asFloat(20.0f);
        float y = eatsbits::eatscript::resolveArg(args, kwargs, 1, "y", eatsbits::eatscript::Value(20.0)).asFloat(20.0f);
        float w = eatsbits::eatscript::resolveArg(args, kwargs, 2, "w", eatsbits::eatscript::Value(320.0)).asFloat(320.0f);
        float h = eatsbits::eatscript::resolveArg(args, kwargs, 3, "h", eatsbits::eatscript::Value(464.0)).asFloat(464.0f);
        float amp = eatsbits::eatscript::resolveArg(args, kwargs, 4, "amplitude", eatsbits::eatscript::Value(9.0)).asFloat(9.0f);
        float wl = eatsbits::eatscript::resolveArg(args, kwargs, 5, "wavelength", eatsbits::eatscript::Value(34.0)).asFloat(34.0f);
        float bw = eatsbits::eatscript::resolveArg(args, kwargs, 6, "band_width", eatsbits::eatscript::Value(8.0)).asFloat(8.0f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 7, "color", eatsbits::eatscript::Value("#FFFFFF"));
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0xFFFFFFFF));
        auto sColVal = eatsbits::eatscript::resolveArg(args, kwargs, 8, "stroke", eatsbits::eatscript::Value("#B81D2B"));
        uint32_t sCol = sColVal.isString() ? CardCanvas::parseColor(sColVal.asString()) : static_cast<uint32_t>(sColVal.asInt(0xFFB81D2B));
        auto bgVal = eatsbits::eatscript::resolveArg(args, kwargs, 9, "bg", eatsbits::eatscript::Value(""));
        uint32_t bgCol = (bgVal.isString() && !bgVal.asString().empty()) ? CardCanvas::parseColor(bgVal.asString()) : 0u;
        float sw = eatsbits::eatscript::resolveArg(args, kwargs, 10, "stroke_width", eatsbits::eatscript::Value(1.8)).asFloat(1.8f);
        std::string style = eatsbits::eatscript::resolveArg(args, kwargs, 11, "style", eatsbits::eatscript::Value("ribbon")).asString();

        canvas->drawWaveBorder(x, y, w, h, amp, wl, bw, col, sCol, bgCol, sw, style);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_scalloped_ring", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 0, "cx", eatsbits::eatscript::Value(0.0)).asFloat();
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cy", eatsbits::eatscript::Value(0.0)).asFloat();
        float r = eatsbits::eatscript::resolveArg(args, kwargs, 2, "radius", eatsbits::eatscript::Value(80.0)).asFloat(80.0f);
        int lobes = eatsbits::eatscript::resolveArg(args, kwargs, 3, "lobes", eatsbits::eatscript::Value(24)).asInt(24);
        float amp = eatsbits::eatscript::resolveArg(args, kwargs, 4, "amplitude", eatsbits::eatscript::Value(4.5)).asFloat(4.5f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 5, "color", eatsbits::eatscript::Value("#FFFFFF"));
        uint32_t col = (colVal.isString() && colVal.asString().empty()) ? 0u
                     : (colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0xFFFFFFFF)));
        auto sColVal = eatsbits::eatscript::resolveArg(args, kwargs, 6, "stroke", eatsbits::eatscript::Value("#B81D2B"));
        uint32_t sCol = sColVal.isString() ? CardCanvas::parseColor(sColVal.asString()) : static_cast<uint32_t>(sColVal.asInt(0xFFB81D2B));
        float sw = eatsbits::eatscript::resolveArg(args, kwargs, 7, "stroke_width", eatsbits::eatscript::Value(1.6)).asFloat(1.6f);
        std::string style = eatsbits::eatscript::resolveArg(args, kwargs, 8, "style", eatsbits::eatscript::Value("scallop")).asString();

        canvas->drawScallopedRing(cx, cy, r, lobes, amp, col, sCol, sw, style);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "repeat_border_motif", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float x = eatsbits::eatscript::resolveArg(args, kwargs, 0, "x", eatsbits::eatscript::Value(24.0)).asFloat(24.0f);
        float y = eatsbits::eatscript::resolveArg(args, kwargs, 1, "y", eatsbits::eatscript::Value(24.0)).asFloat(24.0f);
        float w = eatsbits::eatscript::resolveArg(args, kwargs, 2, "w", eatsbits::eatscript::Value(312.0)).asFloat(312.0f);
        float h = eatsbits::eatscript::resolveArg(args, kwargs, 3, "h", eatsbits::eatscript::Value(456.0)).asFloat(456.0f);
        float spacing = eatsbits::eatscript::resolveArg(args, kwargs, 4, "spacing", eatsbits::eatscript::Value(24.0)).asFloat(24.0f);
        std::string style = eatsbits::eatscript::resolveArg(args, kwargs, 5, "style", eatsbits::eatscript::Value("rosette_fan")).asString();
        float size = eatsbits::eatscript::resolveArg(args, kwargs, 6, "size", eatsbits::eatscript::Value(8.5)).asFloat(8.5f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 7, "color", eatsbits::eatscript::Value("#FFFFFF"));
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0xFFFFFFFF));
        auto sColVal = eatsbits::eatscript::resolveArg(args, kwargs, 8, "stroke", eatsbits::eatscript::Value("#142C44"));
        uint32_t sCol = sColVal.isString() ? CardCanvas::parseColor(sColVal.asString()) : static_cast<uint32_t>(sColVal.asInt(0xFF142C44));
        auto aColVal = eatsbits::eatscript::resolveArg(args, kwargs, 9, "accent", eatsbits::eatscript::Value("#6DB87E"));
        uint32_t aCol = aColVal.isString() ? CardCanvas::parseColor(aColVal.asString()) : static_cast<uint32_t>(aColVal.asInt(0xFF6DB87E));
        float sw = eatsbits::eatscript::resolveArg(args, kwargs, 10, "stroke_width", eatsbits::eatscript::Value(1.1)).asFloat(1.1f);

        canvas->repeatBorderMotif(x, y, w, h, spacing, style, size, col, sCol, aCol, sw);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "stroke_cartouche", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 0, "cx", eatsbits::eatscript::Value(0.0)).asFloat();
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cy", eatsbits::eatscript::Value(0.0)).asFloat();
        float rx = eatsbits::eatscript::resolveArg(args, kwargs, 2, "rx", eatsbits::eatscript::Value(100.0)).asFloat(100.0f);
        float ry = eatsbits::eatscript::resolveArg(args, kwargs, 3, "ry", eatsbits::eatscript::Value(140.0)).asFloat(140.0f);
        std::string style = eatsbits::eatscript::resolveArg(args, kwargs, 4, "style", eatsbits::eatscript::Value("baroque_oval")).asString();
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 5, "color", eatsbits::eatscript::Value("#D4AF37"));
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0xFFD4AF37));
        float lw = eatsbits::eatscript::resolveArg(args, kwargs, 6, "line_width", eatsbits::eatscript::Value(2.5)).asFloat(2.5f);

        canvas->strokeCartouche(cx, cy, rx, ry, style, col, lw);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_ornate_suit", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto sVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "suit", eatsbits::eatscript::Value("spades"));
        Suit s = CardCanvas::parseSuit(sVal.asString());
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cx", eatsbits::eatscript::Value(0.0)).asFloat();
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 2, "cy", eatsbits::eatscript::Value(0.0)).asFloat();
        float sz = eatsbits::eatscript::resolveArg(args, kwargs, 3, "size", eatsbits::eatscript::Value(100.0)).asFloat(100.0f);
        auto bodyVal = eatsbits::eatscript::resolveArg(args, kwargs, 4, "body_color", eatsbits::eatscript::Value());
        uint32_t bodyCol = bodyVal.isString() ? CardCanvas::parseColor(bodyVal.asString()) : static_cast<uint32_t>(bodyVal.asInt(0));
        auto filigreeVal = eatsbits::eatscript::resolveArg(args, kwargs, 5, "filigree_color", eatsbits::eatscript::Value("#D4AF37"));
        uint32_t filigreeCol = filigreeVal.isString() ? CardCanvas::parseColor(filigreeVal.asString()) : static_cast<uint32_t>(filigreeVal.asInt(0xFFD4AF37));

        canvas->drawOrnateSuit(s, cx, cy, sz, bodyCol, filigreeCol);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_baroque_corner", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float x = eatsbits::eatscript::resolveArg(args, kwargs, 0, "x", eatsbits::eatscript::Value(0.0)).asFloat();
        float y = eatsbits::eatscript::resolveArg(args, kwargs, 1, "y", eatsbits::eatscript::Value(0.0)).asFloat();
        float sz = eatsbits::eatscript::resolveArg(args, kwargs, 2, "size", eatsbits::eatscript::Value(80.0)).asFloat(80.0f);
        auto gVal = eatsbits::eatscript::resolveArg(args, kwargs, 3, "gold_color", eatsbits::eatscript::Value("#D4AF37"));
        uint32_t gCol = gVal.isString() ? CardCanvas::parseColor(gVal.asString()) : static_cast<uint32_t>(gVal.asInt(0xFFD4AF37));
        auto aVal = eatsbits::eatscript::resolveArg(args, kwargs, 4, "accent_color", eatsbits::eatscript::Value("#FFF8DC"));
        uint32_t aCol = aVal.isString() ? CardCanvas::parseColor(aVal.asString()) : static_cast<uint32_t>(aVal.asInt(0xFFFFF8DC));

        canvas->drawBaroqueCorner(x, y, sz, gCol, aCol);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_baroque_cartouche", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 0, "cx", eatsbits::eatscript::Value(0.0)).asFloat();
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cy", eatsbits::eatscript::Value(0.0)).asFloat();
        float rx = eatsbits::eatscript::resolveArg(args, kwargs, 2, "rx", eatsbits::eatscript::Value(110.0)).asFloat(110.0f);
        float ry = eatsbits::eatscript::resolveArg(args, kwargs, 3, "ry", eatsbits::eatscript::Value(140.0)).asFloat(140.0f);
        auto gVal = eatsbits::eatscript::resolveArg(args, kwargs, 4, "gold_color", eatsbits::eatscript::Value("#D4AF37"));
        uint32_t gCol = gVal.isString() ? CardCanvas::parseColor(gVal.asString()) : static_cast<uint32_t>(gVal.asInt(0xFFD4AF37));
        auto aVal = eatsbits::eatscript::resolveArg(args, kwargs, 5, "accent_color", eatsbits::eatscript::Value("#FFF8DC"));
        uint32_t aCol = aVal.isString() ? CardCanvas::parseColor(aVal.asString()) : static_cast<uint32_t>(aVal.asInt(0xFFFFF8DC));
        float lw = eatsbits::eatscript::resolveArg(args, kwargs, 6, "line_width", eatsbits::eatscript::Value(2.8)).asFloat(2.8f);

        canvas->drawBaroqueCartouche(cx, cy, rx, ry, gCol, aCol, lw);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_baroque_crest", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 0, "cx", eatsbits::eatscript::Value(0.0)).asFloat();
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cy", eatsbits::eatscript::Value(0.0)).asFloat();
        float sz = eatsbits::eatscript::resolveArg(args, kwargs, 2, "scale", eatsbits::eatscript::Value(1.0)).asFloat(1.0f);
        auto gVal = eatsbits::eatscript::resolveArg(args, kwargs, 3, "gold_color", eatsbits::eatscript::Value("#D4AF37"));
        uint32_t gCol = gVal.isString() ? CardCanvas::parseColor(gVal.asString()) : static_cast<uint32_t>(gVal.asInt(0xFFD4AF37));
        auto aVal = eatsbits::eatscript::resolveArg(args, kwargs, 4, "accent_color", eatsbits::eatscript::Value("#FFF8DC"));
        uint32_t aCol = aVal.isString() ? CardCanvas::parseColor(aVal.asString()) : static_cast<uint32_t>(aVal.asInt(0xFFFFF8DC));
        bool flipY = eatsbits::eatscript::resolveArg(args, kwargs, 5, "flip_y", eatsbits::eatscript::Value(false)).asBoolean(false);

        canvas->drawBaroqueCrest(cx, cy, sz, gCol, aCol, flipY);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_baroque_spade", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 0, "cx", eatsbits::eatscript::Value(0.0)).asFloat();
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cy", eatsbits::eatscript::Value(0.0)).asFloat();
        float sz = eatsbits::eatscript::resolveArg(args, kwargs, 2, "size", eatsbits::eatscript::Value(160.0)).asFloat(160.0f);
        auto bVal = eatsbits::eatscript::resolveArg(args, kwargs, 3, "body_color", eatsbits::eatscript::Value("#14151A"));
        uint32_t bCol = bVal.isString() ? CardCanvas::parseColor(bVal.asString()) : static_cast<uint32_t>(bVal.asInt(0xFF14151A));
        auto fVal = eatsbits::eatscript::resolveArg(args, kwargs, 4, "filigree_color", eatsbits::eatscript::Value("#D4AF37"));
        uint32_t fCol = fVal.isString() ? CardCanvas::parseColor(fVal.asString()) : static_cast<uint32_t>(fVal.asInt(0xFFD4AF37));
        auto aVal = eatsbits::eatscript::resolveArg(args, kwargs, 5, "accent_color", eatsbits::eatscript::Value("#FFF8DC"));
        uint32_t aCol = aVal.isString() ? CardCanvas::parseColor(aVal.asString()) : static_cast<uint32_t>(aVal.asInt(0xFFFFF8DC));

        canvas->drawBaroqueSpade(cx, cy, sz, bCol, fCol, aCol);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_baroque_under_foliage", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 0, "cx", eatsbits::eatscript::Value(0.0)).asFloat();
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cy", eatsbits::eatscript::Value(0.0)).asFloat();
        float rx = eatsbits::eatscript::resolveArg(args, kwargs, 2, "rx", eatsbits::eatscript::Value(110.0)).asFloat(110.0f);
        float ry = eatsbits::eatscript::resolveArg(args, kwargs, 3, "ry", eatsbits::eatscript::Value(140.0)).asFloat(140.0f);
        auto fVal = eatsbits::eatscript::resolveArg(args, kwargs, 4, "foliage_color", eatsbits::eatscript::Value("#232730"));
        uint32_t fCol = fVal.isString() ? CardCanvas::parseColor(fVal.asString()) : static_cast<uint32_t>(fVal.asInt(0xFF232730));
        auto hVal = eatsbits::eatscript::resolveArg(args, kwargs, 5, "highlight_color", eatsbits::eatscript::Value("#3D4452"));
        uint32_t hCol = hVal.isString() ? CardCanvas::parseColor(hVal.asString()) : static_cast<uint32_t>(hVal.asInt(0xFF3D4452));

        canvas->drawBaroqueUnderFoliage(cx, cy, rx, ry, fCol, hCol);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "set_elevation", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float zBase = eatsbits::eatscript::resolveArg(args, kwargs, 0, "z_base", eatsbits::eatscript::Value(0.75)).asFloat(0.75f);
        float bulge = eatsbits::eatscript::resolveArg(args, kwargs, 1, "bulge", eatsbits::eatscript::Value(1.0)).asFloat(1.0f);
        canvas->setElevation(zBase, bulge);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "reset_elevation", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& , const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (canvas) canvas->resetElevation();
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "set_material", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        std::string mat = eatsbits::eatscript::resolveArg(args, kwargs, 0, "material", eatsbits::eatscript::Value("auto")).asString();
        canvas->setMaterial(mat);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "reset_material", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& , const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (canvas) canvas->resetMaterial();
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "begin_radial_symmetry", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        int nFold = eatsbits::eatscript::resolveArg(args, kwargs, 0, "n_fold", eatsbits::eatscript::Value(8)).asInt(8);
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cx", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 2, "cy", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        bool mir = eatsbits::eatscript::resolveArg(args, kwargs, 3, "mirror_sectors", eatsbits::eatscript::Value(false)).asBoolean(false);
        canvas->beginRadialSymmetry(nFold, cx, cy, mir);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "end_radial_symmetry", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& , const std::map<std::string, eatsbits::eatscript::Value>& ) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (canvas) canvas->endRadialSymmetry();
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_baroque_arch", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 0, "cx", eatsbits::eatscript::Value(180.0)).asFloat(180.0f);
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cy", eatsbits::eatscript::Value(252.0)).asFloat(252.0f);
        float rx = eatsbits::eatscript::resolveArg(args, kwargs, 2, "rx", eatsbits::eatscript::Value(136.0)).asFloat(136.0f);
        float ry = eatsbits::eatscript::resolveArg(args, kwargs, 3, "ry", eatsbits::eatscript::Value(195.0)).asFloat(195.0f);
        std::string style = eatsbits::eatscript::resolveArg(args, kwargs, 4, "style", eatsbits::eatscript::Value("oval_clasp")).asString();
        auto gVal = eatsbits::eatscript::resolveArg(args, kwargs, 5, "gold_color", eatsbits::eatscript::Value("#C5A869"));
        uint32_t gCol = gVal.isString() ? CardCanvas::parseColor(gVal.asString()) : static_cast<uint32_t>(gVal.asInt(0xFFC5A869));
        auto aVal = eatsbits::eatscript::resolveArg(args, kwargs, 6, "accent_color", eatsbits::eatscript::Value("#FFF3D1"));
        uint32_t aCol = aVal.isString() ? CardCanvas::parseColor(aVal.asString()) : static_cast<uint32_t>(aVal.asInt(0xFFFFF3D1));
        float lw = eatsbits::eatscript::resolveArg(args, kwargs, 7, "line_width", eatsbits::eatscript::Value(2.6)).asFloat(2.6f);
        canvas->drawBaroqueArch(cx, cy, rx, ry, style, gCol, aCol, lw);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_gem_pip", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto sVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "suit", eatsbits::eatscript::Value("hearts"));
        Suit s = CardCanvas::parseSuit(sVal.asString());
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cx", eatsbits::eatscript::Value(180.0)).asFloat(180.0f);
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 2, "cy", eatsbits::eatscript::Value(252.0)).asFloat(252.0f);
        float sz = eatsbits::eatscript::resolveArg(args, kwargs, 3, "size", eatsbits::eatscript::Value(60.0)).asFloat(60.0f);
        auto gemVal = eatsbits::eatscript::resolveArg(args, kwargs, 4, "gem_color", eatsbits::eatscript::Value());
        uint32_t gemCol = gemVal.isString() ? CardCanvas::parseColor(gemVal.asString()) : static_cast<uint32_t>(gemVal.asInt(0));
        auto gVal = eatsbits::eatscript::resolveArg(args, kwargs, 5, "gold_color", eatsbits::eatscript::Value("#C5A869"));
        uint32_t gCol = gVal.isString() ? CardCanvas::parseColor(gVal.asString()) : static_cast<uint32_t>(gVal.asInt(0xFFC5A869));
        std::string style = eatsbits::eatscript::resolveArg(args, kwargs, 6, "style", eatsbits::eatscript::Value("auto")).asString();
        canvas->drawGemPip(s, cx, cy, sz, gemCol, gCol, style);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_pip_trellis", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto rVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "rank", eatsbits::eatscript::Value("2"));
        int r = rVal.isString() ? CardCanvas::parseRank(rVal.asString()) : rVal.asInt(2);
        auto sVal = eatsbits::eatscript::resolveArg(args, kwargs, 1, "suit", eatsbits::eatscript::Value("spades"));
        Suit s = CardCanvas::parseSuit(sVal.asString());
        float w = eatsbits::eatscript::resolveArg(args, kwargs, 2, "card_w", eatsbits::eatscript::Value(360.0)).asFloat(360.0f);
        float h = eatsbits::eatscript::resolveArg(args, kwargs, 3, "card_h", eatsbits::eatscript::Value(504.0)).asFloat(504.0f);
        auto gVal = eatsbits::eatscript::resolveArg(args, kwargs, 4, "gold_color", eatsbits::eatscript::Value("#C5A869"));
        uint32_t gCol = gVal.isString() ? CardCanvas::parseColor(gVal.asString()) : static_cast<uint32_t>(gVal.asInt(0xFFC5A869));
        auto silVal = eatsbits::eatscript::resolveArg(args, kwargs, 5, "silver_color", eatsbits::eatscript::Value("#6E737B"));
        uint32_t silCol = silVal.isString() ? CardCanvas::parseColor(silVal.asString()) : static_cast<uint32_t>(silVal.asInt(0xFF6E737B));
        canvas->drawPipTrellis(r, s, w, h, gCol, silCol);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_baroque_court_bust", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        std::string rStr = eatsbits::eatscript::resolveArg(args, kwargs, 0, "rank", eatsbits::eatscript::Value("K")).asString();
        auto sVal = eatsbits::eatscript::resolveArg(args, kwargs, 1, "suit", eatsbits::eatscript::Value("spades"));
        Suit s = CardCanvas::parseSuit(sVal.asString());
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 2, "cx", eatsbits::eatscript::Value(180.0)).asFloat(180.0f);
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 3, "cy", eatsbits::eatscript::Value(252.0)).asFloat(252.0f);
        float rx = eatsbits::eatscript::resolveArg(args, kwargs, 4, "rx", eatsbits::eatscript::Value(128.0)).asFloat(128.0f);
        float ry = eatsbits::eatscript::resolveArg(args, kwargs, 5, "ry", eatsbits::eatscript::Value(186.0)).asFloat(186.0f);
        auto gVal = eatsbits::eatscript::resolveArg(args, kwargs, 6, "gold_color", eatsbits::eatscript::Value("#C5A869"));
        uint32_t gCol = gVal.isString() ? CardCanvas::parseColor(gVal.asString()) : static_cast<uint32_t>(gVal.asInt(0xFFC5A869));
        auto silVal = eatsbits::eatscript::resolveArg(args, kwargs, 7, "silver_color", eatsbits::eatscript::Value("#B8BDC4"));
        uint32_t silCol = silVal.isString() ? CardCanvas::parseColor(silVal.asString()) : static_cast<uint32_t>(silVal.asInt(0xFFB8BDC4));
        auto gemVal = eatsbits::eatscript::resolveArg(args, kwargs, 8, "gem_color", eatsbits::eatscript::Value("#A80C18"));
        uint32_t gemCol = gemVal.isString() ? CardCanvas::parseColor(gemVal.asString()) : static_cast<uint32_t>(gemVal.asInt(0xFFA80C18));
        canvas->drawBaroqueCourtBust(rStr, s, cx, cy, rx, ry, gCol, silCol, gemCol);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_sculpted_svg", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas || args.empty()) return eatsbits::eatscript::Value(false);
        std::string xml = eatsbits::eatscript::resolveArg(args, kwargs, 0, "svg_xml", eatsbits::eatscript::Value("")).asString();
        float x = eatsbits::eatscript::resolveArg(args, kwargs, 1, "x", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float y = eatsbits::eatscript::resolveArg(args, kwargs, 2, "y", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float w = eatsbits::eatscript::resolveArg(args, kwargs, 3, "w", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        float h = eatsbits::eatscript::resolveArg(args, kwargs, 4, "h", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        float zMin = eatsbits::eatscript::resolveArg(args, kwargs, 5, "z_min", eatsbits::eatscript::Value(0.35)).asFloat(0.35f);
        float zMax = eatsbits::eatscript::resolveArg(args, kwargs, 6, "z_max", eatsbits::eatscript::Value(1.25)).asFloat(1.25f);
        float bulge = eatsbits::eatscript::resolveArg(args, kwargs, 7, "bulge", eatsbits::eatscript::Value(1.15)).asFloat(1.15f);
        canvas->drawSculptedVector(xml, x, y, w, h, zMin, zMax, bulge);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "apply_finish", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        std::string style = eatsbits::eatscript::resolveArg(args, kwargs, 0, "style", eatsbits::eatscript::Value("relief")).asString();
        float az = eatsbits::eatscript::resolveArg(args, kwargs, 1, "light_azimuth", eatsbits::eatscript::Value(135.0)).asFloat(135.0f);
        float el = eatsbits::eatscript::resolveArg(args, kwargs, 2, "light_elevation", eatsbits::eatscript::Value(45.0)).asFloat(45.0f);
        float ao = eatsbits::eatscript::resolveArg(args, kwargs, 3, "ao_intensity", eatsbits::eatscript::Value(1.6)).asFloat(1.6f);
        float depth = eatsbits::eatscript::resolveArg(args, kwargs, 4, "relief_depth", eatsbits::eatscript::Value(4.0)).asFloat(4.0f);
        auto patVal = eatsbits::eatscript::resolveArg(args, kwargs, 5, "patina_color", eatsbits::eatscript::Value());
        uint32_t patCol = patVal.isString() ? CardCanvas::parseColor(patVal.asString()) : static_cast<uint32_t>(patVal.asInt(0));
        auto hlVal = eatsbits::eatscript::resolveArg(args, kwargs, 6, "highlight_color", eatsbits::eatscript::Value());
        uint32_t hlCol = hlVal.isString() ? CardCanvas::parseColor(hlVal.asString()) : static_cast<uint32_t>(hlVal.asInt(0));
        float grain = eatsbits::eatscript::resolveArg(args, kwargs, 7, "paper_grain", eatsbits::eatscript::Value(0.15)).asFloat(0.15f);
        float bleed = eatsbits::eatscript::resolveArg(args, kwargs, 8, "ink_bleed", eatsbits::eatscript::Value(0.20)).asFloat(0.20f);

        canvas->applyFinish(style, az, el, ao, depth, patCol, hlCol, grain, bleed);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eatsbits::eatscript::RawHostFunction applyFilterFn = +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        std::string effect = eatsbits::eatscript::resolveArg(args, kwargs, 0, "effect", eatsbits::eatscript::Value("toon")).asString();
        float intensity = eatsbits::eatscript::resolveArg(args, kwargs, 1, "intensity", eatsbits::eatscript::Value(1.0)).asFloat(1.0f);

        // Resolve effect-specific alias keywords onto param1 and param2
        float p1 = eatsbits::eatscript::resolveArg(args, kwargs, 2, "param1", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        if (p1 < 0.0f) {
            for (const char* k : {"levels", "focus_y", "curvature", "hatch_density", "aberration", "threshold", "radius"}) {
                if (kwargs.find(k) != kwargs.end()) {
                    p1 = kwargs.at(k).asFloat(-1.0f);
                    break;
                }
            }
        }

        float p2 = eatsbits::eatscript::resolveArg(args, kwargs, 3, "param2", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        if (p2 < 0.0f) {
            for (const char* k : {"outline", "edge_strength", "focus_width", "scale", "scanlines", "color_mix", "jitter", "softness", "blur_radius", "edge_darkening"}) {
                if (kwargs.find(k) != kwargs.end()) {
                    p2 = kwargs.at(k).asFloat(-1.0f);
                    break;
                }
            }
        }

        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 4, "color", eatsbits::eatscript::Value());
        if (!colVal.isString() && colVal.asInt(0) == 0 && kwargs.find("tint") != kwargs.end()) {
            colVal = kwargs.at("tint");
        }
        uint32_t col = colVal.isString() ? CardCanvas::parseColor(colVal.asString()) : static_cast<uint32_t>(colVal.asInt(0));

        canvas->applyFilter(effect, intensity, p1, p2, col);
        return eatsbits::eatscript::Value(true);
    };

    eval.registerNativeMemberFunction("ctx", "apply_filter", applyFilterFn, canvas);
    eval.registerNativeMemberFunction("ctx", "apply_post_process", applyFilterFn, canvas);

    auto applyShaderFn = [&eval, canvas](const auto& args, const auto& kwargs) {
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto fnVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "shader",
                     eatsbits::eatscript::resolveArg(args, kwargs, 0, "func", eatsbits::eatscript::Value("")));

        eatsbits::eatscript::FunctionDef* funcDef = nullptr;
        std::string inlineCode;
        if (fnVal.isFunction() && fnVal.asFuncDef()) {
            funcDef = fnVal.asFuncDef().get();
        } else if (fnVal.isString()) {
            const std::string& s = fnVal.asString();
            if (eval.hasVariable(s)) {
                auto v = eval.getVariable(s);
                if (v.isFunction() && v.asFuncDef()) {
                    funcDef = v.asFuncDef().get();
                }
            }
            if (!funcDef && s.find("def ") != std::string::npos) {
                inlineCode = s;
            }
        }

        auto rVal = eatsbits::eatscript::resolveArg(args, kwargs, 1, "rank", eatsbits::eatscript::Value(1));
        int r = rVal.isString() ? CardCanvas::parseRank(rVal.asString()) : rVal.asInt(1);
        auto sVal = eatsbits::eatscript::resolveArg(args, kwargs, 2, "suit", eatsbits::eatscript::Value("spades"));
        Suit suit = sVal.isString() ? CardCanvas::parseSuit(sVal.asString()) : static_cast<Suit>( std::clamp(sVal.asInt(0), 0, 3) );
        float intensity = eatsbits::eatscript::resolveArg(args, kwargs, 3, "intensity", eatsbits::eatscript::Value(1.0)).asFloat(1.0f);
        float u0 = eatsbits::eatscript::resolveArg(args, kwargs, 4, "u0", eval.hasVariable("u0") ? eval.getVariable("u0") : (eval.hasVariable("tint_r") ? eval.getVariable("tint_r") : eatsbits::eatscript::Value(0.0))).asFloat(0.0f);
        float u1 = eatsbits::eatscript::resolveArg(args, kwargs, 5, "u1", eval.hasVariable("u1") ? eval.getVariable("u1") : (eval.hasVariable("tint_g") ? eval.getVariable("tint_g") : eatsbits::eatscript::Value(0.0))).asFloat(0.0f);
        float u2 = eatsbits::eatscript::resolveArg(args, kwargs, 6, "u2", eval.hasVariable("u2") ? eval.getVariable("u2") : (eval.hasVariable("tint_b") ? eval.getVariable("tint_b") : eatsbits::eatscript::Value(0.0))).asFloat(0.0f);
        float u3 = eatsbits::eatscript::resolveArg(args, kwargs, 7, "u3", eval.hasVariable("u3") ? eval.getVariable("u3") : (eval.hasVariable("tint_active") ? eval.getVariable("tint_active") : eatsbits::eatscript::Value(0.0))).asFloat(0.0f);

        canvas->applyShader(funcDef, inlineCode, r, suit, intensity, u0, u1, u2, u3);
        return eatsbits::eatscript::Value(true);
    };

    eval.registerMemberFunction("ctx", "apply_shader", applyShaderFn);
    eval.registerMemberFunction("ctx", "draw_shader", applyShaderFn);

    eval.registerNativeMemberFunction("ctx", "set_light_source", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float x = eatsbits::eatscript::resolveArg(args, kwargs, 0, "x", eatsbits::eatscript::Value(static_cast<double>(canvas->width()) * 0.5)).asFloat();
        float y = eatsbits::eatscript::resolveArg(args, kwargs, 1, "y", eatsbits::eatscript::Value(static_cast<double>(canvas->height()) * 0.28)).asFloat();
        float z = eatsbits::eatscript::resolveArg(args, kwargs, 2, "z", eatsbits::eatscript::Value(550.0)).asFloat(550.0f);
        float intensity = eatsbits::eatscript::resolveArg(args, kwargs, 3, "intensity", eatsbits::eatscript::Value(1.0)).asFloat(1.0f);
        canvas->setLightSource(x, y, z, intensity);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_svg", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto svgVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "svg", eatsbits::eatscript::Value(""));
        if (!svgVal.isString()) return eatsbits::eatscript::Value(false);
        float x = eatsbits::eatscript::resolveArg(args, kwargs, 1, "x", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float y = eatsbits::eatscript::resolveArg(args, kwargs, 2, "y", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float w = eatsbits::eatscript::resolveArg(args, kwargs, 3, "w", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        float h = eatsbits::eatscript::resolveArg(args, kwargs, 4, "h", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        canvas->drawVector(svgVal.asString(), x, y, w, h);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_svg_file", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto pathVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "path", eatsbits::eatscript::Value(""));
        if (!pathVal.isString()) return eatsbits::eatscript::Value(false);
        float x = eatsbits::eatscript::resolveArg(args, kwargs, 1, "x", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float y = eatsbits::eatscript::resolveArg(args, kwargs, 2, "y", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float w = eatsbits::eatscript::resolveArg(args, kwargs, 3, "w", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        float h = eatsbits::eatscript::resolveArg(args, kwargs, 4, "h", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        bool cover = eatsbits::eatscript::resolveArg(args, kwargs, 5, "cover", eatsbits::eatscript::Value(true)).asInt(1) != 0;
        canvas->drawVectorFile(pathVal.asString(), x, y, w, h, cover);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_vector", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto vecVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "data", eatsbits::eatscript::Value(""));
        if (!vecVal.isString()) return eatsbits::eatscript::Value(false);
        float x = eatsbits::eatscript::resolveArg(args, kwargs, 1, "x", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float y = eatsbits::eatscript::resolveArg(args, kwargs, 2, "y", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float w = eatsbits::eatscript::resolveArg(args, kwargs, 3, "w", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        float h = eatsbits::eatscript::resolveArg(args, kwargs, 4, "h", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        bool cover = eatsbits::eatscript::resolveArg(args, kwargs, 5, "cover", eatsbits::eatscript::Value(false)).asInt(0) != 0;
        canvas->drawVector(vecVal.asString(), x, y, w, h, cover);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_vector_file", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto pathVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "path", eatsbits::eatscript::Value(""));
        if (!pathVal.isString()) return eatsbits::eatscript::Value(false);
        float x = eatsbits::eatscript::resolveArg(args, kwargs, 1, "x", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float y = eatsbits::eatscript::resolveArg(args, kwargs, 2, "y", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float w = eatsbits::eatscript::resolveArg(args, kwargs, 3, "w", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        float h = eatsbits::eatscript::resolveArg(args, kwargs, 4, "h", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        bool cover = eatsbits::eatscript::resolveArg(args, kwargs, 5, "cover", eatsbits::eatscript::Value(true)).asInt(1) != 0;
        canvas->drawVectorFile(pathVal.asString(), x, y, w, h, cover);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_sculpted_vector", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto vecVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "data", eatsbits::eatscript::Value(""));
        if (!vecVal.isString()) return eatsbits::eatscript::Value(false);
        float x = eatsbits::eatscript::resolveArg(args, kwargs, 1, "x", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float y = eatsbits::eatscript::resolveArg(args, kwargs, 2, "y", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float w = eatsbits::eatscript::resolveArg(args, kwargs, 3, "w", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        float h = eatsbits::eatscript::resolveArg(args, kwargs, 4, "h", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        float zMin = eatsbits::eatscript::resolveArg(args, kwargs, 5, "z_min", eatsbits::eatscript::Value(0.35)).asFloat(0.35f);
        float zMax = eatsbits::eatscript::resolveArg(args, kwargs, 6, "z_max", eatsbits::eatscript::Value(1.25)).asFloat(1.25f);
        float bulge = eatsbits::eatscript::resolveArg(args, kwargs, 7, "bulge", eatsbits::eatscript::Value(1.15)).asFloat(1.15f);
        canvas->drawSculptedVector(vecVal.asString(), x, y, w, h, zMin, zMax, bulge);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_image_file", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto pathVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "path", eatsbits::eatscript::Value(""));
        if (!pathVal.isString()) return eatsbits::eatscript::Value(false);
        float x = eatsbits::eatscript::resolveArg(args, kwargs, 1, "x", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float y = eatsbits::eatscript::resolveArg(args, kwargs, 2, "y", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        float w = eatsbits::eatscript::resolveArg(args, kwargs, 3, "w", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        float h = eatsbits::eatscript::resolveArg(args, kwargs, 4, "h", eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
        bool cover = eatsbits::eatscript::resolveArg(args, kwargs, 5, "cover", eatsbits::eatscript::Value(true)).asInt(1) != 0;
        canvas->drawImageFile(pathVal.asString(), x, y, w, h, cover);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_tiled_detail", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto pathVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "path", eatsbits::eatscript::Value(""));
        if (!pathVal.isString()) return eatsbits::eatscript::Value(false);
        float tileSize = eatsbits::eatscript::resolveArg(args, kwargs, 1, "tile_size", eatsbits::eatscript::Value(320.0)).asFloat(320.0f);
        float strength = eatsbits::eatscript::resolveArg(args, kwargs, 2, "strength", eatsbits::eatscript::Value(0.65)).asFloat(0.65f);
        canvas->drawTiledDetailFile(pathVal.asString(), tileSize, strength);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "apply_gradient_lut", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto minVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "mineral_map", eatsbits::eatscript::Value(""));
        auto lutVal = eatsbits::eatscript::resolveArg(args, kwargs, 1, "lut", eatsbits::eatscript::Value(""));
        if (!minVal.isString() || !lutVal.isString()) return eatsbits::eatscript::Value(false);
        float noiseAmp = eatsbits::eatscript::resolveArg(args, kwargs, 2, "noise_amp", eatsbits::eatscript::Value(0.02)).asFloat(0.02f);
        bool cover = eatsbits::eatscript::resolveArg(args, kwargs, 3, "cover", eatsbits::eatscript::Value(true)).asInt(1) != 0;
        float tileSize = eatsbits::eatscript::resolveArg(args, kwargs, 4, "tile_size", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        canvas->applyGradientLut(minVal.asString(), lutVal.asString(), noiseAmp, cover, tileSize);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_mineral_b64", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        auto b64Val = eatsbits::eatscript::resolveArg(args, kwargs, 0, "data", eatsbits::eatscript::Value(""));
        if (!b64Val.isString()) return eatsbits::eatscript::Value(false);
        float noiseAmp = eatsbits::eatscript::resolveArg(args, kwargs, 1, "noise_amp", eatsbits::eatscript::Value(0.02)).asFloat(0.02f);
        bool cover = eatsbits::eatscript::resolveArg(args, kwargs, 2, "cover", eatsbits::eatscript::Value(true)).asInt(1) != 0;
        float tileSize = eatsbits::eatscript::resolveArg(args, kwargs, 3, "tile_size", eatsbits::eatscript::Value(512.0)).asFloat(512.0f);
        canvas->drawMineralB64(b64Val.asString(), noiseAmp, cover, tileSize);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_marble", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        CardCanvas::MarbleParams p;

        // Support either a single dict argument or named kwargs / positional args
        if (!args.empty() && args[0].isDict()) {
            const auto& d = args[0];
            if (d.hasKey("x"))               p.x = d.get("x").asFloat(0.0f);
            if (d.hasKey("y"))               p.y = d.get("y").asFloat(0.0f);
            if (d.hasKey("w"))               p.w = d.get("w").asFloat(-1.0f);
            if (d.hasKey("h"))               p.h = d.get("h").asFloat(-1.0f);
            if (d.hasKey("base_color"))      p.baseColor = resolveColorVal(d.get("base_color"));
            if (d.hasKey("vein_color"))      p.veinColor = resolveColorVal(d.get("vein_color"));
            if (d.hasKey("halo_color"))      p.haloColor = resolveColorVal(d.get("halo_color"));
            if (d.hasKey("accent_color"))    p.accentColor = resolveColorVal(d.get("accent_color"));
            if (d.hasKey("scale"))           p.scale = d.get("scale").asFloat(p.scale);
            if (d.hasKey("warp"))            p.warp = d.get("warp").asFloat(p.warp);
            if (d.hasKey("vein_sharpness"))  p.veinSharpness = d.get("vein_sharpness").asFloat(p.veinSharpness);
            if (d.hasKey("vein_strength"))   p.veinStrength = d.get("vein_strength").asFloat(p.veinStrength);
            if (d.hasKey("cross_veins"))     p.crossVeins = d.get("cross_veins").asFloat(p.crossVeins);
            if (d.hasKey("accent_strength")) p.accentStrength = d.get("accent_strength").asFloat(p.accentStrength);
            if (d.hasKey("cloud_strength"))  p.cloudStrength = d.get("cloud_strength").asFloat(p.cloudStrength);
            if (d.hasKey("breccia"))         p.breccia = d.get("breccia").asFloat(p.breccia);
            if (d.hasKey("translucency"))    p.translucency = d.get("translucency").asFloat(p.translucency);
            if (d.hasKey("inclusions"))      p.inclusions = d.get("inclusions").asFloat(p.inclusions);
            if (d.hasKey("macro_gradient"))  p.macroGradient = d.get("macro_gradient").asFloat(p.macroGradient);
            if (d.hasKey("light_response"))  p.lightResponse = d.get("light_response").asFloat(p.lightResponse);
            if (d.hasKey("angle"))           p.angleDeg = d.get("angle").asFloat(p.angleDeg);
            if (d.hasKey("grain"))           p.grain = d.get("grain").asFloat(p.grain);
            if (d.hasKey("seed"))            p.seed = static_cast<uint32_t>(d.get("seed").asInt(static_cast<int>(p.seed)));
        } else {
            auto baseVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "base_color", eatsbits::eatscript::Value());
            auto veinVal = eatsbits::eatscript::resolveArg(args, kwargs, 1, "vein_color", eatsbits::eatscript::Value());
            auto haloVal = eatsbits::eatscript::resolveArg(args, kwargs, 2, "halo_color", eatsbits::eatscript::Value());
            auto accVal  = eatsbits::eatscript::resolveArg(args, kwargs, 3, "accent_color", eatsbits::eatscript::Value());
            if (!baseVal.isNil()) p.baseColor   = resolveColorVal(baseVal);
            if (!veinVal.isNil()) p.veinColor   = resolveColorVal(veinVal);
            if (!haloVal.isNil()) p.haloColor   = resolveColorVal(haloVal);
            if (!accVal.isNil())  p.accentColor = resolveColorVal(accVal);
            p.x              = eatsbits::eatscript::resolveArg(args, kwargs, 4,  "x",               eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
            p.y              = eatsbits::eatscript::resolveArg(args, kwargs, 5,  "y",               eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
            p.w              = eatsbits::eatscript::resolveArg(args, kwargs, 6,  "w",               eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
            p.h              = eatsbits::eatscript::resolveArg(args, kwargs, 7,  "h",               eatsbits::eatscript::Value(-1.0)).asFloat(-1.0f);
            p.scale          = eatsbits::eatscript::resolveArg(args, kwargs, 8,  "scale",           eatsbits::eatscript::Value(static_cast<double>(p.scale))).asFloat(p.scale);
            p.warp           = eatsbits::eatscript::resolveArg(args, kwargs, 9,  "warp",            eatsbits::eatscript::Value(static_cast<double>(p.warp))).asFloat(p.warp);
            p.veinSharpness  = eatsbits::eatscript::resolveArg(args, kwargs, 10, "vein_sharpness",  eatsbits::eatscript::Value(static_cast<double>(p.veinSharpness))).asFloat(p.veinSharpness);
            p.veinStrength   = eatsbits::eatscript::resolveArg(args, kwargs, 11, "vein_strength",   eatsbits::eatscript::Value(static_cast<double>(p.veinStrength))).asFloat(p.veinStrength);
            p.crossVeins     = eatsbits::eatscript::resolveArg(args, kwargs, 12, "cross_veins",     eatsbits::eatscript::Value(static_cast<double>(p.crossVeins))).asFloat(p.crossVeins);
            p.accentStrength = eatsbits::eatscript::resolveArg(args, kwargs, 13, "accent_strength", eatsbits::eatscript::Value(static_cast<double>(p.accentStrength))).asFloat(p.accentStrength);
            p.cloudStrength  = eatsbits::eatscript::resolveArg(args, kwargs, 14, "cloud_strength",  eatsbits::eatscript::Value(static_cast<double>(p.cloudStrength))).asFloat(p.cloudStrength);
            p.angleDeg       = eatsbits::eatscript::resolveArg(args, kwargs, 15, "angle",           eatsbits::eatscript::Value(static_cast<double>(p.angleDeg))).asFloat(p.angleDeg);
            p.grain          = eatsbits::eatscript::resolveArg(args, kwargs, 16, "grain",           eatsbits::eatscript::Value(static_cast<double>(p.grain))).asFloat(p.grain);
            p.seed           = static_cast<uint32_t>(eatsbits::eatscript::resolveArg(args, kwargs, 17, "seed", eatsbits::eatscript::Value(p.seed)).asInt(static_cast<int>(p.seed)));
            p.breccia        = eatsbits::eatscript::resolveArg(args, kwargs, 18, "breccia",         eatsbits::eatscript::Value(static_cast<double>(p.breccia))).asFloat(p.breccia);
            p.translucency   = eatsbits::eatscript::resolveArg(args, kwargs, 19, "translucency",    eatsbits::eatscript::Value(static_cast<double>(p.translucency))).asFloat(p.translucency);
            p.inclusions     = eatsbits::eatscript::resolveArg(args, kwargs, 20, "inclusions",      eatsbits::eatscript::Value(static_cast<double>(p.inclusions))).asFloat(p.inclusions);
            p.macroGradient  = eatsbits::eatscript::resolveArg(args, kwargs, 21, "macro_gradient",  eatsbits::eatscript::Value(static_cast<double>(p.macroGradient))).asFloat(p.macroGradient);
            p.lightResponse  = eatsbits::eatscript::resolveArg(args, kwargs, 22, "light_response",  eatsbits::eatscript::Value(static_cast<double>(p.lightResponse))).asFloat(p.lightResponse);
        }

        canvas->drawMarble(p);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    // Horological & Clockwork Drafting Primitives
    eval.registerNativeMemberFunction("ctx", "draw_gear", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 0, "cx", eatsbits::eatscript::Value(canvas->width() * 0.5)).asFloat();
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cy", eatsbits::eatscript::Value(canvas->height() * 0.5)).asFloat();
        float r  = eatsbits::eatscript::resolveArg(args, kwargs, 2, "radius", eatsbits::eatscript::Value(48.0)).asFloat(48.0f);
        int teeth  = eatsbits::eatscript::resolveArg(args, kwargs, 3, "teeth", eatsbits::eatscript::Value(20)).asInt(20);
        int spokes = eatsbits::eatscript::resolveArg(args, kwargs, 4, "spokes", eatsbits::eatscript::Value(5)).asInt(5);
        float ang  = eatsbits::eatscript::resolveArg(args, kwargs, 5, "angle", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 6, "color", eatsbits::eatscript::Value("#c5a869"));
        uint32_t col = resolveColorVal(colVal);
        float lw = eatsbits::eatscript::resolveArg(args, kwargs, 7, "line_width", eatsbits::eatscript::Value(1.4)).asFloat(1.4f);
        bool dashed = eatsbits::eatscript::resolveArg(args, kwargs, 8, "dashed_pitch", eatsbits::eatscript::Value(true)).asInt(1) != 0;
        canvas->drawGear(cx, cy, r, teeth, spokes, ang, col, lw, dashed);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_astrolabe_ring", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 0, "cx", eatsbits::eatscript::Value(canvas->width() * 0.5)).asFloat();
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cy", eatsbits::eatscript::Value(canvas->height() * 0.5)).asFloat();
        float r  = eatsbits::eatscript::resolveArg(args, kwargs, 2, "radius", eatsbits::eatscript::Value(96.0)).asFloat(96.0f);
        int ticks = eatsbits::eatscript::resolveArg(args, kwargs, 3, "ticks", eatsbits::eatscript::Value(36)).asInt(36);
        float bw  = eatsbits::eatscript::resolveArg(args, kwargs, 4, "band_width", eatsbits::eatscript::Value(10.0)).asFloat(10.0f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 5, "color", eatsbits::eatscript::Value("#c5a869"));
        uint32_t col = resolveColorVal(colVal);
        float lw = eatsbits::eatscript::resolveArg(args, kwargs, 6, "line_width", eatsbits::eatscript::Value(1.2)).asFloat(1.2f);
        canvas->drawAstrolabeRing(cx, cy, r, ticks, bw, col, lw);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_compass_rose", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 0, "cx", eatsbits::eatscript::Value(canvas->width() * 0.5)).asFloat();
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cy", eatsbits::eatscript::Value(canvas->height() * 0.5)).asFloat();
        float r  = eatsbits::eatscript::resolveArg(args, kwargs, 2, "radius", eatsbits::eatscript::Value(64.0)).asFloat(64.0f);
        int pts  = eatsbits::eatscript::resolveArg(args, kwargs, 3, "points", eatsbits::eatscript::Value(4)).asInt(4);
        float ang = eatsbits::eatscript::resolveArg(args, kwargs, 4, "angle", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 5, "color", eatsbits::eatscript::Value("#c5a869"));
        uint32_t col = resolveColorVal(colVal);
        float lw = eatsbits::eatscript::resolveArg(args, kwargs, 6, "line_width", eatsbits::eatscript::Value(1.4)).asFloat(1.4f);
        canvas->drawCompassRose(cx, cy, r, pts, ang, col, lw);
        return eatsbits::eatscript::Value(true);
    }, canvas);

    eval.registerNativeMemberFunction("ctx", "draw_orrery_rays", +[](void* _ctx, const std::vector<eatsbits::eatscript::Value>& args, const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        auto* canvas = static_cast<CardCanvas*>(_ctx);
        if (!canvas) return eatsbits::eatscript::Value(false);
        float cx = eatsbits::eatscript::resolveArg(args, kwargs, 0, "cx", eatsbits::eatscript::Value(canvas->width() * 0.5)).asFloat();
        float cy = eatsbits::eatscript::resolveArg(args, kwargs, 1, "cy", eatsbits::eatscript::Value(canvas->height() * 0.5)).asFloat();
        float rIn  = eatsbits::eatscript::resolveArg(args, kwargs, 2, "inner_radius", eatsbits::eatscript::Value(32.0)).asFloat(32.0f);
        float rOut = eatsbits::eatscript::resolveArg(args, kwargs, 3, "outer_radius", eatsbits::eatscript::Value(140.0)).asFloat(140.0f);
        int cnt  = eatsbits::eatscript::resolveArg(args, kwargs, 4, "count", eatsbits::eatscript::Value(16)).asInt(16);
        float ang = eatsbits::eatscript::resolveArg(args, kwargs, 5, "angle", eatsbits::eatscript::Value(0.0)).asFloat(0.0f);
        auto colVal = eatsbits::eatscript::resolveArg(args, kwargs, 6, "color", eatsbits::eatscript::Value("#c5a869"));
        uint32_t col = resolveColorVal(colVal);
        float lw = eatsbits::eatscript::resolveArg(args, kwargs, 7, "line_width", eatsbits::eatscript::Value(1.0)).asFloat(1.0f);
        canvas->drawOrreryRays(cx, cy, rIn, rOut, cnt, ang, col, lw);
        return eatsbits::eatscript::Value(true);
    }, canvas);
}

void CardCanvas::drawGear(float cx, float cy, float radius, int teeth, int spokes,
                          float angleDeg, uint32_t color, float lineWidth, bool dashedPitch) {
    if (radius <= 1.0f) return;
    const int tN = std::clamp(teeth, 4, 128);
    const float rot = angleDeg * 0.01745329252f;
    const float rRoot = radius * 0.89f;
    const float rTip  = radius * 1.04f;
    const float step  = 6.28318530718f / static_cast<float>(tN);

    // Outer involute-style trapezoidal gear profile
    for (int i = 0; i < tN; ++i) {
        const float a0 = rot + static_cast<float>(i) * step;
        const float a1 = a0 + step * 0.16f;
        const float a2 = a0 + step * 0.34f;
        const float a3 = a0 + step * 0.66f;
        const float a4 = a0 + step * 0.84f;
        const float a5 = a0 + step;

        auto pt = [&](float a, float r) -> std::pair<float, float> {
            return { cx + std::cos(a) * r, cy + std::sin(a) * r };
        };
        auto p0 = pt(a0, rRoot);
        auto p1 = pt(a1, rRoot);
        auto p2 = pt(a2, rTip);
        auto p3 = pt(a3, rTip);
        auto p4 = pt(a4, rRoot);
        auto p5 = pt(a5, rRoot);

        drawLine(p0.first, p0.second, p1.first, p1.second, color, lineWidth);
        drawLine(p1.first, p1.second, p2.first, p2.second, color, lineWidth);
        drawLine(p2.first, p2.second, p3.first, p3.second, color, lineWidth);
        drawLine(p3.first, p3.second, p4.first, p4.second, color, lineWidth);
        drawLine(p4.first, p4.second, p5.first, p5.second, color, lineWidth);

        if (dashedPitch) {
            auto d0 = pt(a0 + step * 0.20f, rRoot);
            auto d1 = pt(a0 + step * 0.72f, rRoot);
            drawLine(d0.first, d0.second, d1.first, d1.second, color, lineWidth * 0.75f);
        }
    }

    // Inner double rim, hub, and arbor ring
    strokeCircle(cx, cy, radius * 0.77f, color, lineWidth);
    strokeCircle(cx, cy, radius * 0.71f, color, lineWidth * 0.8f);
    strokeCircle(cx, cy, radius * 0.24f, color, lineWidth);
    strokeCircle(cx, cy, radius * 0.09f, color, lineWidth * 0.85f);

    // Wireframe tapered radial spokes
    const int sN = std::clamp(spokes, 0, 24);
    if (sN > 0) {
        const float sStep = 6.28318530718f / static_cast<float>(sN);
        const float rHub = radius * 0.24f;
        const float rRim = radius * 0.71f;
        const float hwHub = radius * 0.062f;
        const float hwRim = radius * 0.042f;
        for (int i = 0; i < sN; ++i) {
            const float a = rot + static_cast<float>(i) * sStep;
            const float ca = std::cos(a), sa = std::sin(a);
            const float px = -sa, py = ca;
            drawLine(cx + ca * rHub + px * hwHub, cy + sa * rHub + py * hwHub,
                     cx + ca * rRim + px * hwRim, cy + sa * rRim + py * hwRim, color, lineWidth * 0.9f);
            drawLine(cx + ca * rHub - px * hwHub, cy + sa * rHub - py * hwHub,
                     cx + ca * rRim - px * hwRim, cy + sa * rRim - py * hwRim, color, lineWidth * 0.9f);
        }
    }
}

void CardCanvas::drawAstrolabeRing(float cx, float cy, float radius, int ticks, float bandWidth,
                                   uint32_t color, float lineWidth) {
    if (radius <= 1.0f) return;
    const float halfB = std::max(1.0f, bandWidth * 0.5f);
    const float rOut = radius + halfB;
    const float rIn  = std::max(1.0f, radius - halfB);
    strokeCircle(cx, cy, rOut, color, lineWidth);
    strokeCircle(cx, cy, rIn, color, lineWidth);

    const int tN = std::clamp(ticks, 0, 180);
    if (tN > 0) {
        const float step = 6.28318530718f / static_cast<float>(tN);
        for (int i = 0; i < tN; ++i) {
            const float a = static_cast<float>(i) * step;
            const float ca = std::cos(a), sa = std::sin(a);
            drawLine(cx + ca * rIn, cy + sa * rIn, cx + ca * rOut, cy + sa * rOut, color, lineWidth * 0.8f);
        }
    }
}

void CardCanvas::drawCompassRose(float cx, float cy, float radius, int points, float angleDeg,
                                 uint32_t color, float lineWidth) {
    if (radius <= 1.0f) return;
    const int n = std::clamp(points, 3, 24);
    const float rot = angleDeg * 0.01745329252f;
    const float step = 6.28318530718f / static_cast<float>(n);
    const float rVal = radius * 0.18f;

    for (int i = 0; i < n; ++i) {
        const float a = rot + static_cast<float>(i) * step;
        const float aPrev = a - step * 0.5f;
        const float aNext = a + step * 0.5f;
        const float tx = cx + std::cos(a) * radius;
        const float ty = cy + std::sin(a) * radius;
        const float vx0 = cx + std::cos(aPrev) * rVal;
        const float vy0 = cy + std::sin(aPrev) * rVal;
        const float vx1 = cx + std::cos(aNext) * rVal;
        const float vy1 = cy + std::sin(aNext) * rVal;

        drawLine(vx0, vy0, tx, ty, color, lineWidth);
        drawLine(tx, ty, vx1, vy1, color, lineWidth);
        drawLine(cx, cy, tx, ty, color, lineWidth * 0.8f);
    }
}

void CardCanvas::drawOrreryRays(float cx, float cy, float innerRadius, float outerRadius, int count,
                                float angleDeg, uint32_t color, float lineWidth) {
    if (outerRadius <= innerRadius || count <= 0) return;
    const int n = std::clamp(count, 1, 180);
    const float rot = angleDeg * 0.01745329252f;
    const float step = 6.28318530718f / static_cast<float>(n);
    for (int i = 0; i < n; ++i) {
        const float a = rot + static_cast<float>(i) * step;
        const float ca = std::cos(a), sa = std::sin(a);
        drawLine(cx + ca * innerRadius, cy + sa * innerRadius,
                 cx + ca * outerRadius, cy + sa * outerRadius, color, lineWidth);
    }
}

// =============================================================================
// Botanical & Historical Floral Primitives
// =============================================================================

namespace {

static void appendFlowerSvg(std::ostringstream& svg,
                            float cx, float cy, float radius, int petals,
                            const std::string& style,
                            const std::string& fillHex, const std::string& strokeHex,
                            const std::string& centerHex, float strokeWidth, float angleDeg) {
    const float r = std::max(1.5f, radius);
    const float sw = std::max(0.4f, strokeWidth);
    const float rotRad = angleDeg * 0.01745329252f;
    const float kTwoPi = 6.28318530718f;

    if (style == "daisy") {
        const int n = std::clamp(petals, 6, 24);
        const float step = kTwoPi / static_cast<float>(n);
        const float innerR = r * 0.24f;
        const float petalHalfW = std::min(r * 0.165f, r * std::sin(step * 0.44f));

        for (int i = 0; i < n; ++i) {
            const float a = rotRad + static_cast<float>(i) * step;
            const float ca = std::cos(a), sa = std::sin(a);
            const float nx = -sa, ny = ca;

            const float bx = cx + ca * innerR;
            const float by = cy + sa * innerR;
            const float tx = cx + ca * r;
            const float ty = cy + sa * r;
            const float midR = innerR + (r - innerR) * 0.62f;
            const float mx = cx + ca * midR;
            const float my = cy + sa * midR;

            const float c1x = mx + nx * petalHalfW;
            const float c1y = my + ny * petalHalfW;
            const float c2x = mx - nx * petalHalfW;
            const float c2y = my - ny * petalHalfW;

            svg << "<path d='M " << bx << " " << by
                << " Q " << c1x << " " << c1y << " " << tx << " " << ty
                << " Q " << c2x << " " << c2y << " " << bx << " " << by
                << " Z' fill='" << fillHex << "' stroke='" << strokeHex
                << "' stroke-width='" << sw << "' stroke-linejoin='round'/>";

            // Delicate center ray vein for engraved botanical look
            const float vx0 = cx + ca * (innerR + (r - innerR) * 0.18f);
            const float vy0 = cy + sa * (innerR + (r - innerR) * 0.18f);
            const float vx1 = cx + ca * (r * 0.72f);
            const float vy1 = cy + sa * (r * 0.72f);
            svg << "<line x1='" << vx0 << "' y1='" << vy0 << "' x2='" << vx1 << "' y2='" << vy1
                << "' stroke='" << strokeHex << "' stroke-width='" << std::max(0.45f, sw * 0.55f)
                << "' stroke-linecap='round' opacity='0.75'/>";
        }
        // Center disc with concentric ring & stipple dot
        svg << "<circle cx='" << cx << "' cy='" << cy << "' r='" << (r * 0.25f)
            << "' fill='" << centerHex << "' stroke='" << strokeHex << "' stroke-width='" << sw << "'/>";
        svg << "<circle cx='" << cx << "' cy='" << cy << "' r='" << (r * 0.13f)
            << "' fill='" << fillHex << "'/>";
        svg << "<circle cx='" << cx << "' cy='" << cy << "' r='" << (r * 0.06f)
            << "' fill='" << centerHex << "'/>";
    } else if (style == "palmette" || style == "fan") {
        // Symmetrical upward-fanning lotus / carnation palmette (William Morris / Arts & Crafts style)
        const int n = std::clamp(petals, 3, 9);
        const float spread = 1.95f; // ~112 degrees total fan
        const float startA = rotRad - spread * 0.5f;
        const float step = (n > 1) ? (spread / static_cast<float>(n - 1)) : 0.0f;

        // Draw outer lobes first, central lobe last for crisp overlap
        for (int i = 0; i < n; ++i) {
            const float t = (n > 1) ? (static_cast<float>(i) / static_cast<float>(n - 1)) : 0.5f;
            const float centerFactor = 1.0f - std::abs(t * 2.0f - 1.0f);
            const float a = startA + static_cast<float>(i) * step;
            const float ca = std::cos(a), sa = std::sin(a);
            const float nx = -sa, ny = ca;
            const float len = r * (0.72f + 0.32f * centerFactor);
            const float hw = r * (0.16f + 0.05f * centerFactor);

            const float tx = cx + ca * len;
            const float ty = cy + sa * len;
            const float mx = cx + ca * (len * 0.68f);
            const float my = cy + sa * (len * 0.68f);

            svg << "<path d='M " << cx << " " << cy
                << " Q " << (mx + nx * hw) << " " << (my + ny * hw) << " " << tx << " " << ty
                << " Q " << (mx - nx * hw) << " " << (my - ny * hw) << " " << cx << " " << cy
                << " Z' fill='" << fillHex << "' stroke='" << strokeHex
                << "' stroke-width='" << sw << "' stroke-linejoin='round'/>";

            const float vx = cx + ca * (len * 0.66f);
            const float vy = cy + sa * (len * 0.66f);
            svg << "<line x1='" << (cx + ca * r * 0.16f) << "' y1='" << (cy + sa * r * 0.16f)
                << "' x2='" << vx << "' y2='" << vy
                << "' stroke='" << strokeHex << "' stroke-width='" << std::max(0.45f, sw * 0.55f)
                << "' stroke-linecap='round' opacity='0.8'/>";
        }
        // Calyx / base sepal
        const float ca = std::cos(rotRad), sa = std::sin(rotRad);
        const float nx = -sa, ny = ca;
        svg << "<path d='M " << (cx - nx * r * 0.22f) << " " << (cy - ny * r * 0.22f)
            << " Q " << (cx + ca * r * 0.28f) << " " << (cy + sa * r * 0.28f) << " "
            << (cx + nx * r * 0.22f) << " " << (cy + ny * r * 0.22f)
            << " Q " << (cx - ca * r * 0.14f) << " " << (cy - sa * r * 0.14f) << " "
            << (cx - nx * r * 0.22f) << " " << (cy - ny * r * 0.22f)
            << " Z' fill='" << centerHex << "' stroke='" << strokeHex << "' stroke-width='" << sw << "'/>";
    } else if (style == "tulip" || style == "bell") {
        // Side-profile botanical tulip / bell blossom pointing along angleDeg
        const float ca = std::cos(rotRad), sa = std::sin(rotRad);
        const float nx = -sa, ny = ca;
        auto pt = [&](float along, float across) -> std::pair<float, float> {
            return {cx + ca * along + nx * across, cy + sa * along + ny * across};
        };

        // Central petal
        auto b0 = pt(-r * 0.25f, 0.0f);
        auto tip = pt(r * 1.0f, 0.0f);
        auto cl = pt(r * 0.55f, r * 0.36f);
        auto cr = pt(r * 0.55f, -r * 0.36f);
        svg << "<path d='M " << b0.first << " " << b0.second
            << " Q " << cl.first << " " << cl.second << " " << tip.first << " " << tip.second
            << " Q " << cr.first << " " << cr.second << " " << b0.first << " " << b0.second
            << " Z' fill='" << centerHex << "' stroke='" << strokeHex << "' stroke-width='" << sw << "'/>";

        // Flared left & right outer petals
        for (int side = -1; side <= 1; side += 2) {
            const float s = static_cast<float>(side);
            auto pTip = pt(r * 0.88f, s * r * 0.62f);
            auto pOut = pt(r * 0.18f, s * r * 0.64f);
            auto pIn  = pt(r * 0.58f, s * r * 0.18f);
            svg << "<path d='M " << b0.first << " " << b0.second
                << " Q " << pOut.first << " " << pOut.second << " " << pTip.first << " " << pTip.second
                << " Q " << pIn.first << " " << pIn.second << " " << b0.first << " " << b0.second
                << " Z' fill='" << fillHex << "' stroke='" << strokeHex
                << "' stroke-width='" << sw << "' stroke-linejoin='round'/>";
        }
        // Small calyx cup at base
        svg << "<circle cx='" << b0.first << "' cy='" << b0.second << "' r='" << (r * 0.16f)
            << "' fill='" << centerHex << "' stroke='" << strokeHex << "' stroke-width='" << sw << "'/>";
    } else if (style == "wheel") {
        // Dense 12-16 petal Arts & Crafts radial medallion (William Morris central wheel)
        const int n = std::clamp(petals, 8, 24);
        const float step = kTwoPi / static_cast<float>(n);
        // Outer halo ring
        svg << "<circle cx='" << cx << "' cy='" << cy << "' r='" << r
            << "' fill='" << strokeHex << "'/>";
        svg << "<circle cx='" << cx << "' cy='" << cy << "' r='" << (r * 0.92f)
            << "' fill='" << fillHex << "' stroke='" << strokeHex << "' stroke-width='" << sw << "'/>";

        const float innerR = r * 0.28f;
        const float outerR = r * 0.86f;
        const float halfW = std::min(r * 0.14f, r * std::sin(step * 0.42f));
        for (int i = 0; i < n; ++i) {
            const float a = rotRad + static_cast<float>(i) * step;
            const float ca = std::cos(a), sa = std::sin(a);
            const float nx = -sa, ny = ca;
            const float bx = cx + ca * innerR;
            const float by = cy + sa * innerR;
            const float tx = cx + ca * outerR;
            const float ty = cy + sa * outerR;
            const float mx = cx + ca * (innerR + (outerR - innerR) * 0.65f);
            const float my = cy + sa * (innerR + (outerR - innerR) * 0.65f);

            svg << "<path d='M " << bx << " " << by
                << " Q " << (mx + nx * halfW) << " " << (my + ny * halfW) << " " << tx << " " << ty
                << " Q " << (mx - nx * halfW) << " " << (my - ny * halfW) << " " << bx << " " << by
                << " Z' fill='" << centerHex << "' stroke='" << strokeHex
                << "' stroke-width='" << std::max(0.5f, sw * 0.85f) << "'/>";
            // Tiny stamen dot near outer tip
            svg << "<circle cx='" << (cx + ca * (outerR * 0.84f)) << "' cy='" << (cy + sa * (outerR * 0.84f))
                << "' r='" << std::max(0.8f, r * 0.032f) << "' fill='" << fillHex << "'/>";
        }
        svg << "<circle cx='" << cx << "' cy='" << cy << "' r='" << (r * 0.29f)
            << "' fill='" << fillHex << "' stroke='" << strokeHex << "' stroke-width='" << sw << "'/>";
        svg << "<circle cx='" << cx << "' cy='" << cy << "' r='" << (r * 0.14f)
            << "' fill='" << centerHex << "' stroke='" << strokeHex << "' stroke-width='" << std::max(0.5f, sw * 0.7f) << "'/>";
    } else {
        // Default: "rosette" (Classic 5/6/8-petal scalloped Tudor / Morris blossom)
        const int n = std::clamp(petals, 4, 12);
        const float step = kTwoPi / static_cast<float>(n);
        const float lobeR = r * 0.38f;
        const float lobeDist = r * 0.56f;

        // Outer scalloped petal silhouette as a single clean closed Bezier path
        svg << "<path d='";
        for (int i = 0; i < n; ++i) {
            const float a0 = rotRad + (static_cast<float>(i) - 0.5f) * step;
            const float aMid = rotRad + static_cast<float>(i) * step;
            const float a1 = rotRad + (static_cast<float>(i) + 0.5f) * step;

            const float vx0 = cx + std::cos(a0) * (r * 0.54f);
            const float vy0 = cy + std::sin(a0) * (r * 0.54f);
            const float c1x = cx + std::cos(aMid - step * 0.28f) * (r * 1.06f);
            const float c1y = cy + std::sin(aMid - step * 0.28f) * (r * 1.06f);
            const float c2x = cx + std::cos(aMid + step * 0.28f) * (r * 1.06f);
            const float c2y = cy + std::sin(aMid + step * 0.28f) * (r * 1.06f);
            const float vx1 = cx + std::cos(a1) * (r * 0.54f);
            const float vy1 = cy + std::sin(a1) * (r * 0.54f);

            if (i == 0) svg << "M " << vx0 << " " << vy0;
            svg << " C " << c1x << " " << c1y << " " << c2x << " " << c2y << " " << vx1 << " " << vy1;
        }
        svg << " Z' fill='" << fillHex << "' stroke='" << strokeHex
            << "' stroke-width='" << sw << "' stroke-linejoin='round'/>";

        // Subtle petal crease lines + inner stamen dots
        for (int i = 0; i < n; ++i) {
            const float a = rotRad + static_cast<float>(i) * step;
            const float ca = std::cos(a), sa = std::sin(a);
            const float px = cx + ca * lobeDist;
            const float py = cy + sa * lobeDist;
            svg << "<circle cx='" << px << "' cy='" << py << "' r='" << std::max(0.7f, lobeR * 0.16f)
                << "' fill='" << strokeHex << "' opacity='0.65'/>";
        }
        // Contrasting center eye
        svg << "<circle cx='" << cx << "' cy='" << cy << "' r='" << (r * 0.30f)
            << "' fill='" << centerHex << "' stroke='" << strokeHex << "' stroke-width='" << std::max(0.5f, sw * 0.85f) << "'/>";
        svg << "<circle cx='" << cx << "' cy='" << cy << "' r='" << (r * 0.13f)
            << "' fill='" << fillHex << "'/>";
    }
}

static void appendLeafSvg(std::ostringstream& svg,
                          float x, float y, float length, float width, float angleDeg,
                          const std::string& style,
                          const std::string& fillHex, const std::string& strokeHex,
                          const std::string& veinHex, float strokeWidth) {
    const float len = std::max(2.0f, length);
    const float hw = std::max(1.0f, width * 0.5f);
    const float sw = std::max(0.4f, strokeWidth);
    const float rad = angleDeg * 0.01745329252f;
    const float ca = std::cos(rad), sa = std::sin(rad);
    const float nx = -sa, ny = ca;

    auto pt = [&](float along, float across) -> std::pair<float, float> {
        return {x + ca * along + nx * across, y + sa * along + ny * across};
    };

    if (style == "serrated" || style == "morris") {
        // Arts & Crafts notched 3-lobe botanical leaf
        auto tip = pt(len, 0.0f);
        auto l1  = pt(len * 0.34f,  hw * 0.92f);
        auto n1  = pt(len * 0.44f,  hw * 0.52f);
        auto l2  = pt(len * 0.68f,  hw * 0.98f);
        auto n2  = pt(len * 0.74f,  hw * 0.45f);
        auto r2  = pt(len * 0.68f, -hw * 0.98f);
        auto rn2 = pt(len * 0.74f, -hw * 0.45f);
        auto r1  = pt(len * 0.34f, -hw * 0.92f);
        auto rn1 = pt(len * 0.44f, -hw * 0.52f);

        svg << "<path d='M " << x << " " << y
            << " Q " << pt(len * 0.16f, hw * 0.85f).first << " " << pt(len * 0.16f, hw * 0.85f).second << " " << l1.first << " " << l1.second
            << " L " << n1.first << " " << n1.second
            << " Q " << pt(len * 0.55f, hw * 1.05f).first << " " << pt(len * 0.55f, hw * 1.05f).second << " " << l2.first << " " << l2.second
            << " L " << n2.first << " " << n2.second
            << " Q " << pt(len * 0.88f, hw * 0.40f).first << " " << pt(len * 0.88f, hw * 0.40f).second << " " << tip.first << " " << tip.second
            << " Q " << pt(len * 0.88f, -hw * 0.40f).first << " " << pt(len * 0.88f, -hw * 0.40f).second << " " << rn2.first << " " << rn2.second
            << " L " << r2.first << " " << r2.second
            << " Q " << pt(len * 0.55f, -hw * 1.05f).first << " " << pt(len * 0.55f, -hw * 1.05f).second << " " << rn1.first << " " << rn1.second
            << " L " << r1.first << " " << r1.second
            << " Q " << pt(len * 0.16f, -hw * 0.85f).first << " " << pt(len * 0.16f, -hw * 0.85f).second << " " << x << " " << y
            << " Z' fill='" << fillHex << "' stroke='" << strokeHex
            << "' stroke-width='" << sw << "' stroke-linejoin='round'/>";
    } else if (style == "curved") {
        // Sweeping arched leaf curling gracefully to one side
        auto tip = pt(len * 0.96f, hw * 0.55f);
        auto c1  = pt(len * 0.35f, hw * 1.25f);
        auto c2  = pt(len * 0.72f, hw * 1.10f);
        auto c3  = pt(len * 0.62f, -hw * 0.35f);
        auto c4  = pt(len * 0.25f, -hw * 0.45f);
        svg << "<path d='M " << x << " " << y
            << " C " << c1.first << " " << c1.second << " " << c2.first << " " << c2.second << " " << tip.first << " " << tip.second
            << " C " << c3.first << " " << c3.second << " " << c4.first << " " << c4.second << " " << x << " " << y
            << " Z' fill='" << fillHex << "' stroke='" << strokeHex
            << "' stroke-width='" << sw << "' stroke-linejoin='round'/>";
        auto vm = pt(len * 0.48f, hw * 0.38f);
        auto ve = pt(len * 0.80f, hw * 0.42f);
        svg << "<path d='M " << x << " " << y << " Q " << vm.first << " " << vm.second << " " << ve.first << " " << ve.second
            << "' fill='none' stroke='" << veinHex << "' stroke-width='" << std::max(0.5f, sw * 0.65f)
            << "' stroke-linecap='round'/>";
        return;
    } else if (style == "teardrop") {
        auto tip = pt(len, 0.0f);
        auto cl1 = pt(len * 0.25f, hw * 1.10f);
        auto cl2 = pt(len * 0.75f, hw * 0.85f);
        auto cr1 = pt(len * 0.75f, -hw * 0.85f);
        auto cr2 = pt(len * 0.25f, -hw * 1.10f);
        svg << "<path d='M " << x << " " << y
            << " C " << cl1.first << " " << cl1.second << " " << cl2.first << " " << cl2.second << " " << tip.first << " " << tip.second
            << " C " << cr1.first << " " << cr1.second << " " << cr2.first << " " << cr2.second << " " << x << " " << y
            << " Z' fill='" << fillHex << "' stroke='" << strokeHex
            << "' stroke-width='" << sw << "' stroke-linejoin='round'/>";
    } else {
        // Default: "lance" (classic pointed olive/daisy leaf)
        auto tip = pt(len, 0.0f);
        auto cl  = pt(len * 0.46f, hw);
        auto cr  = pt(len * 0.46f, -hw);
        svg << "<path d='M " << x << " " << y
            << " Q " << cl.first << " " << cl.second << " " << tip.first << " " << tip.second
            << " Q " << cr.first << " " << cr.second << " " << x << " " << y
            << " Z' fill='" << fillHex << "' stroke='" << strokeHex
            << "' stroke-width='" << sw << "' stroke-linejoin='round'/>";
    }

    // Crisp central midrib vein
    auto ve = pt(len * 0.78f, 0.0f);
    svg << "<line x1='" << x << "' y1='" << y << "' x2='" << ve.first << "' y2='" << ve.second
        << "' stroke='" << veinHex << "' stroke-width='" << std::max(0.5f, sw * 0.65f)
        << "' stroke-linecap='round' opacity='0.85'/>";
}

} // namespace

void CardCanvas::drawFlower(float cx, float cy, float radius, int petals,
                            const std::string& style,
                            uint32_t fillColor, uint32_t strokeColor,
                            uint32_t centerColor, float strokeWidth, float angleDeg) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, cx, cy, radius, petals, style, fillColor, strokeColor, centerColor, strokeWidth, angleDeg]() {
            drawFlower(cx, cy, radius, petals, style, fillColor, strokeColor, centerColor, strokeWidth, angleDeg);
        });
    }
    if (radius <= 0.5f) return;

    const std::string fillHex = formatColorHex(fillColor);
    const std::string strokeHex = strokeColor ? formatColorHex(strokeColor) : fillHex;
    const std::string centerHex = centerColor ? formatColorHex(centerColor) : strokeHex;

    std::ostringstream svg;
    svg << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
        << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    svg << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
        << " " << state_.tx << " " << state_.ty << ")'>";
    appendFlowerSvg(svg, cx, cy, radius, petals, style, fillHex, strokeHex, centerHex, strokeWidth, angleDeg);
    svg << "</g></svg>";
    rasterizeVectorFragment(svg.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
}

void CardCanvas::drawLeaf(float x, float y, float length, float width, float angleDeg,
                          const std::string& style,
                          uint32_t fillColor, uint32_t strokeColor,
                          uint32_t veinColor, float strokeWidth) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, x, y, length, width, angleDeg, style, fillColor, strokeColor, veinColor, strokeWidth]() {
            drawLeaf(x, y, length, width, angleDeg, style, fillColor, strokeColor, veinColor, strokeWidth);
        });
    }
    if (length <= 1.0f || width <= 0.5f) return;

    const std::string fillHex = formatColorHex(fillColor);
    const std::string strokeHex = strokeColor ? formatColorHex(strokeColor) : fillHex;
    const std::string veinHex = veinColor ? formatColorHex(veinColor) : strokeHex;

    std::ostringstream svg;
    svg << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
        << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    svg << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
        << " " << state_.tx << " " << state_.ty << ")'>";
    appendLeafSvg(svg, x, y, length, width, angleDeg, style, fillHex, strokeHex, veinHex, strokeWidth);
    svg << "</g></svg>";
    rasterizeVectorFragment(svg.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
}

void CardCanvas::drawVine(float x0, float y0, float cx1, float cy1, float cx2, float cy2, float x1, float y1,
                          float width, float taper,
                          uint32_t stemColor, uint32_t strokeColor,
                          int leafCount, float leafLength, float leafWidth,
                          const std::string& leafStyle, uint32_t leafColor,
                          const std::string& leafSide, float strokeWidth) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, x0, y0, cx1, cy1, cx2, cy2, x1, y1, width, taper,
                                  stemColor, strokeColor, leafCount, leafLength, leafWidth,
                                  leafStyle, leafColor, leafSide, strokeWidth]() {
            drawVine(x0, y0, cx1, cy1, cx2, cy2, x1, y1, width, taper,
                     stemColor, strokeColor, leafCount, leafLength, leafWidth,
                     leafStyle, leafColor, leafSide, strokeWidth);
        });
    }

    auto evalBezier = [&](float t) -> std::pair<float, float> {
        const float u = 1.0f - t;
        const float u2 = u * u, u3 = u2 * u;
        const float t2 = t * t, t3 = t2 * t;
        return {
            u3 * x0 + 3.0f * u2 * t * cx1 + 3.0f * u * t2 * cx2 + t3 * x1,
            u3 * y0 + 3.0f * u2 * t * cy1 + 3.0f * u * t2 * cy2 + t3 * y1
        };
    };
    auto evalTangent = [&](float t) -> std::pair<float, float> {
        const float u = 1.0f - t;
        const float tx = 3.0f * u * u * (cx1 - x0) + 6.0f * u * t * (cx2 - cx1) + 3.0f * t * t * (x1 - cx2);
        const float ty = 3.0f * u * u * (cy1 - y0) + 6.0f * u * t * (cy2 - cy1) + 3.0f * t * t * (y1 - cy2);
        const float len = std::hypot(tx, ty);
        if (len < 1e-4f) return {1.0f, 0.0f};
        return {tx / len, ty / len};
    };

    const std::string stemHex = formatColorHex(stemColor);
    const std::string strokeHex = strokeColor ? formatColorHex(strokeColor) : stemHex;
    const std::string leafHex = leafColor ? formatColorHex(leafColor) : stemHex;
    const float sw = std::max(0.4f, strokeWidth);

    std::ostringstream svg;
    svg << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
        << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    svg << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
        << " " << state_.tx << " " << state_.ty << ")'>";

    // 1. Spawn tangent-aligned leaves along the vine (drawn underneath stem for clean overlap)
    const int nLeaves = std::clamp(leafCount, 0, 24);
    if (nLeaves > 0 && leafLength > 1.0f && leafWidth > 0.5f) {
        for (int i = 0; i < nLeaves; ++i) {
            const float t = (static_cast<float>(i) + 0.75f) / (static_cast<float>(nLeaves) + 0.5f);
            auto pos = evalBezier(t);
            auto tan = evalTangent(t);
            const float baseAngle = std::atan2(tan.second, tan.first) * 57.2957795f;
            const float scaleT = 1.0f - 0.35f * t;
            const float lLen = leafLength * scaleT;
            const float lWid = leafWidth * scaleT;

            const bool drawLeft = (leafSide == "both" || leafSide == "left" || (leafSide == "alternating" && (i % 2 == 0)));
            const bool drawRight = (leafSide == "both" || leafSide == "right" || (leafSide == "alternating" && (i % 2 == 1)));

            if (drawLeft) {
                appendLeafSvg(svg, pos.first, pos.second, lLen, lWid, baseAngle - 46.0f,
                              leafStyle, leafHex, strokeHex, strokeHex, sw);
            }
            if (drawRight) {
                appendLeafSvg(svg, pos.first, pos.second, lLen, lWid, baseAngle + 46.0f,
                              leafStyle, leafHex, strokeHex, strokeHex, sw);
            }
        }
    }

    // 2. Draw smooth tapered cubic Bezier vine ribbon
    const int segs = 28;
    const float wBase = std::max(0.8f, width) * 0.5f;
    const float taperClamped = std::clamp(taper, 0.0f, 0.92f);
    std::vector<std::pair<float, float>> leftPts, rightPts;
    leftPts.reserve(segs + 1);
    rightPts.reserve(segs + 1);

    for (int i = 0; i <= segs; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(segs);
        auto p = evalBezier(t);
        auto tan = evalTangent(t);
        const float nx = -tan.second;
        const float ny = tan.first;
        const float hw = wBase * (1.0f - taperClamped * t);
        leftPts.push_back({p.first + nx * hw, p.second + ny * hw});
        rightPts.push_back({p.first - nx * hw, p.second - ny * hw});
    }

    svg << "<path d='M " << leftPts[0].first << " " << leftPts[0].second;
    for (int i = 1; i <= segs; ++i) {
        svg << " L " << leftPts[i].first << " " << leftPts[i].second;
    }
    for (int i = segs; i >= 0; --i) {
        svg << " L " << rightPts[i].first << " " << rightPts[i].second;
    }
    svg << " Z' fill='" << stemHex << "' stroke='" << strokeHex
        << "' stroke-width='" << std::max(0.5f, sw * 0.8f) << "' stroke-linejoin='round'/>";

    svg << "</g></svg>";
    rasterizeVectorFragment(svg.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
}

void CardCanvas::drawWaveBorder(float x, float y, float w, float h,
                                float amplitude, float wavelength, float bandWidth,
                                uint32_t fillColor, uint32_t strokeColor,
                                uint32_t bgColor, float strokeWidth,
                                const std::string& style) {
    if (w <= 4.0f || h <= 4.0f) return;

    const float amp = std::max(1.0f, amplitude);
    const float wl = std::max(8.0f, wavelength);
    const float bw = std::max(1.5f, bandWidth);
    const float sw = std::max(0.5f, strokeWidth);
    const std::string fillHex = formatColorHex(fillColor);
    const std::string strokeHex = strokeColor ? formatColorHex(strokeColor) : fillHex;

    std::ostringstream svg;
    svg << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
        << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    svg << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
        << " " << state_.tx << " " << state_.ty << ")'>";

    // Optional shaded/tinted background strip behind the wave
    if (bgColor != 0) {
        const std::string bgHex = formatColorHex(bgColor);
        const float stripW = amp * 2.0f + bw + sw * 2.0f;
        svg << "<rect x='" << x << "' y='" << y << "' width='" << w << "' height='" << h
            << "' fill='none' stroke='" << bgHex << "' stroke-width='" << stripW << "'/>";
    }

    auto emitEdgeWave = [&](float x0, float y0, float x1, float y1, float nx, float ny, float phaseOffset) {
        const float edgeLen = std::hypot(x1 - x0, y1 - y0);
        if (edgeLen < 4.0f) return;
        const int cycles = std::max(1, static_cast<int>(std::round(edgeLen / wl)));
        const int steps = cycles * 16;

        std::ostringstream d;
        for (int i = 0; i <= steps; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(steps);
            const float px = x0 + (x1 - x0) * t;
            const float py = y0 + (y1 - y0) * t;
            const float waveArg = t * static_cast<float>(cycles) * 6.28318530718f + phaseOffset;
            float offset = std::sin(waveArg) * amp;
            if (style == "scallop") {
                offset = std::abs(std::sin(waveArg * 0.5f)) * amp * 1.35f - amp * 0.45f;
            }
            const float wx = px + nx * offset;
            const float wy = py + ny * offset;
            if (i == 0) d << "M " << wx << " " << wy;
            else d << " L " << wx << " " << wy;
        }
        // Bold dark outer stroke + bright inner ribbon fill (classic woodcut undulating ribbon!)
        svg << "<path d='" << d.str() << "' fill='none' stroke='" << strokeHex
            << "' stroke-width='" << (bw + sw * 2.0f) << "' stroke-linecap='round' stroke-linejoin='round'/>";
        svg << "<path d='" << d.str() << "' fill='none' stroke='" << fillHex
            << "' stroke-width='" << bw << "' stroke-linecap='round' stroke-linejoin='round'/>";
    };

    // 4 edges: top, right, bottom, left
    emitEdgeWave(x,     y,     x + w, y,      0.0f, -1.0f, 0.0f);
    emitEdgeWave(x + w, y,     x + w, y + h,  1.0f,  0.0f, 0.0f);
    emitEdgeWave(x + w, y + h, x,     y + h,  0.0f,  1.0f, 0.0f);
    emitEdgeWave(x,     y + h, x,     y,     -1.0f,  0.0f, 0.0f);

    if (style == "lace") {
        // Interlocking counter-phase braided wave
        emitEdgeWave(x,     y,     x + w, y,      0.0f, -1.0f, 3.14159265f);
        emitEdgeWave(x + w, y,     x + w, y + h,  1.0f,  0.0f, 3.14159265f);
        emitEdgeWave(x + w, y + h, x,     y + h,  0.0f,  1.0f, 3.14159265f);
        emitEdgeWave(x,     y + h, x,     y,     -1.0f,  0.0f, 3.14159265f);
    }

    svg << "</g></svg>";
    rasterizeVectorFragment(svg.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
}

void CardCanvas::drawScallopedRing(float cx, float cy, float radius, int lobes, float amplitude,
                                   uint32_t fillColor, uint32_t strokeColor,
                                   float strokeWidth, const std::string& style) {
    if (symmetryActive_) {
        symmetryQueue_.push_back([this, cx, cy, radius, lobes, amplitude, fillColor, strokeColor, strokeWidth, style]() {
            drawScallopedRing(cx, cy, radius, lobes, amplitude, fillColor, strokeColor, strokeWidth, style);
        });
    }
    if (radius <= 2.0f) return;

    const int n = std::clamp(lobes, 6, 64);
    const float amp = std::max(0.5f, amplitude);
    const float sw = std::max(0.4f, strokeWidth);
    const std::string fillHex = fillColor ? formatColorHex(fillColor) : "none";
    const std::string strokeHex = strokeColor ? formatColorHex(strokeColor) : fillHex;
    const float step = 6.28318530718f / static_cast<float>(n);

    std::ostringstream svg;
    svg << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
        << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    svg << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
        << " " << state_.tx << " " << state_.ty << ")'>";

    svg << "<path d='";
    for (int i = 0; i < n; ++i) {
        const float a0 = static_cast<float>(i) * step;
        const float aMid = (static_cast<float>(i) + 0.5f) * step;
        const float a1 = static_cast<float>(i + 1) * step;

        const float rIn = radius - amp * 0.5f;
        const float rOut = radius + amp * 1.15f;
        const float x0 = cx + std::cos(a0) * rIn;
        const float y0 = cy + std::sin(a0) * rIn;
        const float x1 = cx + std::cos(a1) * rIn;
        const float y1 = cy + std::sin(a1) * rIn;

        if (i == 0) svg << "M " << x0 << " " << y0;
        if (style == "pointed") {
            const float px = cx + std::cos(aMid) * rOut;
            const float py = cy + std::sin(aMid) * rOut;
            svg << " L " << px << " " << py << " L " << x1 << " " << y1;
        } else {
            const float c1x = cx + std::cos(aMid - step * 0.25f) * rOut;
            const float c1y = cy + std::sin(aMid - step * 0.25f) * rOut;
            const float c2x = cx + std::cos(aMid + step * 0.25f) * rOut;
            const float c2y = cy + std::sin(aMid + step * 0.25f) * rOut;
            svg << " C " << c1x << " " << c1y << " " << c2x << " " << c2y << " " << x1 << " " << y1;
        }
    }
    svg << " Z' fill='" << fillHex << "' stroke='" << strokeHex
        << "' stroke-width='" << sw << "' stroke-linejoin='round'/>";

    if (style == "lace") {
        // Add tiny decorative eyelet dot inside each scallop lobe
        const float dotR = std::max(0.8f, amp * 0.26f);
        for (int i = 0; i < n; ++i) {
            const float aMid = (static_cast<float>(i) + 0.5f) * step;
            const float dx = cx + std::cos(aMid) * (radius + amp * 0.18f);
            const float dy = cy + std::sin(aMid) * (radius + amp * 0.18f);
            svg << "<circle cx='" << dx << "' cy='" << dy << "' r='" << dotR << "' fill='" << strokeHex << "'/>";
        }
    }

    svg << "</g></svg>";
    rasterizeVectorFragment(svg.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
}

void CardCanvas::repeatBorderMotif(float x, float y, float w, float h, float spacing,
                                   const std::string& motifStyle, float size,
                                   uint32_t fillColor, uint32_t strokeColor,
                                   uint32_t accentColor, float strokeWidth) {
    if (w <= 4.0f || h <= 4.0f || spacing <= 2.0f || size <= 1.0f) return;

    const int nx = std::max(2, static_cast<int>(std::round(w / spacing)));
    const int ny = std::max(2, static_cast<int>(std::round(h / spacing)));
    const float dx = w / static_cast<float>(nx);
    const float dy = h / static_cast<float>(ny);

    const std::string fillHex = formatColorHex(fillColor);
    const std::string strokeHex = strokeColor ? formatColorHex(strokeColor) : fillHex;
    const std::string accentHex = accentColor ? formatColorHex(accentColor) : fillHex;

    std::ostringstream svg;
    svg << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width_ << "' height='" << height_
        << "' viewBox='0 0 " << width_ << " " << height_ << "'>";
    svg << "<g transform='matrix(" << state_.a << " " << state_.b << " " << state_.c << " " << state_.d
        << " " << state_.tx << " " << state_.ty << ")'>";

    auto stampMotif = [&](float mx, float my, int idx, float outwardDeg, bool isCorner) {
        if (motifStyle == "rosette_fan") {
            if (isCorner || (idx % 2 == 0)) {
                appendFlowerSvg(svg, mx, my, size, 6, "rosette", accentHex, strokeHex, strokeHex, strokeWidth, 0.0f);
            } else {
                appendFlowerSvg(svg, mx, my, size * 1.05f, 5, "palmette", fillHex, strokeHex, accentHex, strokeWidth, outwardDeg);
            }
        } else if (motifStyle == "daisy") {
            appendFlowerSvg(svg, mx, my, size, 10, "daisy", fillHex, strokeHex, accentHex, strokeWidth, outwardDeg);
        } else if (motifStyle == "leaf_chain") {
            if (isCorner) {
                appendFlowerSvg(svg, mx, my, size * 0.95f, 6, "rosette", fillHex, strokeHex, accentHex, strokeWidth, 0.0f);
            } else {
                appendLeafSvg(svg, mx, my, size * 1.45f, size * 0.72f, outwardDeg + 90.0f,
                              "lance", accentHex, strokeHex, strokeHex, strokeWidth);
            }
        } else {
            // Default: "rosette"
            appendFlowerSvg(svg, mx, my, size, 6, "rosette", fillHex, strokeHex, accentHex, strokeWidth, 0.0f);
        }
    };

    // Top & bottom edges (including corners)
    for (int i = 0; i <= nx; ++i) {
        const float mx = x + static_cast<float>(i) * dx;
        const bool corner = (i == 0 || i == nx);
        stampMotif(mx, y,     i, -90.0f, corner);
        stampMotif(mx, y + h, i,  90.0f, corner);
    }
    // Left & right interior edges
    for (int j = 1; j < ny; ++j) {
        const float my = y + static_cast<float>(j) * dy;
        stampMotif(x,     my, j, 180.0f, false);
        stampMotif(x + w, my, j,   0.0f, false);
    }

    svg << "</g></svg>";
    rasterizeVectorFragment(svg.str(), 0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_));
}

} // namespace solengine

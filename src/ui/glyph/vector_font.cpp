#include "eatsbits/ui/glyph/vector_font.hpp"
#include "eatsbits/ui/glyph/terminus_aa_font.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace eatsbits::ui::glyph {

namespace {

constexpr uint32_t kTerminusAtlasVersion = 0x54455234u; // "TER4" (Tier-1 UTF-8 tri-strike)
constexpr float kFontTextureSize = 1024.0f;

inline uint32_t nextUtf8Codepoint(std::string_view text, size_t& i) noexcept {
    const unsigned char b0 = static_cast<unsigned char>(text[i++]);
    if (b0 < 0x80u) return b0;
    if ((b0 & 0xE0u) == 0xC0u && i < text.size()) {
        const unsigned char b1 = static_cast<unsigned char>(text[i]);
        if ((b1 & 0xC0u) == 0x80u) {
            ++i;
            return ((static_cast<uint32_t>(b0 & 0x1Fu) << 6) |
                     static_cast<uint32_t>(b1 & 0x3Fu));
        }
    } else if ((b0 & 0xF0u) == 0xE0u && i + 1 < text.size()) {
        const unsigned char b1 = static_cast<unsigned char>(text[i]);
        const unsigned char b2 = static_cast<unsigned char>(text[i + 1]);
        if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u) {
            i += 2;
            return ((static_cast<uint32_t>(b0 & 0x0Fu) << 12) |
                    (static_cast<uint32_t>(b1 & 0x3Fu) << 6) |
                     static_cast<uint32_t>(b2 & 0x3Fu));
        }
    } else if ((b0 & 0xF8u) == 0xF0u && i + 2 < text.size()) {
        const unsigned char b1 = static_cast<unsigned char>(text[i]);
        const unsigned char b2 = static_cast<unsigned char>(text[i + 1]);
        const unsigned char b3 = static_cast<unsigned char>(text[i + 2]);
        if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u && (b3 & 0xC0u) == 0x80u) {
            i += 3;
            return ((static_cast<uint32_t>(b0 & 0x07u) << 18) |
                    (static_cast<uint32_t>(b1 & 0x3Fu) << 12) |
                    (static_cast<uint32_t>(b2 & 0x3Fu) << 6) |
                     static_cast<uint32_t>(b3 & 0x3Fu));
        }
    }
    return 0x3Fu; // '?' replacement for malformed UTF-8
}

inline int lookupTerminusGlyphIndex(uint32_t cp) noexcept {
    if (cp >= static_cast<uint32_t>(kTerminusFirstChar) &&
        cp <= static_cast<uint32_t>(kTerminusLastChar)) {
        return static_cast<int>(cp) - kTerminusFirstChar;
    }
    if (cp > 0xFFFFu) return -1;
    const uint16_t target = static_cast<uint16_t>(cp);
    const uint16_t* begin = kTerminusExtCodepoints;
    const uint16_t* end = begin + kTerminusExtCount;
    const uint16_t* it = std::lower_bound(begin, end, target);
    if (it != end && *it == target) {
        return kTerminusAsciiCount + static_cast<int>(it - begin);
    }
    return -1;
}

void unpack4BitInto(uint8_t* dstBuf, int dstStride, int dstY,
                    int srcW, int srcH, const uint8_t* packed4Bit) {
    for (int row = 0; row < srcH; ++row) {
        uint8_t* dstRow = dstBuf + static_cast<size_t>((dstY + row) * dstStride);
        const int srcPixelBase = row * srcW;
        for (int col = 0; col < srcW; col += 2) {
            const uint8_t packed = packed4Bit[(srcPixelBase + col) / 2];
            dstRow[col + 0] = static_cast<uint8_t>((packed & 0x0Fu) * 17u);
            dstRow[col + 1] = static_cast<uint8_t>((packed >> 4) * 17u);
        }
    }
}

void ensureTerminusAtlasUploaded(BatchRenderer2D& r) {
    if (r.getFontAtlasVersion() == kTerminusAtlasVersion) return;

    // WebGPU requires bytesPerRow to be a multiple of 256 for multi-row texture writes,
    // and updateFontTexture expects (x, y) to index into both source and destination.
    // Pack 8x18 (y=0), 6x12 (y=kTerminusSmallAtlasY), and 16x32 (y=kTerminusLargeAtlasY)
    // into one 1024-stride upload at (0,0).
    constexpr int kUploadStride = 1024;
    constexpr int kUploadW = 1024;
    constexpr int kUploadH = kTerminusLargeAtlasY + kTerminusLargeAtlasH;
    std::vector<uint8_t> unpacked(static_cast<size_t>(kUploadStride * kUploadH), 0);

    unpack4BitInto(unpacked.data(), kUploadStride, kTerminusAtlasY,
                   kTerminusAtlasW, kTerminusAtlasH, kTerminusAtlas4Bit);
    unpack4BitInto(unpacked.data(), kUploadStride, kTerminusSmallAtlasY,
                   kTerminusSmallAtlasW, kTerminusSmallAtlasH, kTerminusSmallAtlas4Bit);
    unpack4BitInto(unpacked.data(), kUploadStride, kTerminusLargeAtlasY,
                   kTerminusLargeAtlasW, kTerminusLargeAtlasH, kTerminusLargeAtlas4Bit);

    r.updateFontAtlas(0, 0, kUploadW, kUploadH,
                      unpacked.data(), kUploadStride, kUploadH);
    r.setFontAtlasVersion(kTerminusAtlasVersion);
}

} // anonymous namespace

bool renderVectorFontGlyph(BatchRenderer2D& r, uint32_t cp,
                           float x, float y, float w, float h,
                           float red, float green, float blue, float alpha) {
    if (cp == 32u || cp == 0x00A0u) return true; // Space / NBSP

    const int idx = lookupTerminusGlyphIndex(cp);
    if (idx < 0) {
        return false;
    }

    ensureTerminusAtlasUploaded(r);

    float physScaleX = 1.0f;
    float physScaleY = 1.0f;
    r.getActivePixelScale(physScaleX, physScaleY);
    const float physH = h * physScaleY;
    const bool useSmallStrike = (physH <= 9.0f);
    const bool useLargeStrike = (physH >= 17.5f);

    float u0, v0, u1, v1, gh;
    if (useSmallStrike) {
        const int col = idx % kTerminusSmallCols;
        const int row = idx / kTerminusSmallCols;
        const float px0 = static_cast<float>(col * kTerminusSmallCellW + kTerminusSmallPad);
        const float py0 = static_cast<float>(kTerminusSmallAtlasY + row * kTerminusSmallCellH + kTerminusSmallPad);
        u0 = px0 / kFontTextureSize;
        v0 = py0 / kFontTextureSize;
        u1 = (px0 + static_cast<float>(kTerminusSmallGlyphW)) / kFontTextureSize;
        v1 = (py0 + static_cast<float>(kTerminusSmallGlyphH)) / kFontTextureSize;
        // Match optical cap height (8px cap out of 12px cell -> 8/12 * 1.20 = 0.80 * h)
        gh = h * (12.0f / 10.0f);
    } else if (useLargeStrike) {
        const int col = idx % kTerminusLargeCols;
        const int row = idx / kTerminusLargeCols;
        const float px0 = static_cast<float>(col * kTerminusLargeCellW + kTerminusLargePad);
        const float py0 = static_cast<float>(kTerminusLargeAtlasY + row * kTerminusLargeCellH + kTerminusLargePad);
        u0 = px0 / kFontTextureSize;
        v0 = py0 / kFontTextureSize;
        u1 = (px0 + static_cast<float>(kTerminusLargeGlyphW)) / kFontTextureSize;
        v1 = (py0 + static_cast<float>(kTerminusLargeGlyphH)) / kFontTextureSize;
        // Match optical cap height (20px cap out of 32px cell -> 20/32 * 32/25.45 = 0.786 * h)
        gh = h * (32.0f / 25.45f);
    } else {
        const int col = idx % kTerminusCols;
        const int row = idx / kTerminusCols;
        const float px0 = static_cast<float>(col * kTerminusCellW + kTerminusPad);
        const float py0 = static_cast<float>(kTerminusAtlasY + row * kTerminusCellH + kTerminusPad);
        u0 = px0 / kFontTextureSize;
        v0 = py0 / kFontTextureSize;
        u1 = (px0 + static_cast<float>(kTerminusGlyphW)) / kFontTextureSize;
        v1 = (py0 + static_cast<float>(kTerminusGlyphH)) / kFontTextureSize;
        // Match optical cap height of the previous vector cell (h * 11/16) using Terminus 8x18 metrics
        gh = h * (18.0f / 14.0f);
    }

    const float gw = w;
    const float oy = y - (gh - h) * 0.5f;

    // Snap glyph origin to physical render-target pixels (crucial in 360p / scaled scene modes)
    const float snapX = (physScaleX > 0.001f) ? (std::round(x * physScaleX) / physScaleX) : std::round(x);
    const float snapY = (physScaleY > 0.001f) ? (std::round(oy * physScaleY) / physScaleY) : std::round(oy);

    r.drawFontQuad(snapX, snapY, gw, gh, u0, v0, u1, v1, red, green, blue, alpha);
    return true;
}

void drawVectorText(BatchRenderer2D& r, float x, float y, float size,
                    std::string_view text,
                    float red, float green, float blue, float alpha) {
    if (text.empty() || alpha <= 0.0f) return;
    ensureTerminusAtlasUploaded(r);

    float curX = x;
    float curY = y;
    const float cellW = size * 0.588f;
    const float cellH = size;

    size_t i = 0;
    while (i < text.size()) {
        const uint32_t cp = nextUtf8Codepoint(text, i);
        if (cp == '\n') {
            curY += cellH * 1.25f;
            curX = x;
            continue;
        }
        if (cp == '\r') {
            curX = x;
            continue;
        }
        if (cp == '\t') {
            float col = (curX - x) / cellW;
            int nextCol = ((static_cast<int>(col) / 4) + 1) * 4;
            curX = x + static_cast<float>(nextCol) * cellW;
            continue;
        }
        if (!renderVectorFontGlyph(r, cp, curX, curY, cellW, cellH, red, green, blue, alpha) && cp >= 32u) {
            renderVectorFontGlyph(r, '?', curX, curY, cellW, cellH, red, green, blue, alpha);
        }
        curX += cellW;
    }
}

float getVectorTextWidth(float size, std::string_view text) noexcept {
    float cellW = size * 0.588f;
    float maxW = 0.0f;
    float curW = 0.0f;
    size_t i = 0;
    while (i < text.size()) {
        const uint32_t cp = nextUtf8Codepoint(text, i);
        if (cp == '\n') {
            if (curW > maxW) maxW = curW;
            curW = 0.0f;
            continue;
        }
        if (cp == '\r') continue;
        curW += cellW;
    }
    return std::max(maxW, curW);
}

} // namespace eatsbits::ui::glyph

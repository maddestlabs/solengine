#include "eatsbits/ui/glyph/vector_font.hpp"
#include "eatsbits/ui/glyph/terminus_aa_font.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace eatsbits::ui::glyph {

namespace {

constexpr uint32_t kTerminusAtlasVersion = 0x5445524Du; // "TERM"
constexpr float kFontTextureSize = 1024.0f;

void ensureTerminusAtlasUploaded(BatchRenderer2D& r) {
    if (r.getFontAtlasVersion() == kTerminusAtlasVersion) return;

    // WebGPU requires bytesPerRow to be a multiple of 256 for multi-row texture writes.
    // Pack the 160x120 8-bit unpacked alpha atlas into a 256-stride buffer and upload to (0,0).
    constexpr int kUploadStride = 256;
    std::vector<uint8_t> unpacked(static_cast<size_t>(kUploadStride * kTerminusAtlasH), 0);
    for (int row = 0; row < kTerminusAtlasH; ++row) {
        uint8_t* dstRow = unpacked.data() + static_cast<size_t>(row * kUploadStride);
        const int srcPixelBase = row * kTerminusAtlasW;
        for (int col = 0; col < kTerminusAtlasW; col += 2) {
            const uint8_t packed = kTerminusAtlas4Bit[(srcPixelBase + col) / 2];
            dstRow[col + 0] = static_cast<uint8_t>((packed & 0x0Fu) * 17u);
            dstRow[col + 1] = static_cast<uint8_t>((packed >> 4) * 17u);
        }
    }
    r.updateFontAtlas(0, 0, kTerminusAtlasW, kTerminusAtlasH,
                      unpacked.data(), kUploadStride, kTerminusAtlasH);
    r.setFontAtlasVersion(kTerminusAtlasVersion);
}

} // anonymous namespace

bool renderVectorFontGlyph(BatchRenderer2D& r, uint32_t cp,
                           float x, float y, float w, float h,
                           float red, float green, float blue, float alpha) {
    if (cp < static_cast<uint32_t>(kTerminusFirstChar) ||
        cp > static_cast<uint32_t>(kTerminusLastChar)) {
        return false;
    }
    if (cp == 32) return true; // Space

    ensureTerminusAtlasUploaded(r);

    const int idx = static_cast<int>(cp) - kTerminusFirstChar;
    const int col = idx % kTerminusCols;
    const int row = idx / kTerminusCols;
    const float px0 = static_cast<float>(col * kTerminusCellW + kTerminusPad);
    const float py0 = static_cast<float>(row * kTerminusCellH + kTerminusPad);
    const float u0 = px0 / kFontTextureSize;
    const float v0 = py0 / kFontTextureSize;
    const float u1 = (px0 + static_cast<float>(kTerminusGlyphW)) / kFontTextureSize;
    const float v1 = (py0 + static_cast<float>(kTerminusGlyphH)) / kFontTextureSize;

    // Match optical cap height of the previous vector cell (h * 11/16) using Terminus 8x18 metrics
    const float gh = h * (18.0f / 14.0f);
    const float gw = w;
    const float oy = y - (gh - h) * 0.5f;

    r.drawFontQuad(std::round(x), std::round(oy), gw, gh, u0, v0, u1, v1, red, green, blue, alpha);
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

    for (char c : text) {
        if (c == '\n') {
            curY += cellH * 1.25f;
            curX = x;
            continue;
        }
        if (c == '\r') {
            curX = x;
            continue;
        }
        if (c == '\t') {
            float col = (curX - x) / cellW;
            int nextCol = ((static_cast<int>(col) / 4) + 1) * 4;
            curX = x + static_cast<float>(nextCol) * cellW;
            continue;
        }
        renderVectorFontGlyph(r, static_cast<uint32_t>(static_cast<unsigned char>(c)),
                              curX, curY, cellW, cellH, red, green, blue, alpha);
        curX += cellW;
    }
}

float getVectorTextWidth(float size, std::string_view text) noexcept {
    float cellW = size * 0.588f;
    float maxW = 0.0f;
    float curW = 0.0f;
    for (char c : text) {
        if (c == '\n') {
            if (curW > maxW) maxW = curW;
            curW = 0.0f;
            continue;
        }
        curW += cellW;
    }
    return std::max(maxW, curW);
}

} // namespace eatsbits::ui::glyph

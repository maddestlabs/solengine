#pragma once

#include "solengine/card_texture_cache.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace eatsbits::ui { class BatchRenderer2D; }

namespace solengine {

enum class LowPolyStyle : uint8_t {
    Classic   = 0,
    Scoundrel = 1,
    Clockwork = 2,
    Mobile    = 3,
    Memory    = 4,
    War       = 5,
    Jumbo     = 6
};

enum class LowPolyBg : uint8_t {
    White = 0,
    Ivory = 1,
    Dark  = 2
};

struct LowPolyDeckOptions {
    LowPolyStyle style{LowPolyStyle::Classic};
    LowPolyBg bg{LowPolyBg::White};
    bool clearBottomRight{false};
    uint32_t seed{42};
};

/// Procedural 3D-projected, flat-shaded low-poly playing card generator.
/// Builds native VectorImage geometry directly in memory and rasterizes via VectorRasterizer
/// (zero SVG string formatting, zero XML parsing), with full-bleed square corners.
class LowPolyDeckGenerator {
public:
    using ProgressCallback = std::function<bool(float progress, const std::string& status)>;

    /// Rasterize all 52 faces + 2 jokers + card back directly into outBase via VectorRasterizer.
    static bool generateDeckTextures(
        const LowPolyDeckOptions& opts,
        int cardW,
        int cardH,
        std::array<CardTexture, CardTextureCache::kTotalTextures>& outBase,
        const ProgressCallback& onProgress = nullptr
    );

    /// Rasterize a single seed-randomized procedural low-poly card back directly into outTex.
    static bool generateCardBackTexture(
        const LowPolyDeckOptions& opts,
        int cardW,
        int cardH,
        CardTexture& outTex
    );

    /// Draw a faceted 3D low-poly RPG icon ("torch", "wild", "key", "lock", "curse",
    /// "hazard", "gem", "loot", "treasure", "gold", "coin", "stock", "cards") directly
    /// into BatchRenderer2D inside the square (x, y, size, size).
    static bool drawRpgIcon(
        eatsbits::ui::BatchRenderer2D& r,
        std::string_view iconName,
        float x,
        float y,
        float size,
        float alpha = 1.0f
    );
};

} // namespace solengine

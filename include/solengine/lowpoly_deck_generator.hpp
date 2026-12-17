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

    /// Rasterize a unified seed-driven SolPoly card back spanning all low-poly archetypes
    /// (Clockwork, Alabaster, Obsidian, Mobile, Jumbo, Scoundrel, Origami Sunburst, Twin Suits, Prism Chevron).
    static bool generateSeededCardBackTexture(
        uint32_t seed,
        int cardW,
        int cardH,
        CardTexture& outTex
    );

    /// Draw a faceted 3D low-poly RPG icon ("torch", "wild", "key", "lock", "curse",
    /// "hazard", "gem", "loot", "treasure", "gold", "coin", "stock", "cards") or any
    /// deck element directly into BatchRenderer2D inside the square (x, y, size, size).
    static bool drawRpgIcon(
        eatsbits::ui::BatchRenderer2D& r,
        std::string_view iconName,
        float x,
        float y,
        float size,
        float alpha = 1.0f
    );

    /// Draw any standalone core low-poly deck emblem (sans corner pips or card frame)
    /// centered and aspect-fitted inside (x, y, w, h):
    /// - Court busts: "jack", "queen", "king" (optional suit suffix: "_spades", "_hearts",
    ///   "_diamonds", "_clubs"; optional style prefix: "classic:", "jumbo:", "clockwork:",
    ///   "war:", "mobile:")
    /// - Suit pips: "spades"/"spade", "hearts"/"heart", "diamonds"/"diamond", "clubs"/"club"
    /// - Scoundrel RPG: "monster", "weapon", "potion" (optional ":rank", e.g. "monster:10")
    /// - Memory / Adventure: "helmet", "shield", "mace", "bow", "gauntlet", "gem", "torch",
    ///   "key", "lock", "curse", "gold", "stock"
    static bool drawDeckElement(
        eatsbits::ui::BatchRenderer2D& r,
        std::string_view elementSpec,
        float x,
        float y,
        float w,
        float h,
        float alpha = 1.0f,
        uint32_t seed = 42
    );
};

} // namespace solengine

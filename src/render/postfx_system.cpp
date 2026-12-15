#include "solengine/postfx_system.hpp"
#include "eatsbits/eatscript/evaluator.hpp"
#include "eatsbits/eatscript/lexer.hpp"
#include "eatsbits/eatscript/parser.hpp"
#include "eatsbits/eatscript/wgsl_transpiler.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace fs = std::filesystem;

namespace solengine {

PostFxSystem& PostFxSystem::instance() {
    static PostFxSystem s_inst;
    return s_inst;
}

const std::vector<PostFxDef>& PostFxSystem::availableEffects() {
    if (!scanned_) {
        scanPostFx("postfx");
    }
    return effects_;
}

size_t PostFxSystem::findEffectIndex(const std::string& id) const {
    for (size_t i = 0; i < effects_.size(); ++i) {
        if (effects_[i].id == id) return i;
    }
    return 0;
}

const PostFxDef* PostFxSystem::getEffectDef(size_t index) const {
    if (index < effects_.size()) return &effects_[index];
    return nullptr;
}

const PostFxDef* PostFxSystem::getEffectById(const std::string& id) const {
    for (const auto& e : effects_) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

void PostFxSystem::ensureCardBuiltins() {
    if (cardBuiltinsReady_) return;
    cardBuiltinsReady_ = true;

    PostFxDef colorFx;
    colorFx.id = "color_effects";
    colorFx.name = "Color Effects";
    colorFx.author = "Maddest Labs";
    colorFx.description = "Suit recoloring, dark invert, noir accents, sepia, monochrome, and accessibility palettes";
    colorFx.optionLabel = "Effect";
    colorFx.gpuCost = "Low";
    colorFx.options = {
        { "four_color",      "4-Color Deck",    {1.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "dark_invert",     "Dark Invert",     {2.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "noir_red",        "Noir Red",        {3.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "noir_gold",       "Noir Gold",       {4.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "monochrome",      "Monochrome",      {5.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "warm_sepia",      "Warm Sepia",      {6.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "colorblind_safe", "Colorblind Safe", {7.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "high_contrast",   "High Contrast",   {8.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f }
    };
    colorFx.wgslSource = eatsbits::eatscript::WgslShaderTranspiler::buildPostFxPreamble() + R"(
@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base = sample_scene(in.uv);
    let mode = i32(round(ufx.u0));
    let cardIdx = i32(round(ufx.card_index));
    var r = base.r * 255.0;
    var g = base.g * 255.0;
    var b = base.b * 255.0;
    let luma = 0.299 * r + 0.587 * g + 0.114 * b;
    let maxC = max(r, max(g, b));
    let minC = min(r, min(g, b));
    let sat = maxC - minC;

    if (mode == 1) {
        // 4-Color Deck: Diamonds -> Royal Blue, Clubs -> Emerald Green
        if (cardIdx >= 0 && cardIdx < 52) {
            let suit = cardIdx / 13;
            if (suit == 1) {
                let redExcess = r - max(g, b);
                if (redExcess > 24.0 && r > 70.0) {
                    let t = clamp((redExcess - 24.0) / 80.0, 0.0, 1.0);
                    let intensity = clamp((255.0 - luma) / 210.0, 0.0, 1.0);
                    let br = mix(18.0, 48.0, 1.0 - intensity);
                    let bg = mix(72.0, 138.0, 1.0 - intensity);
                    let bb = mix(178.0, 224.0, 1.0 - intensity);
                    r = mix(r, br, t); g = mix(g, bg, t); b = mix(b, bb, t);
                }
            } else if (suit == 2) {
                if (luma < 115.0 && sat < 35.0) {
                    let ink = clamp((115.0 - luma) / 95.0, 0.0, 1.0);
                    r = mix(r, 14.0, ink * 0.92);
                    g = mix(g, 118.0, ink * 0.92);
                    b = mix(b, 56.0, ink * 0.92);
                }
            }
        }
    } else if (mode == 2) {
        // Dark Invert
        if (luma > 130.0 && sat < 45.0) {
            let nr = 270.0 - r; let ng = 270.0 - g; let nb = 270.0 - b;
            r = nr * 0.88 + 14.0; g = ng * 0.88 + 15.0; b = nb * 0.88 + 18.0;
        } else if (luma < 90.0 && sat < 40.0) {
            r = 250.0 - r * 0.85; g = 248.0 - g * 0.85; b = 242.0 - b * 0.85;
        } else {
            r = min(255.0, r * 1.15 + 16.0);
            g = min(255.0, g * 1.12 + 12.0);
            b = min(255.0, b * 1.12 + 12.0);
        }
    } else if (mode == 3) {
        // Noir Red
        let redExcess = r - max(g, b);
        if (redExcess > 32.0 && r > 75.0) {
            let pop = clamp((redExcess - 32.0) / 70.0, 0.0, 1.0);
            let nr = min(255.0, r * 1.12 + 10.0);
            let ng = g * 0.72;
            let nb = b * 0.72;
            r = mix(luma, nr, pop); g = mix(luma, ng, pop); b = mix(luma, nb, pop);
        } else {
            let cL = clamp((luma - 128.0) * 1.18 + 128.0, 0.0, 255.0);
            r = cL; g = cL; b = cL;
        }
    } else if (mode == 4) {
        // Noir Gold
        let redExcess = r - max(g, b);
        if (redExcess > 30.0 && r > 70.0) {
            let pop = clamp((redExcess - 30.0) / 65.0, 0.0, 1.0);
            let gr = clamp(luma * 1.45 + 65.0, 0.0, 245.0);
            let gg = clamp(luma * 1.12 + 38.0, 0.0, 200.0);
            let gb = clamp(luma * 0.42 + 6.0, 0.0, 95.0);
            r = mix(luma, gr, pop); g = mix(luma, gg, pop); b = mix(luma, gb, pop);
        } else {
            let cL = clamp((luma - 128.0) * 1.15 + 128.0, 0.0, 255.0);
            r = cL * 0.99; g = cL * 0.98; b = cL * 0.96;
        }
    } else if (mode == 5) {
        // Monochrome
        let cL = clamp((luma - 128.0) * 1.12 + 128.0, 0.0, 255.0);
        r = cL; g = cL; b = cL;
    } else if (mode == 6) {
        // Warm Sepia
        let sr = min(255.0, luma * 1.08 + 18.0);
        let sg = min(255.0, luma * 0.96 + 8.0);
        let sb = min(255.0, luma * 0.78);
        r = mix(r, sr, 0.85); g = mix(g, sg, 0.85); b = mix(b, sb, 0.85);
    } else if (mode == 7) {
        // Colorblind Safe (Okabe-Ito high-visibility palette)
        if (cardIdx >= 0 && cardIdx < 52) {
            let suit = cardIdx / 13;
            let redExcess = r - max(g, b);
            if (suit == 0 && redExcess > 24.0 && r > 70.0) {
                let t = clamp((redExcess - 24.0) / 75.0, 0.0, 1.0);
                r = mix(r, 230.0, t); g = mix(g, 134.0, t); b = mix(b, 0.0, t);
            } else if (suit == 1 && redExcess > 24.0 && r > 70.0) {
                let t = clamp((redExcess - 24.0) / 75.0, 0.0, 1.0);
                r = mix(r, 0.0, t); g = mix(g, 114.0, t); b = mix(b, 178.0, t);
            } else if (suit == 2 && luma < 115.0 && sat < 35.0) {
                let ink = clamp((115.0 - luma) / 95.0, 0.0, 1.0);
                r = mix(r, 0.0, ink * 0.90); g = mix(g, 148.0, ink * 0.90); b = mix(b, 110.0, ink * 0.90);
            }
        }
    } else if (mode == 8) {
        // High Contrast
        r = clamp((r - 128.0) * 1.45 + 128.0, 0.0, 255.0);
        g = clamp((g - 128.0) * 1.45 + 128.0, 0.0, 255.0);
        b = clamp((b - 128.0) * 1.45 + 128.0, 0.0, 255.0);
    }

    let outRgb = clamp(vec3<f32>(r, g, b) / 255.0, vec3<f32>(0.0), vec3<f32>(1.0));
    return vec4<f32>(mix(base.rgb, outRgb, clamp(ufx.intensity, 0.0, 1.0)), base.a);
}
)";
    cardOnlyEffects_.push_back(std::move(colorFx));

    // Built-in animated Holographic Foil & Metallic Sheen Card Style
    PostFxDef holoFx;
    holoFx.id = "holo_foil";
    holoFx.name = "Holographic Foil";
    holoFx.author = "Maddest Labs";
    holoFx.description = "Iridescent prismatic foil, 24K gilded sheen, and astral shimmer across card faces";
    holoFx.optionLabel = "Finish";
    holoFx.gpuCost = "Low";
    holoFx.supportsAnimation = true;
    holoFx.options = {
        { "prismatic",      "Prismatic Rainbow", {0.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "gilded_shimmer", "24K Gilded Sheen",  {1.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "astral_nebula",  "Astral Violet",     {2.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "emerald_prism",  "Emerald Prism",     {3.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f }
    };
    holoFx.wgslSource = eatsbits::eatscript::WgslShaderTranspiler::buildPostFxPreamble() + R"(
@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base = sample_scene(in.uv);
    let mode = i32(round(ufx.u0));
    let cardPhase = ufx.card_index * 0.73;
    let t = ufx.time;
    let u = in.uv.x;
    let v = in.uv.y;

    // Diagonal foil wave + micro-diffraction texture
    let diag = u * 1.15 + v * 0.85;
    let sweep = fract(diag * 0.75 - t * 0.16 + cardPhase * 0.19);
    let band = exp(-pow((sweep - 0.5) * 5.2, 2.0));
    let subWave = 0.5 + 0.5 * sin(diag * 11.0 - t * 1.6 + cardPhase);
    let grain = noise2d(u * 42.0 + t * 0.15, v * 58.0 - t * 0.10);
    let microSparkle = pow(clamp(noise2d(u * 90.0 + sin(t * 0.7 + cardPhase), v * 126.0 + cos(t * 0.5)), 0.0, 1.0), 6.0);

    let luma = dot(base.rgb, vec3<f32>(0.299, 0.587, 0.114));
    // Preserve crisp legibility of dark rank/suit ink while letting paper & colored art catch the foil
    let inkGuard = mix(0.45, 1.0, smoothstep(0.10, 0.62, luma));

    var foilCol = vec3<f32>(1.0);
    var strength: f32 = 0.28;

    if (mode == 0) {
        // Prismatic Rainbow diffraction
        let hue = (diag * 1.8 - t * 0.35 + cardPhase * 0.4 + grain * 0.18) * 6.2831853;
        foilCol = 0.56 + 0.44 * cos(hue + vec3<f32>(0.0, 2.094395, 4.188790));
        strength = (0.14 + 0.26 * band + 0.08 * subWave) * inkGuard;
    } else if (mode == 1) {
        // 24K Gilded Sheen
        let goldHi = vec3<f32>(1.0, 0.90, 0.56);
        let goldMid = vec3<f32>(0.85, 0.65, 0.24);
        foilCol = mix(goldMid, goldHi, clamp(band * 0.8 + subWave * 0.35, 0.0, 1.0));
        strength = (0.10 + 0.30 * band + 0.07 * subWave) * inkGuard;
    } else if (mode == 2) {
        // Astral Violet / Cosmic Sapphire
        let c1 = vec3<f32>(0.42, 0.24, 0.95);
        let c2 = vec3<f32>(0.20, 0.78, 0.98);
        let c3 = vec3<f32>(0.92, 0.42, 0.88);
        let w1 = 0.5 + 0.5 * sin(diag * 5.0 - t * 0.9 + cardPhase);
        let w2 = 0.5 + 0.5 * cos(diag * 3.5 + t * 0.6 - cardPhase);
        foilCol = mix(mix(c1, c2, w1), c3, w2 * 0.55);
        strength = (0.14 + 0.26 * band + 0.09 * subWave) * inkGuard;
    } else {
        // Emerald Prism
        let e1 = vec3<f32>(0.10, 0.76, 0.52);
        let e2 = vec3<f32>(0.22, 0.88, 0.84);
        let e3 = vec3<f32>(0.92, 0.80, 0.34);
        let w = 0.5 + 0.5 * sin(diag * 6.0 - t * 1.1 + cardPhase);
        foilCol = mix(mix(e1, e2, w), e3, band * 0.55);
        strength = (0.13 + 0.27 * band + 0.08 * subWave) * inkGuard;
    }

    // Screen-like foil blend + subtle specular glint along the sweeping highlight band
    let blended = mix(base.rgb, 1.0 - (1.0 - base.rgb) * (1.0 - foilCol * 0.88), strength);
    let glint = foilCol * (band * 0.16 + microSparkle * 0.28) * inkGuard;
    let outRgb = clamp(blended + glint, vec3<f32>(0.0), vec3<f32>(1.0));
    return vec4<f32>(mix(base.rgb, outRgb, clamp(ufx.intensity, 0.0, 1.0)), base.a);
}
)";
    cardOnlyEffects_.push_back(std::move(holoFx));

    // Built-in animated Spatial 3D (Pseudo-3D Lenticular / Compositing Color-Blend Trick)
    PostFxDef spatialFx;
    spatialFx.id = "spatial_3d";
    spatialFx.name = "Spatial 3D";
    spatialFx.author = "Maddest Labs";
    spatialFx.description = "Subtle 3D X/Y perspective tilt with chromatic shift and luminance color-blend for pseudo-3D card depth";
    spatialFx.optionLabel = "Depth";
    spatialFx.gpuCost = "Low";
    spatialFx.supportsAnimation = true;
    spatialFx.options = {
        { "subtle",     "Subtle Spatial",  {0.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "lenticular", "Lenticular 3D",   {1.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "chromatic",  "Chromatic Depth", {2.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "sculpted",   "Sculpted Relief", {3.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f }
    };
    spatialFx.wgslSource = eatsbits::eatscript::WgslShaderTranspiler::buildPostFxPreamble() + R"(
fn es_clip_color(c_in: vec3<f32>) -> vec3<f32> {
    var c = c_in;
    let l = dot(c, vec3<f32>(0.299, 0.587, 0.114));
    let n = min(c.r, min(c.g, c.b));
    let x = max(c.r, max(c.g, c.b));
    if (n < 0.0) {
        c = vec3<f32>(l) + ((c - vec3<f32>(l)) * l) / max(l - n, 0.0001);
    }
    if (x > 1.0) {
        c = vec3<f32>(l) + ((c - vec3<f32>(l)) * (1.0 - l)) / max(x - l, 0.0001);
    }
    return clamp(c, vec3<f32>(0.0), vec3<f32>(1.0));
}

fn es_set_lum(color_src: vec3<f32>, target_lum: f32) -> vec3<f32> {
    let d = target_lum - dot(color_src, vec3<f32>(0.299, 0.587, 0.114));
    return es_clip_color(color_src + vec3<f32>(d));
}

@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base = sample_scene(in.uv);
    let mode = i32(round(ufx.u0));
    let phase = ufx.card_index * 1.13;
    let t = ufx.time;

    // Preset parameters: tilt angle, perspective strength, speed, RGB shift, blend amount, fringe keep, relief boost
    var maxTilt: f32 = 0.055;
    var perspAmt: f32 = 0.38;
    var speed: f32 = 0.65;
    var shiftAmt: f32 = 0.0045;
    var lumaBlend: f32 = 0.58;
    var chromaKeep: f32 = 0.10;
    var reliefBoost: f32 = 0.0;

    if (mode == 1) {
        // Lenticular 3D: slightly bolder X/Y perspective rock
        maxTilt = 0.088;
        perspAmt = 0.52;
        speed = 0.85;
        shiftAmt = 0.0065;
        lumaBlend = 0.68;
        chromaKeep = 0.14;
    } else if (mode == 2) {
        // Chromatic Depth: noticeable prismatic micro-fringe on tilted edges
        maxTilt = 0.072;
        perspAmt = 0.44;
        speed = 0.72;
        shiftAmt = 0.0110;
        lumaBlend = 0.60;
        chromaKeep = 0.34;
    } else if (mode == 3) {
        // Sculpted Relief: gentle tilt + directional embossed lighting from luminance delta
        maxTilt = 0.062;
        perspAmt = 0.42;
        speed = 0.68;
        shiftAmt = 0.0050;
        lumaBlend = 0.64;
        chromaKeep = 0.10;
        reliefBoost = 0.32;
    }

    // Slow, organic 3D X and Y axis rotation over time
    let rx = sin(t * speed + phase) * maxTilt;
    let ry = cos(t * speed * 0.73 + phase * 1.41) * maxTilt;

    // Anchor outer card border softly so edges stay crisp while interior breathes in 3D
    let edgeX = smoothstep(0.0, 0.08, in.uv.x) * smoothstep(0.0, 0.08, 1.0 - in.uv.x);
    let edgeY = smoothstep(0.0, 0.06, in.uv.y) * smoothstep(0.0, 0.06, 1.0 - in.uv.y);
    let interiorMask = edgeX * edgeY;

    // 3D perspective projection of the card plane rotated around X and Y axes
    let c = in.uv - vec2<f32>(0.5, 0.5);
    let aspectY: f32 = 1.4;
    let px = c.x;
    let py = c.y * aspectY;

    let cosY = cos(ry);
    let sinY = sin(ry);
    let cosX = cos(rx);
    let sinX = sin(rx);

    // Rotate (px, py, 0) around Y then X
    let x1 = px * cosY;
    let z1 = -px * sinY;
    let y2 = py * cosX - z1 * sinX;
    let z2 = py * sinX + z1 * cosX;

    let invW = 1.0 / max(1.0 + z2 * perspAmt, 0.5);
    let warpedUv = vec2<f32>(x1 * invW, (y2 * invW) / aspectY) + vec2<f32>(0.5, 0.5);
    let tiltUv = mix(in.uv, warpedUv, interiorMask);

    // Subtle RGB chromatic shift along the active 3D tilt vector
    let shiftVec = vec2<f32>(sinY, sinX / aspectY) * (shiftAmt / max(maxTilt, 0.001)) * interiorMask;
    let sr = sample_scene(tiltUv + shiftVec).r;
    let sg = sample_scene(tiltUv).g;
    let sb = sample_scene(tiltUv - shiftVec).b;
    let shiftedRgb = vec3<f32>(sr, sg, sb);

    // Desaturate the tilted, shifted copy -> luminance
    let baseLuma = dot(base.rgb, vec3<f32>(0.299, 0.587, 0.114));
    let tiltLuma = dot(shiftedRgb, vec3<f32>(0.299, 0.587, 0.114));

    // Blend luminance + optional sculpted micro-relief highlight from tilt parallax delta
    var modLuma = mix(baseLuma, tiltLuma, lumaBlend * interiorMask);
    if (reliefBoost > 0.0) {
        let delta = (tiltLuma - baseLuma) * reliefBoost * interiorMask;
        modLuma = clamp(modLuma + delta, 0.0, 1.0);
    }

    // Color blend mode: apply original card's Hue & Saturation onto the 3D-modulated luminance
    var outRgb = es_set_lum(base.rgb, modLuma);

    // Optional whisper of chromatic shift fringe along the 3D parallax edges
    let chromaDelta = shiftedRgb - vec3<f32>(tiltLuma);
    let baseChroma = base.rgb - vec3<f32>(baseLuma);
    let fringe = (chromaDelta - baseChroma) * chromaKeep * interiorMask;
    outRgb = clamp(outRgb + fringe, vec3<f32>(0.0), vec3<f32>(1.0));

    return vec4<f32>(mix(base.rgb, outRgb, clamp(ufx.intensity, 0.0, 1.0)), base.a);
}
)";
    cardOnlyEffects_.push_back(std::move(spatialFx));

    // Built-in animated Crystal Glass (Faux-3D Beveled Optical Glass + Facet Glints + Multiply/Color-Dodge)
    PostFxDef crystalFx;
    crystalFx.id = "crystal_refract";
    crystalFx.name = "Crystal Glass";
    crystalFx.author = "Maddest Labs";
    crystalFx.description = "Faux-3D beveled optical glass slab with crisp facet highlights, Multiply depth, and Color Dodge reflections";
    crystalFx.optionLabel = "Glass";
    crystalFx.gpuCost = "Low";
    crystalFx.supportsAnimation = true;
    crystalFx.options = {
        { "clear_bevel",     "Clear Bevel Glass",   {0.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "lowpoly_prism",   "LowPoly Crystal",     {1.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "smoked_glass",    "Smoked Glass",        {2.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "frosted_bloom",   "Luminous Bloom Glass",{3.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f }
    };
    crystalFx.wgslSource = eatsbits::eatscript::WgslShaderTranspiler::buildPostFxPreamble() + R"(
fn es_color_dodge(base: vec3<f32>, blend: vec3<f32>) -> vec3<f32> {
    let denom = max(vec3<f32>(1.0) - clamp(blend, vec3<f32>(0.0), vec3<f32>(0.96)), vec3<f32>(0.04));
    return clamp(base / denom, vec3<f32>(0.0), vec3<f32>(1.0));
}

fn es_luma(c: vec3<f32>) -> f32 {
    return dot(c, vec3<f32>(0.299, 0.587, 0.114));
}

@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base = sample_scene(in.uv);
    let mode = i32(round(ufx.u0));
    let phase = ufx.card_index * 0.87;
    let t = ufx.time;
    let u = in.uv.x;
    let v = in.uv.y;

    // 1. Crisp 3D Beveled Glass Slab Geometry (rounded bevel rim around card perimeter)
    let ax = abs(u - 0.5) * 2.0; // 0 at center, 1 at left/right edge
    let ay = abs(v - 0.5) * 2.0; // 0 at center, 1 at top/bottom edge
    let bevelW: f32 = 0.075;
    let bx = smoothstep(1.0 - bevelW, 1.0, ax);
    let by = smoothstep(1.0 - bevelW * 0.72, 1.0, ay);
    let bevelMask = clamp(max(bx, by), 0.0, 1.0);
    // Outward bevel normal on the rim
    let bevelNx = sign(u - 0.5) * bx;
    let bevelNy = sign(v - 0.5) * by;

    // 2. Tight Sobel Normal from Card Artwork (turns LowPoly polygon edges into crisp crystal facets!)
    let tx = ufx.texel_x * 1.5;
    let ty = ufx.texel_y * 1.5;
    let lR = es_luma(sample_scene(in.uv + vec2<f32>( tx, 0.0)).rgb);
    let lL = es_luma(sample_scene(in.uv + vec2<f32>(-tx, 0.0)).rgb);
    let lD = es_luma(sample_scene(in.uv + vec2<f32>(0.0,  ty)).rgb);
    let lU = es_luma(sample_scene(in.uv + vec2<f32>(0.0, -ty)).rgb);
    let facetNx = (lL - lR);
    let facetNy = (lU - lD);
    let facetEdge = clamp(length(vec2<f32>(facetNx, facetNy)) * 3.2, 0.0, 1.0);

    // 3. Subtle wide bloom sample (5-tap, much tighter and cleaner than before)
    let br = select(0.0085, 0.013, mode == 3);
    let bR = sample_scene(in.uv + vec2<f32>( br, 0.0)).rgb;
    let bL = sample_scene(in.uv + vec2<f32>(-br, 0.0)).rgb;
    let bD = sample_scene(in.uv + vec2<f32>(0.0,  br / 1.4)).rgb;
    let bU = sample_scene(in.uv + vec2<f32>(0.0, -br / 1.4)).rgb;
    let blurRgb = (base.rgb * 2.0 + bR + bL + bD + bU) / 6.0;
    let bloomGx = es_luma(bR) - es_luma(bL);
    let bloomGy = es_luma(bD) - es_luma(bU);

    // 4. Animated overhead studio light direction (static 135-deg key light at t=0)
    let lightSweep = select(0.0, sin(t * 0.65 + phase) * 0.45, t > 0.0001);
    let bloomBreath = select(1.0, 0.78 + 0.38 * (0.5 + 0.5 * sin(t * 0.90 + phase)), t > 0.0001);
    let lDir = normalize(vec2<f32>(-0.68 + lightSweep * 0.55, -0.73 + cos(t * 0.52 + phase) * select(0.0, 0.25, t > 0.0001)));

    // 5. Crisp Refractive UV Offset (bevel rim pulls inward + subtle facet/bloom refraction)
    var refractScale: f32 = 0.0045;
    var dispScale: f32 = 0.0012;
    var facetStrength: f32 = 0.28;
    var mulDepth: f32 = 0.22;
    var dodgeAmt: f32 = 0.30;
    var glassTint = vec3<f32>(0.93, 0.97, 1.0);

    if (mode == 1) {
        // LowPoly Crystal: sharper polygon facet glints + crisp prismatic edge dispersion
        refractScale = 0.0065;
        dispScale = 0.0028;
        facetStrength = 0.62;
        mulDepth = 0.26;
        dodgeAmt = 0.36;
        glassTint = vec3<f32>(0.92, 0.97, 1.0);
    } else if (mode == 2) {
        // Smoked Glass: rich dark obsidian Multiply + crisp specular studio reflection
        refractScale = 0.0048;
        dispScale = 0.0014;
        facetStrength = 0.35;
        mulDepth = 0.44;
        dodgeAmt = 0.42;
        glassTint = vec3<f32>(0.78, 0.84, 0.92);
    } else if (mode == 3) {
        // Luminous Bloom Glass: gentle blur+bloom distortion + Color Dodge glow
        refractScale = 0.0095;
        dispScale = 0.0022;
        facetStrength = 0.32;
        mulDepth = 0.24;
        dodgeAmt = 0.44;
        glassTint = vec3<f32>(0.95, 0.98, 1.0);
    }

    let rimPull = vec2<f32>(bevelNx, bevelNy / 1.4) * (-0.011 * bevelMask);
    let artPull = vec2<f32>(bloomGx + facetNx * 0.45, (bloomGy + facetNy * 0.45) / 1.4) * (refractScale * bloomBreath * (1.0 - bevelMask));
    let refUv = in.uv + rimPull + artPull;
    let dispVec = (rimPull * 0.28 + vec2<f32>(facetNx, facetNy / 1.4) * dispScale) * bloomBreath;

    let rr = sample_scene(refUv + dispVec).r;
    let rg = sample_scene(refUv).g;
    let rb = sample_scene(refUv - dispVec).b;
    var col = vec3<f32>(rr, rg, rb);

    // 6. Multiply Pass: Physical Glass Thickness, Bevel Shadow & Cool Optical Absorption
    let bevelDot = dot(vec2<f32>(bevelNx, bevelNy), lDir);
    let rimShadow = clamp(-bevelDot, 0.0, 1.0) * bevelMask;
    let rimSpec   = clamp( bevelDot, 0.0, 1.0) * bevelMask;

    // Subtle domed glass thickness vignette + bottom-right bevel shadow
    let r2 = (u - 0.5) * (u - 0.5) + (v - 0.5) * (v - 0.5);
    let thickness = clamp(0.15 + r2 * 1.15 + rimShadow * 0.95, 0.0, 1.0);
    let mulColor = mix(vec3<f32>(1.0), glassTint * (1.0 - mulDepth * thickness), 0.85);
    col = col * mulColor;

    // 7. Diagonal Glass Reflection Sweep (like an overhead studio window reflecting on polished glass)
    let diagPos = (u * 0.85 + v * 0.55) - (0.58 + lightSweep * 0.65);
    let mainSheen = exp(-pow(diagPos * 5.2, 2.0)) * 0.26;
    let sharpGlint = exp(-pow((diagPos - 0.085) * 18.0, 2.0)) * 0.34;
    let reflectionBand = (mainSheen + sharpGlint) * (1.0 - bevelMask * 0.5);

    // 8. Facet Specular & Crisp Rim Catchlight
    let facetSpec = pow(clamp(dot(normalize(vec2<f32>(facetNx, facetNy) + vec2<f32>(0.0001)), lDir), 0.0, 1.0), 2.0) * facetEdge * facetStrength;
    let bloomHi = max(es_luma(blurRgb) - 0.42, 0.0) * 0.55 * bloomBreath;

    // Color Dodge Pass: makes glass reflections, bevel highlights & LowPoly facet edges sparkle!
    let dodgeMap = clamp(
        glassTint * (reflectionBand * 0.95 + rimSpec * 0.55 + facetSpec * 0.60 + bloomHi * select(0.28, 0.68, mode == 3)) * dodgeAmt,
        vec3<f32>(0.0),
        vec3<f32>(0.62)
    );
    col = es_color_dodge(col, dodgeMap);

    // Crisp specular glass rim edge line + faint Fresnel sheen on the bevel
    let specLine = (rimSpec * 0.36 + facetSpec * 0.22 + sharpGlint * 0.20) * bloomBreath;
    col = clamp(col + vec3<f32>(0.94, 0.98, 1.0) * specLine, vec3<f32>(0.0), vec3<f32>(1.0));

    return vec4<f32>(mix(base.rgb, col, clamp(ufx.intensity, 0.0, 1.0)), base.a);
}
)";
    cardOnlyEffects_.push_back(std::move(crystalFx));

    // Built-in Textured Surface / Mural Print (Reuses Table Shaders + Bump Distortion + Overlay / Color Burn)
    PostFxDef graffitiFx;
    graffitiFx.id = "graffiti_wall";
    graffitiFx.name = "Surface Print";
    graffitiFx.author = "Maddest Labs";
    graffitiFx.description = "Prints card art into tactile procedural surfaces using bump distortion with Multiply (light) and surface-lit paint (dark)";
    graffitiFx.optionLabel = "Surface";
    graffitiFx.gpuCost = "Low";
    graffitiFx.supportsAnimation = true;
    graffitiFx.options = {
        { "cavern_floor",     "Cavern Floor",      {0.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "arcane_parchment", "Arcane Parchment",  {1.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "fine_beach",       "Fine Beach",        {2.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "leather",          "Leather",           {3.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "plush_carpet",     "Plush Carpet",      {4.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "sands",            "Rippled Sands",     {5.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f }
    };
    graffitiFx.wgslSource = eatsbits::eatscript::WgslShaderTranspiler::buildPostFxPreamble() + R"(
// Returns vec4(r, g, b, height) for each SolEngine table surface shader
fn es_eval_surface(mode: i32, u: f32, v: f32, seedOff: f32) -> vec4<f32> {
    let nx = u * 2.0 - 1.0 + seedOff * 0.13;
    let ny = (v * 2.0 - 1.0) * 1.4 + seedOff * 0.09;
    let px = u * ufx.width + seedOff * 17.3;
    let py = v * ufx.height + seedOff * 11.7;
    let ldx: f32 = -0.58;
    let ldy: f32 = -0.68;

    if (mode == 0) {
        // 0. Cavern Floor (themes/dungeon_floor.eats -> cavern_floor_shader)
        let hMacro  = fbm(nx * 2.1 + 5.2, ny * 2.1 + 8.7, 4.0);
        let hDetail = fbm(nx * 6.4 + hMacro * 0.75, ny * 6.4 - hMacro * 0.60, 4.0);
        let h0 = hMacro * 0.65 + hDetail * 0.35;

        let hMacro1  = fbm((nx + ldx * 0.022) * 2.1 + 5.2, (ny + ldy * 0.022) * 2.1 + 8.7, 3.0);
        let hDetail1 = fbm((nx + ldx * 0.022) * 6.4 + hMacro1 * 0.75, (ny + ldy * 0.022) * 6.4 - hMacro1 * 0.60, 3.0);
        let h1 = hMacro1 * 0.65 + hDetail1 * 0.35;
        let slope = clamp((h0 - h1) * 5.0, -0.24, 0.28);

        let strata = (0.5 + 0.5 * sin(h0 * 22.0 + hDetail * 4.0)) * 0.045;
        let crackV = abs(fbm(nx * 7.5 + 14.1, ny * 7.5 + 3.7, 3.0) - 0.50);
        let crack = (1.0 - smoothstep(0.0, 0.018, crackV)) * smoothstep(0.45, 0.72, h0) * 0.18;

        let grainFine = es_hash12(vec2<f32>(px, py));
        let grainMed = fbm(px * 0.16, py * 0.16, 3.0);
        let darkBlur = smoothstep(0.64, 0.90, fbm(px * 0.32 + 11.3, py * 0.32 + 6.7, 3.0));
        let speckLight = smoothstep(0.952, 0.995, es_hash12(vec2<f32>(px * 1.7 + 13.0, py * 1.3 + 7.0)));

        let tRock = clamp(h0 * 0.78 + slope * 0.55 + (grainMed - 0.5) * 0.16, 0.0, 1.0);
        var r = mix(0.24, 0.44, tRock) + strata * 0.95;
        var g = mix(0.24, 0.42, tRock) + strata * 0.90;
        var b = mix(0.25, 0.40, tRock) + strata * 0.80;

        let ochreZone = smoothstep(0.56, 0.84, fbm(nx * 3.4 + 1.9, ny * 3.4 + 13.2, 3.0));
        r = mix(r, r * 1.18 + 0.03, ochreZone * 0.38);
        g = mix(g, g * 1.02 + 0.01, ochreZone * 0.38);
        b = mix(b, b * 0.82, ochreZone * 0.38);

        let micro = (grainFine - 0.48) * 0.042 + (grainMed - 0.5) * 0.028 + speckLight * 0.048;
        r = r * (1.0 - crack) + micro - darkBlur * 0.045;
        g = g * (1.0 - crack) + micro * 0.96 - darkBlur * 0.042;
        b = b * (1.0 - crack) + micro * 0.92 - darkBlur * 0.038;

        // Sparse organic cave scree pebbles
        let screeCluster = smoothstep(0.34, 0.72, fbm(nx * 3.2 + 6.4, ny * 3.2 + 2.1, 3.0));
        let gxs = px * 0.145 + 11.7;
        let gys = py * 0.145 + 3.9;
        let cxs = floor(gxs);
        let cys = floor(gys);
        let sh1 = es_hash12(vec2<f32>(cxs, cys));
        let sh2 = es_hash12(vec2<f32>(cxs + 31.0, cys + 17.0));
        let sh3 = es_hash12(vec2<f32>(cxs + 7.0, cys + 53.0));
        let sang = sh1 * 6.283185;
        let sdx = fract(gxs) - (0.20 + sh2 * 0.60);
        let sdy = fract(gys) - (0.20 + sh3 * 0.60);
        let srx = (sdx * cos(sang) + sdy * sin(sang)) / (0.14 + sh2 * 0.10);
        let sry = (-sdx * sin(sang) + sdy * cos(sang)) / (0.10 + sh1 * 0.08);
        let scree = (1.0 - smoothstep(0.62, 1.00, hypot(srx, sry))) * step(0.81, sh1) * (0.35 + 0.65 * screeCluster);
        let screeLit = clamp(0.5 + (sdx * ldx + sdy * ldy) * 1.8, 0.0, 1.0);
        let screeTone = mix(0.28, 0.48, sh2) * mix(0.80, 1.14, screeLit);
        r = mix(r, screeTone * 1.02, scree * 0.48);
        g = mix(g, screeTone * 0.99, scree * 0.48);
        b = mix(b, screeTone * 0.94, scree * 0.48);

        let hOut = clamp(h0 + strata * 1.6 - crack * 0.6 + scree * 0.22, 0.0, 1.0);
        return vec4<f32>(clamp(vec3<f32>(r, g, b), vec3<f32>(0.0), vec3<f32>(1.0)), hOut);
    }

    if (mode == 1) {
        // 1. Arcane Parchment (themes/arcane_parchment.eats -> parchment_shader)
        let wx = (fbm(nx * 2.2 + 5.4, ny * 2.2 + 1.9, 3.0) - 0.5) * 0.42;
        let wy = (fbm(nx * 2.2 + 11.8, ny * 2.2 + 8.3, 3.0) - 0.5) * 0.42;
        let mottleBroad = fbm((nx + wx) * 3.2 + 2.1, (ny + wy) * 3.2 + 6.7, 4.0);
        let mottleMed   = fbm((nx + wx * 0.6) * 9.5 + 9.3, (ny + wy * 0.6) * 9.5 + 3.4, 3.0);
        let fWarp = (fbm(nx * 14.0 + wx * 2.0, ny * 72.0 + 4.1, 3.0) - 0.5) * 0.036;
        let fWeft = (fbm(nx * 68.0 + 9.2, ny * 16.0 + wy * 2.0, 3.0) - 0.5) * 0.030;
        let grain = (es_hash12(vec2<f32>(px, py)) - 0.5) * 0.022;
        let tooth = fWarp + fWeft + grain;

        let stainF = fbm((nx + wx * 0.5) * 2.6 + 13.7, (ny + wy * 0.5) * 2.6 + 4.9, 4.0);
        let stainBody = smoothstep(0.57, 0.76, stainF) * 0.14;
        let tideRing  = smoothstep(0.54, 0.59, stainF) * (1.0 - smoothstep(0.59, 0.65, stainF)) * 0.16;
        let foxCluster = smoothstep(0.42, 0.78, fbm(nx * 4.2 + 7.1, ny * 4.2 + 15.3, 3.0));
        let foxing = smoothstep(0.71, 0.82, fbm(nx * 16.0 + 3.2, ny * 16.0 + 8.7, 3.0)) * foxCluster * 0.38;

        let vellumVar = (mottleBroad - 0.5) * 0.14 + (mottleMed - 0.5) * 0.06;
        var col = vec3<f32>(0.88, 0.80, 0.64) + vec3<f32>(vellumVar + tooth);
        let stainTot = stainBody + tideRing;
        col = col * vec3<f32>(1.0 - stainTot * 0.45, 1.0 - stainTot * 0.55, 1.0 - stainTot * 0.68);
        col = mix(col, vec3<f32>(0.54, 0.34, 0.18), foxing * 0.58);

        let hOut = clamp(0.50 + (mottleBroad - 0.5) * 0.35 + tooth * 3.0, 0.0, 1.0);
        return vec4<f32>(clamp(col, vec3<f32>(0.0), vec3<f32>(1.0)), hOut);
    }

    if (mode == 2) {
        // 2. Fine Beach (themes/sands.eats -> fine_sand_shader: pale warm undulating beach sand + mineral grain)
        let h0 = fbm(nx * 2.2 + 3.4, ny * 2.2 + 7.1, 3.0);
        let h1 = fbm((nx + 0.018) * 2.2 + 3.4, (ny + 0.018) * 2.2 + 7.1, 3.0);
        let slope = clamp((h0 - h1) * 4.2, -0.20, 0.24);

        let grainFine = es_hash12(vec2<f32>(px, py));
        let grainMed  = fbm(px * 0.18, py * 0.18, 2.0);
        let darkBlur  = smoothstep(0.66, 0.90, fbm(px * 0.36 + 13.7, py * 0.36 + 7.1, 2.0));
        let lightSoft = smoothstep(0.56, 0.88, fbm(px * 0.28 + 3.1, py * 0.28 + 19.4, 2.0));
        let speckLight = smoothstep(0.945, 0.995, es_hash12(vec2<f32>(px * 1.7 + 19.0, py * 1.3 + 5.0)));

        let tSand = clamp(h0 * 0.80 + slope * 0.60 + (grainMed - 0.5) * 0.14, 0.0, 1.0);
        let micro = (grainFine - 0.46) * 0.052 + (grainMed - 0.5) * 0.032;
        let lightVar = lightSoft * 0.050 + speckLight * 0.075;
        let col = vec3<f32>(
            mix(0.84, 0.96, tSand) + micro - darkBlur * 0.065 + lightVar,
            mix(0.72, 0.86, tSand) + micro * 0.92 - darkBlur * 0.058 + lightVar * 0.94,
            mix(0.53, 0.67, tSand) + micro * 0.78 - darkBlur * 0.048 + lightVar * 0.84
        );
        let hOut = clamp(tSand * 0.72 + grainMed * 0.28 + (grainFine - 0.5) * 0.12, 0.0, 1.0);
        return vec4<f32>(clamp(col, vec3<f32>(0.0), vec3<f32>(1.0)), hOut);
    }

    if (mode == 3) {
        // 3. Leather (themes/leather.eats -> nubuck_shader: warm cognac/camel aniline pull-up + suede nap)
        let pullup = fbm(nx * 2.8, ny * 2.8, 4.0) * 0.22;
        let nap    = (fbm(nx * 32.0, ny * 32.0, 3.0) - 0.5) * 0.11;
        let fuzz   = (fbm(nx * 64.0, ny * 64.0, 2.0) - 0.5) * 0.06;
        let grain  = (es_hash12(vec2<f32>(px, py)) - 0.5) * 0.015;
        let lt = clamp(pullup + nap + fuzz + 0.48, 0.0, 1.0);

        let ur: f32 = 0.50;
        let ug: f32 = 0.32;
        let ub: f32 = 0.17;
        let col = vec3<f32>(
            mix(ur * 0.52, ur * 1.32, lt) + grain,
            mix(ug * 0.52, ug * 1.32, lt) + grain,
            mix(ub * 0.52, ub * 1.32, lt) + grain
        );
        let hOut = clamp(0.48 + pullup * 0.7 + nap * 2.4 + fuzz * 2.0, 0.0, 1.0);
        return vec4<f32>(clamp(col, vec3<f32>(0.0), vec3<f32>(1.0)), hOut);
    }

    if (mode == 4) {
        // 4. Plush Carpet (themes/carpet.eats -> plush_carpet_shader: 3 overlapping anisotropic yarn layers)
        let napW = (fbm(nx * 2.2 + 3.1, ny * 2.2 + 7.4, 3.0) - 0.5) * 0.40;
        let napCloud = fbm((nx + napW) * 4.2 + 5.7, (ny - napW) * 4.2 + 2.3, 3.0);
        let napMed   = fbm(nx * 11.0 + 13.4, ny * 11.0 + 6.8, 3.0);
        let napMod   = 0.88 + napCloud * 0.18 + (napMed - 0.5) * 0.08;

        let curlX = (fbm(px * 0.11 + 2.7, py * 0.11 + 8.3, 2.0) - 0.5) * 3.2;
        let curlY = (fbm(px * 0.11 + 14.1, py * 0.11 + 4.9, 2.0) - 0.5) * 3.2;

        let c28: f32 = 0.8829;
        let s28: f32 = 0.4695;
        let rx1 = px * c28 - py * s28;
        let ry1 = px * s28 + py * c28;
        let rx2 = px * c28 + py * s28;
        let ry2 = -px * s28 + py * c28;

        let fibA = fbm((px + curlX) * 0.58, (py + curlY) * 0.29, 3.0);
        let fibB = fbm((rx1 + curlY * 0.8) * 0.56 + 11.3, (ry1 - curlX * 0.8) * 0.28 + 4.7, 3.0);
        let fibC = fbm((rx2 - curlX * 0.8) * 0.56 + 23.1, (ry2 + curlY * 0.8) * 0.28 + 9.2, 3.0);
        let pile0 = fibA * 0.40 + mix(fibB, fibC, smoothstep(0.28, 0.72, napCloud)) * 0.36 + mix(fibC, fibB, smoothstep(0.28, 0.72, napMed)) * 0.24;

        let strandTip = noise2d(px * 0.86 + curlX * 0.45, py * 0.54 + curlY * 0.45);
        let strandGap = noise2d(px * 0.74 + 17.3 - curlY * 0.35, py * 0.52 + 9.1 + curlX * 0.35);
        let pixelFuzz = es_hash12(vec2<f32>(px * 1.03, py * 1.03));

        let hTot = clamp(pile0 * 0.58 + strandTip * 0.30 + (pixelFuzz - 0.5) * 0.22, 0.0, 1.0);
        let pinhole = (1.0 - smoothstep(0.14, 0.44, strandGap)) * (1.0 - smoothstep(0.32, 0.62, pile0));
        let brightTip = smoothstep(0.62, 0.92, hTot);

        // Warm Oatmeal Cream / Silver Mist residential plush carpet
        let br: f32 = 0.72;
        let bg: f32 = 0.68;
        let bb: f32 = 0.61;
        let bodyT = smoothstep(0.16, 0.84, hTot);
        var col = mix(vec3<f32>(br, bg, bb) * 0.34, vec3<f32>(br, bg, bb) * 1.12, bodyT);
        col = mix(col, vec3<f32>(br, bg, bb) * 0.24, pinhole * 0.70);
        col = mix(col, min(vec3<f32>(br, bg, bb) * 1.32 + vec3<f32>(0.09), vec3<f32>(1.0)), brightTip * 0.42);
        col = col * napMod;

        return vec4<f32>(clamp(col, vec3<f32>(0.0), vec3<f32>(1.0)), hTot);
    }

    // 5. Rippled Sands (themes/sands.eats -> rippled_sand_shader)
    let warp = fbm(nx * 2.2 + 1.3, ny * 2.2 + 5.7, 3.0) * 1.35;
    let phase = (nx * 0.72 + ny * 1.18) * 18.0 + warp * 3.8;
    let w0 = pow(0.5 + 0.5 * sin(phase), 1.55);

    let warpS = fbm((nx + 0.014) * 2.2 + 1.3, (ny + 0.022) * 2.2 + 5.7, 2.0) * 1.35;
    let phaseS = ((nx + 0.014) * 0.72 + (ny + 0.022) * 1.18) * 18.0 + warpS * 3.8;
    let w1 = pow(0.5 + 0.5 * sin(phaseS), 1.55);
    let slope = clamp((w0 - w1) * 3.0, -0.28, 0.32);

    let grainFine = es_hash12(vec2<f32>(px, py));
    let grainMed  = fbm(px * 0.14, py * 0.14, 2.0);
    let darkBlur  = smoothstep(0.66, 0.90, fbm(px * 0.36 + 13.7, py * 0.36 + 7.1, 2.0));
    let lightSoft = smoothstep(0.58, 0.88, fbm(px * 0.28 + 3.1, py * 0.28 + 19.4, 2.0));
    let speckLight = smoothstep(0.945, 0.995, es_hash12(vec2<f32>(px * 1.7 + 5.0, py * 1.3 + 11.0)));

    let heightT = clamp(w0 * 0.78 + slope * 0.55 + (grainMed - 0.5) * 0.18, 0.0, 1.0);
    let micro = (grainFine - 0.46) * mix(0.065, 0.045, w0) + (grainMed - 0.5) * 0.040;
    let lightVar = lightSoft * 0.055 + speckLight * 0.085;
    let col = vec3<f32>(
        mix(0.76, 0.96, heightT) + micro - darkBlur * 0.075 + lightVar,
        mix(0.62, 0.84, heightT) + micro * 0.92 - darkBlur * 0.068 + lightVar * 0.94,
        mix(0.43, 0.65, heightT) + micro * 0.78 - darkBlur * 0.055 + lightVar * 0.84
    );
    return vec4<f32>(clamp(col, vec3<f32>(0.0), vec3<f32>(1.0)), heightT);
}

@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base0 = sample_scene(in.uv);
    let mode = i32(round(ufx.u0));
    let seedOff = ufx.card_index * 2.71;
    let t = ufx.time;
    let u = in.uv.x;
    let v = in.uv.y;

    // 1. Evaluate Surface Substrate + 2D Bump Gradient for Tactile Texture Distortion
    let epsX: f32 = 0.0055;
    let epsY: f32 = 0.0040;
    let s0 = es_eval_surface(mode, u, v, seedOff);
    let sR = es_eval_surface(mode, u + epsX, v, seedOff);
    let sD = es_eval_surface(mode, u, v + epsY, seedOff);
    let surfCol = s0.rgb;
    let surfH = s0.a;

    let gx = (s0.a - sR.a);
    let gy = (s0.a - sD.a);

    // Stronger physical surface-driven UV distortion so card art visibly conforms to stone, sand, fibers & grain!
    var distortAmt: f32 = 0.042; // Cavern Floor: rugged rock & fissure warp
    var toothAmt: f32   = 0.0032;
    if (mode == 1) { distortAmt = 0.022; toothAmt = 0.0020; } // Arcane Parchment: organic vellum cockling & fiber tooth
    if (mode == 2) { distortAmt = 0.036; toothAmt = 0.0030; } // Fine Beach: undulating sand & mineral grain roughness
    if (mode == 3) { distortAmt = 0.030; toothAmt = 0.0024; } // Leather: supple nubuck nap & pull-up contour
    if (mode == 4) { distortAmt = 0.048; toothAmt = 0.0038; } // Plush Carpet: deep fibrous yarn tug
    if (mode == 5) { distortAmt = 0.056; toothAmt = 0.0032; } // Rippled Sands: bold wind-dune ripple warp

    let edgeMask = smoothstep(0.0, 0.035, u) * smoothstep(0.0, 0.035, 1.0 - u) *
                   smoothstep(0.0, 0.025, v) * smoothstep(0.0, 0.025, 1.0 - v);
    let toothN = vec2<f32>(surfH - 0.5, es_hash12(vec2<f32>(u * ufx.width, v * ufx.height)) - 0.5);
    let distUv = in.uv + (vec2<f32>(gx, gy / 1.4) * distortAmt + toothN * toothAmt) * edgeMask;
    let cardCol = sample_scene(distUv).rgb;

    // 2. Blend the Distorted Card into the Surface:
    //    - Light/Mid surfaces (Arcane Parchment, Fine Beach, Plush Carpet, Rippled Sands): clean physical Multiply
    //    - Dark surfaces (Cavern Floor, Leather): surface-lit opaque paint with cavity bleed-through
    let cLuma = dot(cardCol, vec3<f32>(0.299, 0.587, 0.114));
    let cMax = max(cardCol.r, max(cardCol.g, cardCol.b));
    let cMin = min(cardCol.r, min(cardCol.g, cardCol.b));
    let cSat = cMax - cMin;
    let isWhitePaper = smoothstep(0.70, 0.90, cLuma) * (1.0 - smoothstep(0.05, 0.16, cSat));
    let inkMask = clamp(1.0 - isWhitePaper, 0.0, 1.0);

    var outRgb = surfCol;
    if (mode == 1 || mode == 2 || mode == 4 || mode == 5) {
        // Pure Multiply: white paper -> 100% pure surface; ink & art absorb naturally into vellum/sand/carpet
        let mulGain = select(1.12, 1.16, mode == 4);
        let multiplied = clamp(cardCol * surfCol * mulGain, vec3<f32>(0.0), vec3<f32>(1.0));
        outRgb = mix(surfCol, multiplied, inkMask);
    } else {
        // Surface-lit paint on dark substrates (Cavern Floor, Leather)
        let darkInk = (1.0 - smoothstep(0.08, 0.34, cLuma)) * (1.0 - smoothstep(0.05, 0.16, cSat));
        let chalkCol = vec3<f32>(0.90, 0.87, 0.80);
        let boostCol = clamp(mix(vec3<f32>(cLuma), cardCol, 1.24) * 1.08, vec3<f32>(0.0), vec3<f32>(1.0));
        let pigment = mix(boostCol, chalkCol, darkInk * select(0.84, 0.88, mode == 0));

        let surfSlopeLit = clamp(0.94 + (gx * -0.60 + gy * -0.70) * 1.8, 0.76, 1.16);
        let surfLit = mix(0.68, 1.15, surfH) * surfSlopeLit;
        let cavity = 1.0 - smoothstep(0.16, 0.42, surfH);
        let paintCov = clamp(inkMask * (0.94 - cavity * 0.22), 0.0, 0.95);
        let painted = clamp(pigment * surfLit, vec3<f32>(0.0), vec3<f32>(1.0));
        outRgb = mix(surfCol, painted, paintCov);
    }

    // 3. Optional subtle animated raking overhead light when Animate Style is On
    if (t > 0.0001) {
        let lampX = 0.5 + 0.30 * sin(t * 0.55 + seedOff);
        let lampY = 0.28 + 0.14 * cos(t * 0.42 + seedOff * 0.7);
        let lampGlow = exp(-pow((u - lampX) * 1.55, 2.0) - pow((v - lampY) * 1.45, 2.0));
        outRgb = clamp(outRgb * (0.90 + 0.20 * lampGlow), vec3<f32>(0.0), vec3<f32>(1.0));
    }

    return vec4<f32>(mix(base0.rgb, outRgb, clamp(ufx.intensity, 0.0, 1.0)), base0.a);
}
)";
    cardOnlyEffects_.push_back(std::move(graffitiFx));

    // Built-in animated Pool Caustics (Submerged Water Refraction + Dancing Sunlit Caustic Webs)
    PostFxDef poolFx;
    poolFx.id = "pool_caustics";
    poolFx.name = "Pool Caustics";
    poolFx.author = "Maddest Labs";
    poolFx.description = "Refracts card art beneath sunlit swimming pool water with dancing caustic light webs and chromatic ripple distortion";
    poolFx.optionLabel = "Water";
    poolFx.gpuCost = "Low";
    poolFx.supportsAnimation = true;
    poolFx.options = {
        { "sunlit_pool",     "Sunlit Pool",     {0.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "tropical_lagoon", "Tropical Lagoon", {1.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "midnight_pool",   "Night Pool",      {2.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "clear_ripple",    "Clear Water",     {3.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f }
    };
    poolFx.wgslSource = eatsbits::eatscript::WgslShaderTranspiler::buildPostFxPreamble() + R"(
// Returns vec2(waveHeight, sharpCausticWeb) using dual drifting Voronoi-like interference cells
fn es_caustic_cell(p: vec2<f32>, t: f32) -> f32 {
    let ip = floor(p);
    let fp = fract(p);
    var minD: f32 = 8.0;
    var secD: f32 = 8.0;
    for (var y: i32 = -1; y <= 1; y = y + 1) {
        for (var x: i32 = -1; x <= 1; x = x + 1) {
            let nb = vec2<f32>(f32(x), f32(y));
            let cell = ip + nb;
            let h1 = es_hash12(cell);
            let h2 = es_hash12(cell + vec2<f32>(37.2, 19.7));
            let pt = vec2<f32>(
                0.5 + 0.42 * sin(t * 0.85 + h1 * 6.283185),
                0.5 + 0.42 * cos(t * 0.78 + h2 * 6.283185)
            );
            let d = length(nb + pt - fp);
            if (d < minD) {
                secD = minD;
                minD = d;
            } else if (d < secD) {
                secD = d;
            }
        }
    }
    // Sharp bright filament right along the Voronoi cell ridge (secD - minD -> 0)
    return 1.0 - smoothstep(0.0, 0.24, secD - minD);
}

fn es_pool_field(u: f32, v: f32, t: f32, phase: f32) -> vec2<f32> {
    let p = vec2<f32>(u * 4.2, v * 5.88);
    // Gentle organic domain warp from surface swells
    let w1 = sin(p.x * 1.1 + t * 0.7 + phase) * cos(p.y * 0.9 - t * 0.6 + phase);
    let w2 = sin(p.x * 1.9 - p.y * 1.4 - t * 0.95 + phase * 1.3);
    let warp = vec2<f32>(w1, w2) * 0.16;

    // Two counter-drifting caustic web layers for authentic sparkling pool refraction
    let cA = es_caustic_cell(p + warp + vec2<f32>(t * 0.14 + phase, t * 0.09), t + phase);
    let cB = es_caustic_cell(p * 1.35 - warp * 0.8 + vec2<f32>(-t * 0.11 + 4.3, t * 0.13 + phase), t * 1.15 + 2.1);

    let causticWeb = clamp(pow(cA, 2.2) * 0.75 + pow(cB, 2.4) * 0.65 + (cA * cB) * 0.85, 0.0, 1.4);
    let waveH = clamp(0.5 + w1 * 0.22 + w2 * 0.14 + (cA - cB) * 0.22, 0.0, 1.0);
    return vec2<f32>(waveH, causticWeb);
}

@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base0 = sample_scene(in.uv);
    let mode = i32(round(ufx.u0));
    let phase = ufx.card_index * 1.37;
    let t = ufx.time;
    let u = in.uv.x;
    let v = in.uv.y;

    // 1. Evaluate Pool Wave + Caustic Field & 2D Refraction Gradient
    let epsX: f32 = 0.008;
    let epsY: f32 = 0.0057;
    let f0 = es_pool_field(u, v, t, phase);
    let fR = es_pool_field(u + epsX, v, t, phase);
    let fD = es_pool_field(u, v + epsY, t, phase);

    // Combine surface wave slope + caustic ridge gradient for authentic underwater lens distortion
    let gx = (f0.x - fR.x) * 0.65 + (f0.y - fR.y) * 0.35;
    let gy = (f0.x - fD.x) * 0.65 + (f0.y - fD.y) * 0.35;
    let caustic = f0.y;

    // Preset tuning: refraction strength, chromatic dispersion, water absorption tint, caustic light color & gain
    var distortAmt: f32 = 0.036;
    var dispAmt: f32 = 0.0045;
    var waterTint = vec3<f32>(0.76, 0.94, 0.99);
    var causticCol = vec3<f32>(0.78, 0.97, 1.0);
    var causticGain: f32 = 0.42;

    if (mode == 1) {
        // Tropical Lagoon: lively emerald-aqua reef refraction & bright sunlit dispersion
        distortAmt = 0.046;
        dispAmt = 0.0070;
        waterTint = vec3<f32>(0.70, 0.96, 0.92);
        causticCol = vec3<f32>(0.80, 1.0, 0.95);
        causticGain = 0.48;
    } else if (mode == 2) {
        // Night Pool: deep cobalt-teal illuminated pool with glowing electric-cyan caustics
        distortAmt = 0.038;
        dispAmt = 0.0055;
        waterTint = vec3<f32>(0.42, 0.72, 0.88);
        causticCol = vec3<f32>(0.45, 0.92, 1.0);
        causticGain = 0.56;
    } else if (mode == 3) {
        // Clear Water: pure crystal-clear ripple distortion with minimal color tint
        distortAmt = 0.032;
        dispAmt = 0.0038;
        waterTint = vec3<f32>(0.95, 0.98, 1.0);
        causticCol = vec3<f32>(0.96, 0.99, 1.0);
        causticGain = 0.34;
    }

    // Soft border anchor so card edges never pull away
    let edgeMask = smoothstep(0.0, 0.05, u) * smoothstep(0.0, 0.05, 1.0 - u) *
                   smoothstep(0.0, 0.038, v) * smoothstep(0.0, 0.038, 1.0 - v);

    let refVec = vec2<f32>(gx, gy / 1.4) * (distortAmt * edgeMask);
    let dispVec = vec2<f32>(gx, gy / 1.4) * (dispAmt * edgeMask);

    // 2. Refracted Card Sample with Subtle Underwater Prismatic Dispersion
    let rr = sample_scene(in.uv + refVec + dispVec).r;
    let rg = sample_scene(in.uv + refVec).g;
    let rb = sample_scene(in.uv + refVec - dispVec).b;
    var col = vec3<f32>(rr, rg, rb);

    // 3. Underwater Optical Absorption + Dancing Sunlit Caustics (screen/additive blend)
    let waveShade = 0.92 + 0.14 * f0.x;
    col = col * waterTint * waveShade;

    // Preserve dark ink legibility slightly while letting bright caustic webs dance cleanly across the card
    let luma = dot(col, vec3<f32>(0.299, 0.587, 0.114));
    let causticMask = mix(0.55, 1.0, smoothstep(0.08, 0.55, luma));
    let causticLight = causticCol * (caustic * causticGain * causticMask);

    // Soft screen + crisp filament sparkle
    let lit = 1.0 - (1.0 - col) * (1.0 - clamp(causticLight * 0.85, vec3<f32>(0.0), vec3<f32>(0.82)));
    let outRgb = clamp(lit + causticLight * 0.25, vec3<f32>(0.0), vec3<f32>(1.0));

    return vec4<f32>(mix(base0.rgb, outRgb, clamp(ufx.intensity, 0.0, 1.0)), base0.a);
}
)";
    cardOnlyEffects_.push_back(std::move(poolFx));

    // Built-in animated Vintage Handcam (Super 8 / 16mm / VHS Gate Weave, Film Grain, Lens Blur & Scratches)
    PostFxDef handcamFx;
    handcamFx.id = "vintage_handcam";
    handcamFx.name = "Vintage Handcam";
    handcamFx.author = "Maddest Labs";
    handcamFx.description = "Handheld film camera look with unstable gate weave, subtle lens blur, celluloid grain, bulb flicker, and vertical scratches";
    handcamFx.optionLabel = "Film";
    handcamFx.gpuCost = "Low";
    handcamFx.supportsAnimation = true;
    handcamFx.options = {
        { "super8_warm",   "Super 8 Warm",     {0.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "mm16_noir",     "16mm Silver Noir", {1.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "vhs_camcorder", "90s VHS Handcam",  {2.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "sepia_reel",    "1920s Silent Reel",{3.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f }
    };
    handcamFx.wgslSource = eatsbits::eatscript::WgslShaderTranspiler::buildPostFxPreamble() + R"(
@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base0 = sample_scene(in.uv);
    let mode = i32(round(ufx.u0));
    let phase = ufx.card_index * 1.91;
    let t = ufx.time;
    let isAnim = t > 0.0001;

    // Quantized film frame clock (18 fps for Super 8 / Silent Reel, 24 fps for 16mm, 30 fps for VHS)
    var fps: f32 = 18.0;
    if (mode == 1) { fps = 24.0; }
    if (mode == 2) { fps = 30.0; }
    let frameIdx = select(1.0 + ufx.card_index, floor(t * fps) + ufx.card_index * 7.0, isAnim);
    let fHash1 = es_hash12(vec2<f32>(frameIdx, 13.7));
    let fHash2 = es_hash12(vec2<f32>(frameIdx, 41.3));
    let fHash3 = es_hash12(vec2<f32>(frameIdx, 89.1));

    // 1. Unstable Handheld Drift + Film Gate Weave (kept gentle so card stays cleanly readable)
    var shakeX: f32 = 0.0;
    var shakeY: f32 = 0.0;
    var rotAng: f32 = 0.0;
    if (isAnim) {
        let swayX = (sin(t * 1.7 + phase) * 0.6 + sin(t * 4.3 + phase * 1.4) * 0.4) * 0.0055;
        let swayY = (cos(t * 1.4 + phase * 0.8) * 0.6 + sin(t * 3.7 + phase) * 0.4) * 0.0045;
        let gateX = (fHash1 - 0.5) * select(0.0038, 0.0060, mode == 3);
        let gateY = (fHash2 - 0.5) * select(0.0042, 0.0075, mode == 3);
        shakeX = swayX + gateX;
        shakeY = swayY + gateY;
        rotAng = sin(t * 1.3 + phase) * 0.011 + (fHash3 - 0.5) * 0.004;
    }

    // Apply subtle zoom-in (1.5%) + rotation + handheld offset
    let c = (in.uv - vec2<f32>(0.5, 0.5)) * 0.985;
    let cs = cos(rotAng);
    let sn = sin(rotAng);
    var uv = vec2<f32>(c.x * cs - c.y * sn, c.x * sn + c.y * cs) + vec2<f32>(0.5 + shakeX, 0.5 + shakeY);

    // 90s VHS horizontal line tracking wobble
    if (mode == 2) {
        let bandY = fract(in.uv.y * 1.0 - t * 0.22 + phase * 0.1);
        let trackBar = exp(-pow((bandY - 0.5) * 16.0, 2.0));
        let lineJitter = (es_hash12(vec2<f32>(floor(in.uv.y * 140.0), frameIdx)) - 0.5) * 0.0035;
        uv.x = uv.x + lineJitter + trackBar * (fHash1 - 0.5) * 0.014;
    }

    // 2. Subtle Vintage Lens Softness (stronger toward edges) + Chromatic Fringing
    let r2 = dot(in.uv - vec2<f32>(0.5), in.uv - vec2<f32>(0.5));
    let blurR = (0.0022 + r2 * 0.0055) * select(1.0, 1.35, mode == 2);
    let caShift = (0.0018 + r2 * 0.0045) * select(1.0, 1.8, mode == 2);

    let sC = sample_scene(uv).rgb;
    let sR = sample_scene(uv + vec2<f32>( blurR, 0.0)).rgb;
    let sL = sample_scene(uv + vec2<f32>(-blurR, 0.0)).rgb;
    let sD = sample_scene(uv + vec2<f32>(0.0,  blurR / 1.4)).rgb;
    let sU = sample_scene(uv + vec2<f32>(0.0, -blurR / 1.4)).rgb;
    let softRgb = (sC * 2.4 + sR + sL + sD + sU) / 6.4;

    let chR = sample_scene(uv + vec2<f32>( caShift, 0.0)).r;
    let chB = sample_scene(uv + vec2<f32>(-caShift, 0.0)).b;
    var col = vec3<f32>(mix(softRgb.r, chR, 0.45), softRgb.g, mix(softRgb.b, chB, 0.45));

    // 3. Film Stock Color Grading
    let luma = dot(col, vec3<f32>(0.299, 0.587, 0.114));
    if (mode == 0) {
        // Super 8 Warm Kodachrome: warm amber highlights, slightly faded cool-teal shadows
        let lifted = col * 0.92 + vec3<f32>(0.04, 0.035, 0.025);
        col = vec3<f32>(
            clamp(lifted.r * 1.07 + 0.02, 0.0, 1.0),
            clamp(lifted.g * 1.01 + 0.01, 0.0, 1.0),
            clamp(lifted.b * 0.87 + 0.045 * (1.0 - luma), 0.0, 1.0)
        );
    } else if (mode == 1) {
        // 16mm Silver Noir: punchy silver-gelatin B&W with subtle cool silver tint
        let bw = clamp((luma - 0.5) * 1.24 + 0.51, 0.0, 1.0);
        col = vec3<f32>(bw * 0.98, bw * 0.99, bw * 1.02);
    } else if (mode == 2) {
        // 90s VHS Camcorder: slightly muted chroma + fine horizontal scanlines
        let scan = 0.94 + 0.06 * sin(in.uv.y * ufx.height * 1.65);
        col = mix(vec3<f32>(luma), col, 0.88) * scan;
    } else {
        // 1920s Silent Reel: rich aged sepia nitrate film
        let bw = clamp((luma - 0.5) * 1.20 + 0.48, 0.0, 1.0);
        col = vec3<f32>(
            clamp(bw * 1.08 + 0.04, 0.0, 1.0),
            clamp(bw * 0.92 + 0.02, 0.0, 1.0),
            clamp(bw * 0.68, 0.0, 1.0)
        );
    }

    // 4. Organic Celluloid Film Grain (quantized per film frame, heavier in midtones)
    let gScale = select(0.55, 0.72, mode == 2);
    let gFine = es_hash12(floor(vec2<f32>(in.uv.x * ufx.width * gScale, in.uv.y * ufx.height * gScale)) + vec2<f32>(frameIdx * 17.3, frameIdx * 31.1)) - 0.5;
    let grainAmt = select(0.085, 0.115, mode == 1 || mode == 3);
    let midWeight = 0.55 + 0.45 * (1.0 - abs(luma * 2.0 - 1.0));
    col = col + vec3<f32>(gFine * grainAmt * midWeight);

    // 5. Vertical Film Scratches & Occasional 1-Frame Dust Specks (for film modes 0, 1, 3)
    if (mode != 2) {
        // Two thin wandering vertical projector scratches
        let scX1 = fract(0.23 + es_hash12(vec2<f32>(floor(frameIdx * 0.25), 3.1)) * 0.55 + (fHash1 - 0.5) * 0.012);
        let scX2 = fract(0.68 + es_hash12(vec2<f32>(floor(frameIdx * 0.18), 9.7)) * 0.45 + (fHash2 - 0.5) * 0.010);
        let dSc1 = abs(in.uv.x - scX1);
        let dSc2 = abs(in.uv.x - scX2);
        let seg1 = smoothstep(0.35, 0.75, noise2d(in.uv.y * 4.5 + frameIdx * 0.7, 2.3));
        let seg2 = smoothstep(0.42, 0.80, noise2d(in.uv.y * 6.0 - frameIdx * 0.5, 8.1));
        let scratchLight = (1.0 - smoothstep(0.0008, 0.0028, dSc1)) * seg1 * step(0.42, fHash3);
        let scratchDark  = (1.0 - smoothstep(0.0008, 0.0026, dSc2)) * seg2 * step(0.38, fHash1);

        // Brief 1-frame projector dust flecks
        let dustCell = floor(vec2<f32>(in.uv.x * 16.0, in.uv.y * 22.0));
        let dustH = es_hash12(dustCell + vec2<f32>(frameIdx * 5.3, frameIdx * 11.9));
        let dustPos = fract(vec2<f32>(in.uv.x * 16.0, in.uv.y * 22.0)) - vec2<f32>(0.5);
        let dust = (1.0 - smoothstep(0.05, 0.16, length(dustPos))) * step(0.992, dustH);

        let scStrength = select(0.35, 0.55, mode == 3);
        col = mix(col, vec3<f32>(0.96, 0.94, 0.88), scratchLight * scStrength);
        col = col * (1.0 - scratchDark * scStrength * 0.75 - dust * 0.45);
    }

    // 6. Projector Bulb Exposure Flicker + Vintage Lens Vignette
    let flicker = select(1.0, 0.94 + 0.10 * fHash3, isAnim);
    let vigStrength = select(0.58, 0.82, mode == 3);
    let vig = clamp(1.04 - r2 * vigStrength, 0.55, 1.04);
    let outRgb = clamp(col * flicker * vig, vec3<f32>(0.0), vec3<f32>(1.0));

    return vec4<f32>(mix(base0.rgb, outRgb, clamp(ufx.intensity, 0.0, 1.0)), base0.a);
}
)";
    cardOnlyEffects_.push_back(std::move(handcamFx));

    // Built-in animated Living Flames (Turbulent Fire Plumes Rising Directly from Card Pips & Artwork)
    PostFxDef fireFx;
    fireFx.id = "living_flames";
    fireFx.name = "Living Flames";
    fireFx.author = "Maddest Labs";
    fireFx.description = "Animated fire plumes, rising heat haze, and glowing ember sparks emanating directly from card pips and artwork";
    fireFx.optionLabel = "Flame";
    fireFx.gpuCost = "Low";
    fireFx.supportsAnimation = true;
    fireFx.options = {
        { "inferno",       "Blazing Inferno",     {0.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "arcane_blue",   "Arcane Blue Fire",    {1.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "wildfire_green","Alchemical Wildfire", {2.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "ember_smolder", "Smoldering Embers",   {3.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f }
    };
    fireFx.wgslSource = eatsbits::eatscript::WgslShaderTranspiler::buildPostFxPreamble() + R"(
fn es_card_fuel(uv: vec2<f32>) -> f32 {
    let c = sample_scene(uv).rgb;
    let luma = dot(c, vec3<f32>(0.299, 0.587, 0.114));
    let sat = max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b));
    // Non-paper pixels (pips, ranks, court outlines & colored art) act as fire fuel
    let isPaper = smoothstep(0.66, 0.88, luma) * (1.0 - smoothstep(0.05, 0.16, sat));
    return clamp(1.0 - isPaper, 0.0, 1.0);
}

fn es_fire_ramp(heat: f32, mode: i32) -> vec3<f32> {
    let h = clamp(heat, 0.0, 1.0);
    if (mode == 1) {
        // Arcane Blue Fire: deep indigo -> electric blue -> cyan -> white-hot
        let c0 = vec3<f32>(0.08, 0.10, 0.55);
        let c1 = vec3<f32>(0.12, 0.52, 1.00);
        let c2 = vec3<f32>(0.55, 0.94, 1.00);
        let c3 = vec3<f32>(0.96, 0.99, 1.00);
        let a = mix(c0, c1, smoothstep(0.05, 0.42, h));
        let b = mix(a,  c2, smoothstep(0.40, 0.76, h));
        return mix(b,  c3, smoothstep(0.74, 0.98, h));
    }
    if (mode == 2) {
        // Alchemical Wildfire: deep jade -> vivid emerald -> neon lime -> pale gold-white
        let c0 = vec3<f32>(0.05, 0.36, 0.12);
        let c1 = vec3<f32>(0.16, 0.85, 0.28);
        let c2 = vec3<f32>(0.72, 1.00, 0.34);
        let c3 = vec3<f32>(0.98, 1.00, 0.88);
        let a = mix(c0, c1, smoothstep(0.05, 0.42, h));
        let b = mix(a,  c2, smoothstep(0.40, 0.76, h));
        return mix(b,  c3, smoothstep(0.74, 0.98, h));
    }
    // Blazing Inferno / Smoldering Embers: deep crimson -> blazing orange -> golden yellow -> white-hot
    let c0 = vec3<f32>(0.58, 0.06, 0.02);
    let c1 = vec3<f32>(0.98, 0.36, 0.04);
    let c2 = vec3<f32>(1.00, 0.82, 0.18);
    let c3 = vec3<f32>(1.00, 0.98, 0.88);
    let a = mix(c0, c1, smoothstep(0.05, 0.40, h));
    let b = mix(a,  c2, smoothstep(0.38, 0.74, h));
    return mix(b,  c3, smoothstep(0.72, 0.98, h));
}

@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base0 = sample_scene(in.uv);
    let mode = i32(round(ufx.u0));
    let phase = ufx.card_index * 1.43;
    let t = ufx.time;
    let u = in.uv.x;
    let v = in.uv.y;

    // 1. Rising Turbulent Fire Noise (+t scrolls noise UPWARD in UV space since v=0 is top!)
    let flowT = t * select(2.6, 1.65, mode == 3);
    let nMacro = fbm(u * 7.5 + phase, v * 8.5 + flowT, 4.0);
    let nFine  = fbm(u * 18.0 + nMacro * 1.4 + phase, v * 22.0 + flowT * 1.55, 3.0);
    let turb   = nMacro * 0.62 + nFine * 0.38;

    // 2. Trace 6 Rising Plume Taps Downward (v + dy) to Catch Flames Rising from Pips & Art Below!
    let plumeHeight = select(0.092, 0.052, mode == 3);
    let swayAmp = select(0.020, 0.012, mode == 3);
    var flameAccum: f32 = 0.0;
    var fuelHere: f32 = es_card_fuel(in.uv);

    for (var i: i32 = 1; i <= 6; i = i + 1) {
        let frac = f32(i) / 6.0;
        let dy = frac * plumeHeight;
        let curl = (fbm(u * 9.0 + frac * 1.8 + phase, (v + dy) * 9.0 + flowT * 1.2, 2.0) - 0.5) * 2.0;
        let dx = (curl * 0.65 + sin((v + dy) * 24.0 + flowT * 2.2 + phase) * 0.35) * swayAmp * frac;
        let fSample = es_card_fuel(vec2<f32>(u + dx, min(v + dy, 0.995)));
        let weight = (1.0 - frac * 0.78);
        flameAccum = flameAccum + fSample * weight;
    }
    let risingPlume = clamp(flameAccum / 2.6, 0.0, 1.0);

    // Shape crisp flickering flame tongues + soft rising smoke wisps above the flames
    let tongueMask = smoothstep(0.24, 0.80, risingPlume * (0.60 + 0.85 * turb));
    let smokeMask  = smoothstep(0.12, 0.65, risingPlume * (0.50 + 0.75 * nMacro)) * (1.0 - tongueMask * 0.72) * (1.0 - fuelHere * 0.65);
    // Hot glowing edge right around the pips/art themselves
    let coreHeat = clamp(tongueMask * 0.92 + fuelHere * (0.28 + 0.42 * turb) * select(0.75, 0.55, mode == 3), 0.0, 1.0);

    // 3. Noticeable Rising Convective Heat-Haze Distortion of the Card Texture
    let edgeMask = smoothstep(0.0, 0.04, u) * smoothstep(0.0, 0.04, 1.0 - u) *
                   smoothstep(0.0, 0.03, v) * smoothstep(0.0, 0.03, 1.0 - v);
    let hazeWaveX = (nFine - 0.5) * 1.15 + sin(v * 26.0 + flowT * 2.4 + phase) * 0.25;
    let hazeWaveY = (nMacro - 0.5) * 0.85;
    let hazeStrength = (0.0165 * clamp(tongueMask + smokeMask * 0.85, 0.0, 1.0) + 0.0032 * fuelHere) * select(1.0, 0.72, mode == 3);
    let hazeVec = vec2<f32>(hazeWaveX, hazeWaveY / 1.4) * (hazeStrength * edgeMask);
    let cardHazed = sample_scene(in.uv + hazeVec).rgb;

    // 4. Sparse, Delicate Drifting Ember Sparks above the pips
    let spGrid = vec2<f32>(u * 22.0 + sin(v * 7.0 + flowT + phase) * 0.9, v * 30.0 + flowT * 2.5);
    let spCell = floor(spGrid);
    let spF = fract(spGrid) - vec2<f32>(0.5);
    let spHash = es_hash12(spCell + vec2<f32>(phase * 3.1, 7.7));
    let spDot = (1.0 - smoothstep(0.04, 0.16, length(spF))) * step(0.986, spHash) * smoothstep(0.12, 0.48, risingPlume);

    // 5. Composite Smoke, Living Flames & Heat-Distorted Card
    let flameColor = es_fire_ramp(coreHeat, mode);
    let sparkColor = es_fire_ramp(0.92, mode);

    // Soft smoky haze curling above the flame tongues
    let smokeCol = select(vec3<f32>(0.16, 0.13, 0.12), vec3<f32>(0.10, 0.14, 0.22), mode == 1);
    let ambientGlow = es_fire_ramp(0.42, mode) * (risingPlume * 0.20 * (0.75 + 0.45 * turb));

    // Keep dark pips/ranks crisp & legible while rim-lit with glowing fire
    let fireAlpha = clamp(tongueMask * select(0.82, 0.56, mode == 3) * (1.0 - fuelHere * 0.42), 0.0, 0.88);
    let edgeBrand = fuelHere * smoothstep(0.42, 0.85, turb) * select(0.30, 0.42, mode == 3);

    var outRgb = mix(cardHazed, smokeCol, clamp(smokeMask * 0.42, 0.0, 0.45));
    outRgb = outRgb + ambientGlow * (1.0 - fuelHere * 0.5);
    // Screen/mix bright flame tongues rising off the pips
    let flameScreen = 1.0 - (1.0 - clamp(outRgb, vec3<f32>(0.0), vec3<f32>(1.0))) * (1.0 - flameColor * fireAlpha);
    outRgb = mix(outRgb, mix(flameScreen, flameColor, fireAlpha * 0.55), fireAlpha);
    // Incandescent rim glow on the burning pips themselves + sparse rising ember sparks
    outRgb = clamp(outRgb + flameColor * edgeBrand * 0.52 + sparkColor * spDot * 0.90, vec3<f32>(0.0), vec3<f32>(1.0));

    return vec4<f32>(mix(base0.rgb, outRgb, clamp(ufx.intensity, 0.0, 1.0)), base0.a);
}
)";
    cardOnlyEffects_.push_back(std::move(fireFx));

    // Built-in Wood Carving (3D Relief Carved into Procedural Timber, Lit by Live Scene Light Source!)
    PostFxDef woodFx;
    woodFx.id = "wood_carving";
    woodFx.name = "Wood Carving";
    woodFx.author = "Maddest Labs";
    woodFx.description = "Carves card pips and artwork in 3D intaglio relief into rich timber grain, shaded dynamically by the live table light source";
    woodFx.optionLabel = "Timber";
    woodFx.gpuCost = "Low";
    woodFx.supportsAnimation = true;
    woodFx.options = {
        { "amber_oak",       "Amber Oak",       {0.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "cherry_mahogany", "Cherry Mahogany", {1.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "smoked_walnut",   "Smoked Walnut",   {2.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "bleached_ash",    "Bleached Ash",    {3.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "ebony_charcoal",  "Ebony Charcoal",  {4.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f }
    };
    woodFx.wgslSource = eatsbits::eatscript::WgslShaderTranspiler::buildPostFxPreamble() + R"(
fn es_carve_depth(uv: vec2<f32>) -> f32 {
    let c = sample_scene(uv).rgb;
    let luma = dot(c, vec3<f32>(0.299, 0.587, 0.114));
    let sat = max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b));
    let isPaper = smoothstep(0.68, 0.90, luma) * (1.0 - smoothstep(0.05, 0.16, sat));
    let ink = clamp(1.0 - isPaper, 0.0, 1.0);
    // Deeper cut for darker/bolder ink, gentler relief for midtone shading
    return ink * mix(0.62, 1.0, 1.0 - luma * 0.75);
}

// Returns vec4(r, g, b, grainHeight) for rich vertical timber grain
fn es_wood_timber(mode: i32, u: f32, v: f32, seedOff: f32) -> vec4<f32> {
    let ax = u + seedOff * 0.37;
    let ay = v * 1.4 + seedOff * 0.19;

    // Organic cathedral growth rings + vertical anisotropic wood fibers
    let warp = (fbm(ax * 3.2 + 2.1, ay * 1.1 + 5.7, 4.0) - 0.5) * 0.42;
    let ringCoord = (ax * 8.5 + warp * 4.8) + sin(ay * 1.8 + seedOff) * 0.35;
    let rings = 0.5 + 0.5 * sin(ringCoord * 6.283185);
    let sharpRings = pow(rings, 1.45);

    // Fine vertical wood grain pores & medullary fibers
    let fibers = fbm(ax * 68.0 + warp * 8.0, ay * 6.5, 4.0);
    let pores  = smoothstep(0.72, 0.86, fbm(ax * 125.0 + 3.1, ay * 18.0 + 9.4, 3.0));
    let micro  = (es_hash12(vec2<f32>(u * ufx.width, v * ufx.height)) - 0.5) * 0.025;

    let grainT = clamp(sharpRings * 0.56 + fibers * 0.44 - pores * 0.18, 0.0, 1.0);

    // 5 classic timber finishes (matching themes/timber_grain.eats palettes)
    var darkWood  = vec3<f32>(0.42, 0.27, 0.15);
    var lightWood = vec3<f32>(0.72, 0.54, 0.34);
    if (mode == 1) {
        // Cherry Mahogany
        darkWood  = vec3<f32>(0.34, 0.12, 0.08);
        lightWood = vec3<f32>(0.64, 0.28, 0.19);
    } else if (mode == 2) {
        // Smoked Walnut
        darkWood  = vec3<f32>(0.21, 0.14, 0.10);
        lightWood = vec3<f32>(0.44, 0.32, 0.23);
    } else if (mode == 3) {
        // Bleached Ash
        darkWood  = vec3<f32>(0.68, 0.62, 0.52);
        lightWood = vec3<f32>(0.89, 0.85, 0.76);
    } else if (mode == 4) {
        // Ebony Charcoal
        darkWood  = vec3<f32>(0.11, 0.11, 0.12);
        lightWood = vec3<f32>(0.25, 0.25, 0.26);
    }

    var col = mix(darkWood, lightWood, grainT) + vec3<f32>(micro);
    // Subtle dark wood pore streaks
    col = col * (1.0 - pores * 0.16);
    return vec4<f32>(clamp(col, vec3<f32>(0.0), vec3<f32>(1.0)), grainT);
}

@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base0 = sample_scene(in.uv);
    let mode = i32(round(ufx.u0));
    let seedOff = ufx.card_index * 2.13;
    let u = in.uv.x;
    let v = in.uv.y;

    // 1. Live 3D Scene Light Direction (from BatchRenderer2D::globalLight_!)
    let lRaw = vec3<f32>(ufx.light_dx, ufx.light_dy, max(ufx.light_dz, 0.25));
    let lDir = normalize(select(vec3<f32>(-0.52, -0.58, 0.63), lRaw, length(lRaw) > 0.01));

    // 2. Procedural Timber Substrate + Subtle Wood Grain Bump
    let w0 = es_wood_timber(mode, u, v, seedOff);
    let wR = es_wood_timber(mode, u + 0.0035, v, seedOff);
    let wD = es_wood_timber(mode, u, v + 0.0025, seedOff);
    let woodCol = w0.rgb;
    let grainNx = (w0.a - wR.a) * 1.4;
    let grainNy = (w0.a - wD.a) * 1.4;

    // 3. Soft-Beveled 3D Intaglio Carving Heightfield from Card Artwork
    let tx = ufx.texel_x * 2.1;
    let ty = ufx.texel_y * 2.1;
    let dC  = es_carve_depth(in.uv);
    let dR  = es_carve_depth(in.uv + vec2<f32>( tx, 0.0));
    let dL  = es_carve_depth(in.uv + vec2<f32>(-tx, 0.0));
    let dD  = es_carve_depth(in.uv + vec2<f32>(0.0,  ty));
    let dU  = es_carve_depth(in.uv + vec2<f32>(0.0, -ty));
    let dDR = es_carve_depth(in.uv + vec2<f32>( tx,  ty));
    let dDL = es_carve_depth(in.uv + vec2<f32>(-tx,  ty));
    let dUR = es_carve_depth(in.uv + vec2<f32>( tx, -ty));
    let dUL = es_carve_depth(in.uv + vec2<f32>(-tx, -ty));

    // Carved height is recessed where card ink exists (h = 1.0 on flat wood, 0.0 deep inside groove)
    let depthAvg = (dC * 2.0 + dR + dL + dD + dU + (dDR + dDL + dUR + dUL) * 0.5) / 8.0;

    // Sobel gradient of the carved V-groove walls (points UP out of the recessed cut!)
    let gx = ((dR - dL) * 2.0 + (dDR + dUR - dDL - dUL)) * 0.35;
    let gy = ((dD - dU) * 2.0 + (dDR + dDL - dUR - dUL)) * 0.35;

    // Add a crisp hand-carved perimeter plaque bevel groove around the wooden card edge
    let ax = abs(u - 0.5) * 2.0;
    let ay = abs(v - 0.5) * 2.0;
    let rimDist = max(ax, ay);
    let plaqueRim = smoothstep(0.92, 0.96, rimDist) * (1.0 - smoothstep(0.96, 1.0, rimDist));
    let rimNx = select(0.0, sign(u - 0.5) * plaqueRim * 0.65, ax > ay);
    let rimNy = select(0.0, sign(v - 0.5) * plaqueRim * 0.65, ay >= ax);

    // 4. 3D Relief Surface Normal + Live Scene Directional Lighting + Wood Sheen Specular
    let surfNormal = normalize(vec3<f32>(gx * 2.8 + grainNx + rimNx, gy * 2.8 + grainNy + rimNy, 0.72));
    let ndl = dot(surfNormal, lDir);
    let diffuse = clamp(0.62 + 0.58 * ndl, 0.34, 1.28);

    // Blinn-Phong satin lacquer highlight catching the carved bevel edges
    let halfVec = normalize(lDir + vec3<f32>(0.0, 0.0, 1.0));
    let spec = pow(clamp(dot(surfNormal, halfVec), 0.0, 1.0), 22.0) * 0.26;

    // 5. Recessed Carved Wood Cavity Shading + Subtle Stain Tint (keeps red vs black suits effortlessly distinguishable!)
    let cardRgb = base0.rgb;
    let redPop = clamp((cardRgb.r - max(cardRgb.g, cardRgb.b)) * 2.4, 0.0, 1.0);
    let isDarkWood = (mode == 2 || mode == 4);

    // Inside the recessed carve: darkened oiled/charred wood (or warm lighter raw-cut sapwood on Ebony Charcoal!)
    var carvedWood = woodCol * mix(1.0, 0.44, depthAvg);
    if (mode == 4) {
        // On Ebony Charcoal, fresh carved grooves reveal slightly lighter warm ash-grey wood core so it pops!
        carvedWood = mix(woodCol, vec3<f32>(0.46, 0.42, 0.37) * (0.75 + 0.4 * w0.a), depthAvg * 0.78);
    }

    // Subtle inlaid stain tint inside the carved grooves for red suits & colored court art
    let redStain = vec3<f32>(0.58, 0.14, 0.10) * (0.75 + 0.45 * w0.a);
    carvedWood = mix(carvedWood, redStain, redPop * depthAvg * select(0.62, 0.78, isDarkWood));

    // Ambient occlusion deep inside the V-chisel cut + crisp bevel lighting
    let ao = 1.0 - depthAvg * select(0.28, 0.14, mode == 4);
    var outRgb = carvedWood * diffuse * ao + vec3<f32>(0.98, 0.92, 0.80) * spec * (0.45 + 0.55 * (1.0 - depthAvg));

    // Subtle edge vignette on the wooden plaque
    let r2 = dot(in.uv - vec2<f32>(0.5), in.uv - vec2<f32>(0.5));
    outRgb = clamp(outRgb * (1.03 - r2 * 0.24), vec3<f32>(0.0), vec3<f32>(1.0));

    return vec4<f32>(mix(base0.rgb, outRgb, clamp(ufx.intensity, 0.0, 1.0)), base0.a);
}
)";
    cardOnlyEffects_.push_back(std::move(woodFx));

    // Built-in animated Liquid Chrome (Mirror-Polished Silver / Molten Mercury / Gold / Iridescent / Obsidian Chrome)
    PostFxDef chromeFx;
    chromeFx.id = "liquid_chrome";
    chromeFx.name = "Liquid Chrome";
    chromeFx.author = "Maddest Labs";
    chromeFx.description = "Mirror-polished silver and molten liquid chrome with studio horizon reflections, embossed metallic relief, and enamel suit sheen";
    chromeFx.optionLabel = "Chrome";
    chromeFx.gpuCost = "Low";
    chromeFx.supportsAnimation = true;
    chromeFx.options = {
        { "liquid_silver",     "Liquid Silver",       {0.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "molten_mercury",    "Molten Mercury",      {1.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "chrome_gold",       "Liquid Gold",         {2.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "iridescent_chrome", "Iridescent Chrome",   {3.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "obsidian_chrome",   "Obsidian Chrome",     {4.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f }
    };
    chromeFx.wgslSource = eatsbits::eatscript::WgslShaderTranspiler::buildPostFxPreamble() + R"(
fn es_chrome_ink(uv: vec2<f32>) -> f32 {
    let c = sample_scene(uv).rgb;
    let luma = dot(c, vec3<f32>(0.299, 0.587, 0.114));
    let sat = max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b));
    let isPaper = smoothstep(0.68, 0.90, luma) * (1.0 - smoothstep(0.05, 0.16, sat));
    return clamp(1.0 - isPaper, 0.0, 1.0);
}

fn es_liquid_wave(u: f32, v: f32, t: f32, phase: f32, molten: bool) -> f32 {
    let flow = t * select(0.55, 1.05, molten);
    let freq = select(3.2, 4.6, molten);
    let w1 = noise2d(u * freq + phase + flow * 0.25, v * freq * 1.4 - flow * 0.18);
    let w2 = noise2d(u * (freq * 1.8) + w1 * 1.3 - flow * 0.20, v * (freq * 2.2) + w1 * 1.1 + phase);
    let ripple = sin((u * 5.5 + v * 3.8 + w1 * 3.2) - flow * 1.4 + phase) * 0.5 + 0.5;
    return mix(w1 * 0.55 + w2 * 0.45, w2 * 0.55 + ripple * 0.45, select(0.28, 0.62, molten));
}

fn es_chrome_env(refl: vec3<f32>, mode: i32, t: f32, phase: f32) -> vec3<f32> {
    // Classic high-contrast studio chrome horizon reflection:
    // bright overhead softbox -> sharp dark horizon band -> warm reflective floor bounce
    let elev = clamp(refl.y + sin(refl.x * 2.4 + t * 0.45 + phase) * 0.14, -1.0, 1.0);
    let sky = smoothstep(-0.08, 0.52, -elev);
    let dHoriz = (elev - 0.04) * 6.5;
    let horizonDip = exp(-(dHoriz * dHoriz));
    let dSoft1 = (elev + 0.48) * 5.2;
    let softbox1 = exp(-(dSoft1 * dSoft1)) * (0.65 + 0.35 * cos(refl.x * 3.5 - t * 0.6 + phase));
    let dSoft2 = (elev - 0.56) * 4.4;
    let softbox2 = exp(-(dSoft2 * dSoft2)) * 0.55;
    let dStrip = (refl.x * 0.85 + refl.y * 0.55 - sin(t * 0.5 + phase) * 0.35) * 8.5;
    let stripGlint = exp(-(dStrip * dStrip));

    var brightCol = vec3<f32>(0.96, 0.98, 1.00);
    var midCol    = vec3<f32>(0.64, 0.69, 0.76);
    var darkCol   = vec3<f32>(0.11, 0.13, 0.17);
    var floorCol  = vec3<f32>(0.48, 0.50, 0.54);

    if (mode == 2) {
        // 24K Liquid Gold Chrome
        brightCol = vec3<f32>(1.00, 0.95, 0.72);
        midCol    = vec3<f32>(0.86, 0.68, 0.28);
        darkCol   = vec3<f32>(0.22, 0.13, 0.04);
        floorCol  = vec3<f32>(0.58, 0.42, 0.16);
    } else if (mode == 3) {
        // Iridescent Anodized Chrome
        let hue = (refl.x * 1.6 + refl.y * 1.9 + t * 0.35 + phase * 0.5) * 3.14159;
        let irid = 0.55 + 0.45 * cos(hue + vec3<f32>(0.0, 2.094, 4.188));
        brightCol = mix(vec3<f32>(0.96, 0.98, 1.00), irid * 1.15, 0.48);
        midCol    = mix(vec3<f32>(0.58, 0.66, 0.78), irid, 0.65);
        darkCol   = vec3<f32>(0.10, 0.11, 0.20);
        floorCol  = mix(vec3<f32>(0.42, 0.45, 0.58), irid * 0.75, 0.55);
    } else if (mode == 4) {
        // Dark Obsidian / Smoked Black Chrome
        brightCol = vec3<f32>(0.86, 0.90, 0.96);
        midCol    = vec3<f32>(0.24, 0.27, 0.32);
        darkCol   = vec3<f32>(0.03, 0.04, 0.06);
        floorCol  = vec3<f32>(0.15, 0.17, 0.21);
    }

    var env = mix(floorCol, midCol, sky);
    env = mix(env, darkCol, horizonDip * 0.88);
    env = mix(env, brightCol, clamp(softbox1 * 0.92 + softbox2 * 0.45 + stripGlint * 0.68, 0.0, 1.0));
    return clamp(env, vec3<f32>(0.0), vec3<f32>(1.0));
}

@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base0 = sample_scene(in.uv);
    let mode = i32(round(ufx.u0));
    let phase = ufx.card_index * 1.27;
    let t = ufx.time;
    let u = in.uv.x;
    let v = in.uv.y;
    let molten = (mode == 1);

    // 1. Live 3D Scene Light Direction
    let lRaw = vec3<f32>(ufx.light_dx, ufx.light_dy, max(ufx.light_dz, 0.28));
    let lDir = normalize(select(vec3<f32>(-0.48, -0.62, 0.62), lRaw, length(lRaw) > 0.01));

    // 2. Liquid Metal Wave Heightfield & Gradient
    let wEps: f32 = 0.012;
    let w0 = es_liquid_wave(u, v, t, phase, molten);
    let wR = es_liquid_wave(u + wEps, v, t, phase, molten);
    let wD = es_liquid_wave(u, v + wEps / 1.4, t, phase, molten);
    let waveNx = (w0 - wR) * select(2.6, 5.8, molten);
    let waveNy = (w0 - wD) * select(2.6, 5.8, molten);

    // Subtle liquid mercury refraction warp on Molten Mercury (anchored at borders)
    let edgeMask = smoothstep(0.0, 0.05, u) * smoothstep(0.0, 0.05, 1.0 - u) *
                   smoothstep(0.0, 0.04, v) * smoothstep(0.0, 0.04, 1.0 - v);
    let warpAmt = select(0.0022, 0.0115, molten) * edgeMask;
    let uv = in.uv + vec2<f32>(waveNx, waveNy / 1.4) * warpAmt;
    let cardCol = sample_scene(uv).rgb;

    // 3. Raised Embossed Metallic Relief from Card Artwork (Sobel on Ink/Luma)
    let tx = ufx.texel_x * 1.9;
    let ty = ufx.texel_y * 1.9;
    let iC = es_chrome_ink(uv);
    let iR = es_chrome_ink(uv + vec2<f32>( tx, 0.0));
    let iL = es_chrome_ink(uv + vec2<f32>(-tx, 0.0));
    let iD = es_chrome_ink(uv + vec2<f32>(0.0,  ty));
    let iU = es_chrome_ink(uv + vec2<f32>(0.0, -ty));
    let embNx = (iL - iR) * 2.6;
    let embNy = (iU - iD) * 2.6;
    let embEdge = clamp(length(vec2<f32>(embNx, embNy)), 0.0, 1.0);

    // Rounded chrome slab bevel around card perimeter
    let ax = abs(u - 0.5) * 2.0;
    let ay = abs(v - 0.5) * 2.0;
    let bx = smoothstep(0.91, 1.0, ax);
    let by = smoothstep(0.93, 1.0, ay);
    let bevelNx = sign(u - 0.5) * bx * 1.35;
    let bevelNy = sign(v - 0.5) * by * 1.35;

    // Combine surface normal: liquid undulations + stamped art emboss + beveled edge
    let N = normalize(vec3<f32>(
        waveNx * 0.45 + embNx * 0.85 + bevelNx + (u - 0.5) * 0.35,
        waveNy * 0.45 + embNy * 0.85 + bevelNy + (v - 0.5) * 0.35,
        1.0
    ));

    // 4. Mirror Studio Environment Reflection + Crisp Specular Glints
    let V = vec3<f32>(0.0, 0.0, 1.0);
    let R = reflect(-V, N);
    let envCol = es_chrome_env(R, mode, t, phase);

    let H = normalize(lDir + V);
    let specTight = pow(clamp(dot(N, H), 0.0, 1.0), 42.0);
    let specBroad = pow(clamp(dot(N, H), 0.0, 1.0), 10.0);
    let fresnel = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 3.0);

    // Subtle brushed/mirror micro-sheen
    let chromeBase = clamp(envCol * (0.86 + 0.24 * specBroad) + vec3<f32>(0.98, 0.99, 1.0) * (specTight * 0.65 + fresnel * 0.28), vec3<f32>(0.0), vec3<f32>(1.0));

    // 5. Metallic Enamel / Etched Ink Compositing (keeps all ranks, suits & court art super legible!)
    let cLuma = dot(cardCol, vec3<f32>(0.299, 0.587, 0.114));
    let cMax = max(cardCol.r, max(cardCol.g, cardCol.b));
    let cMin = min(cardCol.r, min(cardCol.g, cardCol.b));
    let cSat = cMax - cMin;
    let isDarkInk = (1.0 - smoothstep(0.10, 0.42, cLuma)) * (1.0 - smoothstep(0.06, 0.20, cSat));
    let isColorInk = smoothstep(0.10, 0.32, cSat);

    // Glossy metallic candy-enamel for red suits & colored court artwork
    let vividEnamel = clamp(mix(vec3<f32>(cLuma), cardCol, 1.32) * 1.08, vec3<f32>(0.0), vec3<f32>(1.0));
    let enamelLit = clamp(vividEnamel * (0.58 + 0.68 * dot(envCol, vec3<f32>(0.299, 0.587, 0.114))) + vec3<f32>(1.0) * specTight * 0.55, vec3<f32>(0.0), vec3<f32>(1.0));

    // Etched dark gunmetal for black suits (or bright etched silver on Obsidian Chrome!)
    var darkMetal = envCol * 0.20 + vec3<f32>(0.04, 0.05, 0.07) + vec3<f32>(0.85, 0.90, 0.98) * specTight * 0.42;
    if (mode == 4) {
        // On Obsidian Chrome, black pips gleam as bright brushed platinum-silver so they pop cleanly!
        darkMetal = clamp(envCol * 1.45 + vec3<f32>(0.52, 0.56, 0.64) + vec3<f32>(1.0) * specTight * 0.55, vec3<f32>(0.0), vec3<f32>(1.0));
    }

    var outRgb = chromeBase;
    outRgb = mix(outRgb, enamelLit, clamp(iC * isColorInk * 0.92, 0.0, 0.94));
    outRgb = mix(outRgb, darkMetal, clamp(iC * isDarkInk * 0.92, 0.0, 0.94));
    // Metallic rim catchlight along every embossed pip and card border
    let rimGlint = (embEdge * 0.34 + max(bx, by) * 0.28) * (0.45 + 0.55 * specBroad + specTight * 0.8);
    outRgb = clamp(outRgb + mix(vec3<f32>(0.92, 0.96, 1.0), envCol, 0.35) * rimGlint, vec3<f32>(0.0), vec3<f32>(1.0));

    return vec4<f32>(mix(base0.rgb, outRgb, clamp(ufx.intensity, 0.0, 1.0)), base0.a);
}
)";
    cardOnlyEffects_.push_back(std::move(chromeFx));

    // Built-in animated Glass Chrome (Forked from Liquid Chrome + Raised 3D Sculpted Glassy Chrome Relief on Card Contents!)
    PostFxDef glassChromeFx;
    glassChromeFx.id = "glass_chrome";
    glassChromeFx.name = "Glass Chrome";
    glassChromeFx.author = "Maddest Labs";
    glassChromeFx.description = "Mirror-polished liquid chrome with sculpted 3D raised glass-chrome relief across all pips, ranks, and card artwork";
    glassChromeFx.optionLabel = "Finish";
    glassChromeFx.gpuCost = "Low";
    glassChromeFx.supportsAnimation = true;
    glassChromeFx.options = {
        { "silver_glass",    "Silver Glass",     {0.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "molten_glass",    "Molten Glass",     {1.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "gold_crystal",    "24K Gold Crystal", {2.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "prismatic_glass", "Prismatic Chrome", {3.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "obsidian_glass",  "Obsidian Glass",   {4.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f }
    };
    glassChromeFx.wgslSource = eatsbits::eatscript::WgslShaderTranspiler::buildPostFxPreamble() + R"(
fn es_gc_height(uv: vec2<f32>) -> f32 {
    let c = sample_scene(uv).rgb;
    let luma = dot(c, vec3<f32>(0.299, 0.587, 0.114));
    let sat = max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b));
    let isPaper = smoothstep(0.68, 0.90, luma) * (1.0 - smoothstep(0.05, 0.16, sat));
    let ink = clamp(1.0 - isPaper, 0.0, 1.0);
    // Higher raised glass relief for bold ink & rich artwork, gentle bevel for midtones
    return ink * mix(0.65, 1.0, 1.0 - luma * 0.70);
}

fn es_gc_wave(u: f32, v: f32, t: f32, phase: f32, molten: bool) -> f32 {
    let flow = t * select(0.55, 1.05, molten);
    let freq = select(3.2, 4.6, molten);
    let w1 = noise2d(u * freq + phase + flow * 0.25, v * freq * 1.4 - flow * 0.18);
    let w2 = noise2d(u * (freq * 1.8) + w1 * 1.3 - flow * 0.20, v * (freq * 2.2) + w1 * 1.1 + phase);
    let ripple = sin((u * 5.5 + v * 3.8 + w1 * 3.2) - flow * 1.4 + phase) * 0.5 + 0.5;
    return mix(w1 * 0.55 + w2 * 0.45, w2 * 0.55 + ripple * 0.45, select(0.28, 0.62, molten));
}

fn es_gc_env(refl: vec3<f32>, mode: i32, t: f32, phase: f32) -> vec3<f32> {
    let elev = clamp(refl.y + sin(refl.x * 2.4 + t * 0.45 + phase) * 0.14, -1.0, 1.0);
    let sky = smoothstep(-0.08, 0.52, -elev);
    let dHoriz = (elev - 0.04) * 6.5;
    let horizonDip = exp(-(dHoriz * dHoriz));
    let dSoft1 = (elev + 0.48) * 5.2;
    let softbox1 = exp(-(dSoft1 * dSoft1)) * (0.65 + 0.35 * cos(refl.x * 3.5 - t * 0.6 + phase));
    let dSoft2 = (elev - 0.56) * 4.4;
    let softbox2 = exp(-(dSoft2 * dSoft2)) * 0.55;
    let dStrip = (refl.x * 0.85 + refl.y * 0.55 - sin(t * 0.5 + phase) * 0.35) * 8.5;
    let stripGlint = exp(-(dStrip * dStrip));

    var brightCol = vec3<f32>(0.97, 0.99, 1.00);
    var midCol    = vec3<f32>(0.65, 0.71, 0.79);
    var darkCol   = vec3<f32>(0.10, 0.13, 0.18);
    var floorCol  = vec3<f32>(0.48, 0.52, 0.57);

    if (mode == 2) {
        brightCol = vec3<f32>(1.00, 0.96, 0.76);
        midCol    = vec3<f32>(0.88, 0.70, 0.30);
        darkCol   = vec3<f32>(0.22, 0.13, 0.04);
        floorCol  = vec3<f32>(0.58, 0.43, 0.17);
    } else if (mode == 3) {
        let hue = (refl.x * 1.6 + refl.y * 1.9 + t * 0.35 + phase * 0.5) * 3.14159;
        let irid = 0.55 + 0.45 * cos(hue + vec3<f32>(0.0, 2.094, 4.188));
        brightCol = mix(vec3<f32>(0.97, 0.99, 1.00), irid * 1.15, 0.50);
        midCol    = mix(vec3<f32>(0.58, 0.68, 0.82), irid, 0.65);
        darkCol   = vec3<f32>(0.09, 0.11, 0.21);
        floorCol  = mix(vec3<f32>(0.42, 0.46, 0.60), irid * 0.75, 0.55);
    } else if (mode == 4) {
        brightCol = vec3<f32>(0.88, 0.92, 0.98);
        midCol    = vec3<f32>(0.24, 0.28, 0.34);
        darkCol   = vec3<f32>(0.03, 0.04, 0.06);
        floorCol  = vec3<f32>(0.15, 0.18, 0.23);
    }

    var env = mix(floorCol, midCol, sky);
    env = mix(env, darkCol, horizonDip * 0.88);
    env = mix(env, brightCol, clamp(softbox1 * 0.92 + softbox2 * 0.46 + stripGlint * 0.72, 0.0, 1.0));
    return clamp(env, vec3<f32>(0.0), vec3<f32>(1.0));
}

fn es_gc_dodge(base: vec3<f32>, blend: vec3<f32>) -> vec3<f32> {
    let denom = max(vec3<f32>(1.0) - clamp(blend, vec3<f32>(0.0), vec3<f32>(0.92)), vec3<f32>(0.08));
    return clamp(base / denom, vec3<f32>(0.0), vec3<f32>(1.0));
}

@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base0 = sample_scene(in.uv);
    let mode = i32(round(ufx.u0));
    let phase = ufx.card_index * 1.27;
    let t = ufx.time;
    let u = in.uv.x;
    let v = in.uv.y;
    let molten = (mode == 1);

    // 1. Live 3D Scene Light Direction (same convention as Wood Carving)
    let lRaw = vec3<f32>(ufx.light_dx, ufx.light_dy, max(ufx.light_dz, 0.26));
    let lDir = normalize(select(vec3<f32>(-0.52, -0.58, 0.63), lRaw, length(lRaw) > 0.01));

    // 2. Liquid Chrome Base Wave Field
    let wEps: f32 = 0.012;
    let w0 = es_gc_wave(u, v, t, phase, molten);
    let wR = es_gc_wave(u + wEps, v, t, phase, molten);
    let wD = es_gc_wave(u, v + wEps / 1.4, t, phase, molten);
    let waveNx = (w0 - wR) * select(2.2, 5.2, molten);
    let waveNy = (w0 - wD) * select(2.2, 5.2, molten);

    let edgeMask = smoothstep(0.0, 0.05, u) * smoothstep(0.0, 0.05, 1.0 - u) *
                   smoothstep(0.0, 0.04, v) * smoothstep(0.0, 0.04, 1.0 - v);
    let warpAmt = select(0.0018, 0.0095, molten) * edgeMask;
    let uv = in.uv + vec2<f32>(waveNx, waveNy / 1.4) * warpAmt;

    // 3. 5-Tap Soft-Beveled RAISED 3D Glass Relief Heightfield (fast cross Sobel: convex upward!)
    let tx = ufx.texel_x * 2.5;
    let ty = ufx.texel_y * 2.5;
    let hC  = es_gc_height(uv);
    let hR  = es_gc_height(uv + vec2<f32>( tx, 0.0));
    let hL  = es_gc_height(uv + vec2<f32>(-tx, 0.0));
    let hD  = es_gc_height(uv + vec2<f32>(0.0,  ty));
    let hU  = es_gc_height(uv + vec2<f32>(0.0, -ty));

    let reliefH = (hC * 2.0 + hR + hL + hD + hU) / 6.0;
    // Outward convex normal: left bevel (hR > hL) faces -X; top bevel (hD > hU) faces -Y (catches top-left light!)
    let gx = -(hR - hL) * 1.25;
    let gy = -(hD - hU) * 1.25;
    let bevelSlope = clamp(length(vec2<f32>(gx, gy)), 0.0, 1.0);

    // Subtle cast contact shadow on the chrome slab right beside the shadowed side of each raised glass pip
    let shadowUv = uv + vec2<f32>(lDir.x * ufx.texel_x * 4.2, lDir.y * ufx.texel_y * 4.2);
    let castShadow = clamp((es_gc_height(shadowUv) - hC) * 0.72, 0.0, 0.52);

    // Rounded chrome slab bevel around card perimeter
    let ax = abs(u - 0.5) * 2.0;
    let ay = abs(v - 0.5) * 2.0;
    let bx = smoothstep(0.91, 1.0, ax);
    let by = smoothstep(0.93, 1.0, ay);
    let rimNx = sign(u - 0.5) * bx * 1.30;
    let rimNy = sign(v - 0.5) * by * 1.30;

    // 4. Separate Normals for Chrome Substrate vs Sculpted Raised Glass Dome
    let V = vec3<f32>(0.0, 0.0, 1.0);
    let H = normalize(lDir + V);

    let baseN = normalize(vec3<f32>(
        waveNx * 0.42 + rimNx + (u - 0.5) * 0.32,
        waveNy * 0.42 + rimNy + (v - 0.5) * 0.32,
        1.0
    ));
    let glassN = normalize(vec3<f32>(
        gx * 3.4 + waveNx * 0.25 + rimNx + (u - 0.5) * 0.22,
        gy * 3.4 + waveNy * 0.25 + rimNy + (v - 0.5) * 0.22,
        0.62
    ));

    // Mirror Chrome Slab Reflection
    let baseEnv = es_gc_env(reflect(-V, baseN), mode, t, phase);
    let baseSpec = pow(clamp(dot(baseN, H), 0.0, 1.0), 36.0);
    let baseBroad = pow(clamp(dot(baseN, H), 0.0, 1.0), 10.0);
    var chromeSlab = clamp(baseEnv * (0.85 + 0.22 * baseBroad) + vec3<f32>(0.97, 0.99, 1.0) * baseSpec * 0.55, vec3<f32>(0.0), vec3<f32>(1.0));
    chromeSlab = chromeSlab * (1.0 - castShadow * 0.55);

    // 5. Raised Glassy-Chrome Relief on Card Contents (Refraction + Dispersion + Mirror Dome + Specular Bevel!)
    let refrPull = vec2<f32>(gx, gy / 1.4) * (0.0068 * reliefH * edgeMask);
    let dispAmt = select(0.0020, 0.0044, mode == 3) * (bevelSlope + 0.25) * edgeMask;
    let dispVec = vec2<f32>(gx, gy / 1.4) * dispAmt;
    let rr = sample_scene(uv + refrPull + dispVec).r;
    let rg = sample_scene(uv + refrPull).g;
    let rb = sample_scene(uv + refrPull - dispVec).b;
    let cardCol = vec3<f32>(rr, rg, rb);

    let glassEnv = es_gc_env(reflect(-V, glassN), mode, t, phase);
    let glassNdl = dot(glassN, lDir);
    let glassSpecTight = pow(clamp(dot(glassN, H), 0.0, 1.0), 48.0);
    let glassSpecBroad = pow(clamp(dot(glassN, H), 0.0, 1.0), 12.0);
    let glassFresnel = pow(1.0 - clamp(dot(glassN, V), 0.0, 1.0), 2.2);

    // Optical glass body tint from card artwork (ruby crystal for red suits, smoked liquid mercury for black suits, jewel glass for court art)
    let cLuma = dot(cardCol, vec3<f32>(0.299, 0.587, 0.114));
    let cMax = max(cardCol.r, max(cardCol.g, cardCol.b));
    let cMin = min(cardCol.r, min(cardCol.g, cardCol.b));
    let cSat = cMax - cMin;
    let isColorArt = smoothstep(0.09, 0.30, cSat);

    let jewelTint = clamp(mix(vec3<f32>(cLuma), cardCol, 1.38) * 1.12, vec3<f32>(0.0), vec3<f32>(1.0));
    // Translucent smoked-mercury glass for black suits (or gleaming frosted platinum-crystal on Obsidian Glass!)
    var monoGlassTint = vec3<f32>(0.22, 0.27, 0.34);
    if (mode == 2) { monoGlassTint = vec3<f32>(0.30, 0.23, 0.12); }
    if (mode == 4) { monoGlassTint = vec3<f32>(0.76, 0.82, 0.90); }
    let bodyTint = mix(monoGlassTint, jewelTint, isColorArt);

    // Internal glassy transmission + curved chrome reflection + raised 3D directional bevel shading
    let bevelShade = clamp(0.66 + 0.52 * glassNdl, 0.38, 1.24);
    var glassBody = bodyTint * mix(vec3<f32>(0.55), glassEnv * 1.22, 0.68) * bevelShade;
    // Mirror-chrome Fresnel reflection coating over the curved glass dome
    let fresnelMix = clamp(0.22 + glassFresnel * 0.62 + bevelSlope * 0.18, 0.0, 0.86);
    glassBody = mix(glassBody, glassEnv, fresnelMix * select(0.72, 0.84, mode == 3));
    // Internal luminous glass caustic glow (Color Dodge) on the lit bevel & dome crown
    let causticGlow = clamp(glassEnv * (glassSpecBroad * 0.42 + max(glassNdl, 0.0) * bevelSlope * 0.48), vec3<f32>(0.0), vec3<f32>(0.55));
    glassBody = es_gc_dodge(glassBody, causticGlow);
    // Razor-sharp liquid-glass specular catchlights on the raised top-left bevel
    glassBody = clamp(glassBody + vec3<f32>(0.98, 0.99, 1.0) * (glassSpecTight * 0.88 + glassFresnel * bevelSlope * 0.32), vec3<f32>(0.0), vec3<f32>(1.0));

    // Composite raised 3D glass-chrome relief seamlessly onto the liquid chrome slab
    let reliefMask = smoothstep(0.06, 0.32, reliefH);
    var outRgb = mix(chromeSlab, glassBody, reliefMask);
    // Crisp specular edge glint along the outer card bevel too
    let outerGlint = max(bx, by) * (0.28 + baseBroad * 0.35 + baseSpec * 0.65);
    outRgb = clamp(outRgb + mix(vec3<f32>(0.94, 0.98, 1.0), baseEnv, 0.35) * outerGlint, vec3<f32>(0.0), vec3<f32>(1.0));

    return vec4<f32>(mix(base0.rgb, outRgb, clamp(ufx.intensity, 0.0, 1.0)), base0.a);
}
)";
    cardOnlyEffects_.push_back(std::move(glassChromeFx));

    // Built-in animated Watercolor (Cold-Press Cotton Paper + Painterly Wet-on-Wet Distortion + Capillary Edge Pooling)
    PostFxDef watercolorFx;
    watercolorFx.id = "watercolor";
    watercolorFx.name = "Watercolor";
    watercolorFx.author = "Maddest Labs";
    watercolorFx.description = "Hand-painted watercolor washes on cold-press cotton paper with painterly brush wobble, wet-on-wet pigment bleeds, and dark capillary edges";
    watercolorFx.optionLabel = "Wash";
    watercolorFx.gpuCost = "Low";
    watercolorFx.supportsAnimation = true;
    watercolorFx.options = {
        { "classic_wash",     "Classic Wash",     {0.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "wet_bloom",        "Wet-on-Wet Bloom", {1.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "sumi_ink",         "Ink & Wash",       {2.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "botanical_pastel", "Pastel Gouache",   {3.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f }
    };
    watercolorFx.wgslSource = eatsbits::eatscript::WgslShaderTranspiler::buildPostFxPreamble() + R"(
@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base0 = sample_scene(in.uv);
    let mode = i32(round(ufx.u0));
    let seedOff = ufx.card_index * 1.93;
    let t = ufx.time;
    let u = in.uv.x;
    let v = in.uv.y;

    let isAnim = t > 0.0001;
    // Slow, hypnotic living watercolor drift when Animate Style is On (static t=0 stays untouched!)
    let flowX = select(0.0, t * 0.24 + sin(t * 0.38 + seedOff) * 0.32, isAnim);
    let flowY = select(0.0, t * 0.18 + cos(t * 0.31 + seedOff * 1.2) * 0.28, isAnim);
    let fiberDriftX = select(0.0, sin(t * 0.45 + seedOff * 0.8) * 0.45, isAnim);
    let fiberDriftY = select(0.0, cos(t * 0.39 + seedOff * 1.4) * 0.45, isAnim);
    let animBloom = select(1.0, 0.86 + 0.30 * (0.5 + 0.5 * sin(t * 0.58 + seedOff * 1.3)), isAnim);

    // 1. Cold-Press Cotton Paper Substrate + Subtle Painted Background Wash Clouds (fast single-octave noise)
    let ax = u * 2.0 + seedOff * 0.27;
    let ay = v * 2.8 + seedOff * 0.19;
    let paperMacro = noise2d(ax * 2.4 + 1.4, ay * 2.4 + 5.2);
    let paperTooth = noise2d(ax * 24.0 + 7.1, ay * 24.0 + 3.8);
    let paperFine  = noise2d(ax * 58.0 + 13.7, ay * 58.0 + 9.4);
    let paperGrain = (es_hash12(vec2<f32>(u * ufx.width, v * ufx.height)) - 0.5) * 0.032;
    let paperH = clamp(paperTooth * 0.55 + paperFine * 0.35 + paperMacro * 0.10, 0.0, 1.0);

    var paperCol = vec3<f32>(0.96, 0.935, 0.875); // Warm cold-press cotton
    let bgWashWarm = noise2d(ax * 1.9 + 4.1 + flowX * 0.45, ay * 1.9 + 9.3 + flowY * 0.35);
    let bgWashCool = clamp((1.0 - bgWashWarm) * 0.55 + paperMacro * 0.45, 0.0, 1.0);
    if (mode == 2) {
        paperCol = vec3<f32>(0.935, 0.900, 0.820); // Handmade rice / washi paper
    } else if (mode == 3) {
        paperCol = vec3<f32>(0.975, 0.955, 0.910); // Sunlit sketchbook stock
        paperCol = mix(paperCol, vec3<f32>(0.92, 0.95, 0.96), smoothstep(0.48, 0.82, bgWashCool) * 0.28);
    } else {
        // Faint warm ochre & cool pale-blue atmospheric wash clouds in the background paper
        paperCol = mix(paperCol, vec3<f32>(0.95, 0.89, 0.78), smoothstep(0.46, 0.82, bgWashWarm) * 0.32);
        paperCol = mix(paperCol, vec3<f32>(0.88, 0.91, 0.94), smoothstep(0.52, 0.85, bgWashCool) * 0.22);
    }
    let toothShade = 0.89 + 0.19 * paperH + paperGrain;
    paperCol = clamp(paperCol * toothShade, vec3<f32>(0.0), vec3<f32>(1.0));

    // 2. Expressive Hand-Painted Brush Wobble + Paper-Fiber Edge Fraying on Card Contents!
    let edgeMask = smoothstep(0.0, 0.035, u) * smoothstep(0.0, 0.035, 1.0 - u) *
                   smoothstep(0.0, 0.025, v) * smoothstep(0.0, 0.025, 1.0 - v);
    let macroWX = (noise2d(ax * 4.6 + flowX + 3.1, ay * 4.6 + flowY * 0.6 + 8.7) - 0.5) * 2.0;
    let macroWY = (noise2d(ax * 4.6 - flowX * 0.6 + 11.4, ay * 4.6 + flowY + 2.3) - 0.5) * 2.0;
    let fiberN  = noise2d(ax * 19.0 + fiberDriftX + 5.7, ay * 19.0 + fiberDriftY + 1.9);
    let fiberWX = (fiberN - 0.5) * 2.0;
    let fiberWY = (paperTooth - 0.5) * 2.0;

    let macroAmt = select(0.0115, 0.0165, mode == 1) * edgeMask;
    let fiberAmt = select(0.0042, 0.0060, mode == 1) * edgeMask;
    let wUv = in.uv + vec2<f32>(macroWX * macroAmt + fiberWX * fiberAmt,
                                (macroWY * macroAmt + fiberWY * fiberAmt) / 1.4);

    // 3. Fast 5-Tap Multi-Ring Wet-on-Wet Pigment Bleed (softly feathers & spreads card art into wet paper)
    let r1 = select(0.0085, 0.0135, mode == 1) * animBloom;
    let r2 = r1 * 1.75;
    let c0 = sample_scene(wUv).rgb;
    let c1 = sample_scene(wUv + vec2<f32>( r1,  r1 * 0.30)).rgb;
    let c2 = sample_scene(wUv + vec2<f32>(-r1, -r1 * 0.30)).rgb;
    let c3 = sample_scene(wUv + vec2<f32>( r2 * 0.36, -r2 * 0.72)).rgb;
    let c4 = sample_scene(wUv + vec2<f32>(-r2 * 0.36,  r2 * 0.72)).rgb;

    let tightWash = (c0 * 1.8 + c1 + c2) / 3.8;
    let wideWash  = (tightWash * 2.0 + c3 + c4) / 4.0;
    // Pigment-bleed min-bias lets rich color softly feather outward into adjacent damp paper
    let bleedMin = min(min(c1, c2), min(c3, c4));
    let wetSpread = mix(wideWash, min(tightWash, mix(wideWash, bleedMin, 0.45)), select(0.28, 0.42, mode == 1));

    // Blend warped core with wet-on-wet spread so pips & court art genuinely look painted, not vector-stamped
    var paintRgb = mix(wetSpread, c0, select(0.28, 0.16, mode == 1));

    // 4. Translucent Watercolor Interior Lift + Dramatic Capillary Dark-Edge Pooling ("Backrun Ring"!)
    let lCore = dot(c0, vec3<f32>(0.299, 0.587, 0.114));
    let lWide = dot(wideWash, vec3<f32>(0.299, 0.587, 0.114));
    let lPaint = dot(paintRgb, vec3<f32>(0.299, 0.587, 0.114));
    let pigmentMask = clamp(1.0 - smoothstep(0.62, 0.92, lPaint), 0.0, 1.0);

    // Capillary dark rim where pigment meets drying paper edge
    let edgePool = clamp((lWide - lCore) * 3.8, 0.0, 1.0);
    // Outward translucent bleed halo where pigment feathers onto wet paper
    let haloBleed = clamp((lCore - lWide) * 2.8, 0.0, 1.0);

    // Real watercolor is slightly lighter/mottled in the center of a wash (reuses animated noise with zero extra fbm cost!)
    let washPuddle = clamp(bgWashWarm * 0.55 + (0.5 + 0.5 * macroWX) * 0.30 + fiberN * 0.15, 0.0, 1.0);
    let interiorLift = pigmentMask * (1.0 - edgePool) * (0.14 + 0.22 * washPuddle);
    // Subtle dry-brush cotton-paper peaks peeking through painted strokes
    let drySkip = smoothstep(0.68, 0.92, paperH) * pigmentMask * (1.0 - edgePool * 0.7) * 0.24;
    // Pigment granulation settling into the valleys of the cold-press paper
    let granulate = (1.0 - paperH) * pigmentMask * 0.34;

    // 5. Style-Specific Watercolor Palette & Wash Grading
    if (mode == 2) {
        // Ink & Wash (Sumi-e): charcoal-indigo sumi washes + vermilion seal-red accents
        let pL = dot(paintRgb, vec3<f32>(0.299, 0.587, 0.114));
        let redExcess = paintRgb.r - max(paintRgb.g, paintRgb.b);
        let redPop = smoothstep(0.09, 0.30, redExcess);
        let sumiTint = vec3<f32>(pL * 0.92, pL * 0.95, min(1.0, pL * 1.04 + 0.02));
        let vermilion = vec3<f32>(min(1.0, paintRgb.r * 1.12 + 0.04), paintRgb.g * 0.68, paintRgb.b * 0.58);
        paintRgb = mix(sumiTint, vermilion, redPop * 0.92);
    } else if (mode == 3) {
        // Pastel Gouache: lifted, luminous botanical sketchbook hues
        let pL = dot(paintRgb, vec3<f32>(0.299, 0.587, 0.114));
        paintRgb = mix(vec3<f32>(pL), paintRgb, 1.32);
        paintRgb = mix(paintRgb, vec3<f32>(0.98, 0.96, 0.92), 0.18);
    } else {
        // Classic Wash / Wet-on-Wet: luminous translucent watercolor chroma
        let pL = dot(paintRgb, vec3<f32>(0.299, 0.587, 0.114));
        paintRgb = mix(vec3<f32>(pL), paintRgb, select(1.28, 1.22, mode == 1));
    }

    // Lift translucent wash interior toward paper & dry-brush peaks, then stamp dark capillary edge ring!
    paintRgb = mix(paintRgb, vec3<f32>(0.96, 0.94, 0.90), clamp(interiorLift + drySkip, 0.0, 0.42));
    let poolStrength = select(0.52, 0.58, mode == 1);
    paintRgb = paintRgb * clamp(1.0 - edgePool * poolStrength - granulate, 0.42, 1.08);
    // Boost chroma right along the pooled drying edge for authentic watercolor pigment concentration
    let poolL = dot(paintRgb, vec3<f32>(0.299, 0.587, 0.114));
    paintRgb = clamp(mix(vec3<f32>(poolL), paintRgb, 1.0 + edgePool * 0.45), vec3<f32>(0.0), vec3<f32>(1.0));
    // Soft wet pigment halo bleeding out into damp paper
    paintRgb = mix(paintRgb, wideWash * 0.94, haloBleed * select(0.42, 0.60, mode == 1));

    // 6. Physical Translucent Watercolor Multiply onto Cold-Press Cotton Paper
    var outRgb = clamp(paintRgb * paperCol * 1.04, vec3<f32>(0.0), vec3<f32>(1.0));

    // Soft hand-painted wash vignette near card corners
    let rad2 = dot(in.uv - vec2<f32>(0.5), in.uv - vec2<f32>(0.5));
    let cornerWash = smoothstep(0.16, 0.52, rad2) * (0.45 + 0.55 * paperMacro);
    outRgb = outRgb * (1.0 - cornerWash * 0.11);

    return vec4<f32>(mix(base0.rgb, outRgb, clamp(ufx.intensity, 0.0, 1.0)), base0.a);
}
)";
    cardOnlyEffects_.push_back(std::move(watercolorFx));

    // Built-in animated Raindrops (Top-Down Falling Impacts, Damped Wobble, Metaball Coalescing & Dissipation!)
    PostFxDef rainFx;
    rainFx.id = "raindrops";
    rainFx.name = "Raindrops";
    rainFx.author = "Maddest Labs";
    rainFx.description = "Top-down raindrops falling onto the card with impact splash ripples, damped wobble, surface-tension merging, and gradual dissipation";
    rainFx.optionLabel = "Rain";
    rainFx.gpuCost = "Low";
    rainFx.supportsAnimation = true;
    rainFx.options = {
        { "obsidian_beads", "Glossy Beads",   {0.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "misty_glass",    "Misty Rain",     {1.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "heavy_downpour", "Heavy Downpour", {2.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f },
        { "neon_rain",      "Neon Night Rain",{3.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f }
    };
    rainFx.wgslSource = eatsbits::eatscript::WgslShaderTranspiler::buildPostFxPreamble() + R"(
// Analytical top-down raindrop field using a 3x3 Voronoi metaball neighborhood (zero fbm/noise2d!)
// Calm, sparse droplets fall from above, wobble on impact, coalesce via metaball surface tension,
// cast a directional shadow away from the live table light, and gently dissipate over time.
// Returns vec4(normalX, normalY, dropMask, shadowOrClear)
// Note: packs castShadow into .a (or wetClear when misty); we return shadow separately via helper.
struct EsRainEval {
    nx: f32,
    ny: f32,
    mask: f32,
    edge: f32,
    shadow: f32,
    wetClear: f32,
};

fn es_topdown_rain(uv: vec2<f32>, scaleX: f32, t: f32, seed: f32, rate: f32, density: f32, lDirXY: vec2<f32>) -> EsRainEval {
    let pGrid = vec2<f32>(uv.x * scaleX, uv.y * (scaleX * 1.4));
    let cellBase = floor(pGrid);
    let fBase = fract(pGrid);

    var metaField: f32 = 0.0;
    var metaGx: f32 = 0.0;
    var metaGy: f32 = 0.0;
    var rippleGx: f32 = 0.0;
    var rippleGy: f32 = 0.0;
    var shadowAcc: f32 = 0.0;
    var wetClear: f32 = 0.0;

    for (var dy: i32 = -1; dy <= 1; dy = dy + 1) {
        for (var dx: i32 = -1; dx <= 1; dx = dx + 1) {
            let nb = vec2<f32>(f32(dx), f32(dy));
            let cell = cellBase + nb;

            // Calm staggered lifecycle so drops linger peacefully before gently dissipating
            let phase = es_hash12(cell + vec2<f32>(seed, 7.13));
            let lifeTime = t * rate + phase * 10.0;
            let cycle = floor(lifeTime);
            let age = fract(lifeTime);

            let hSeed = cell + vec2<f32>(cycle * 19.37 + seed, cycle * 31.71 + 3.1);
            let hPres = es_hash12(hSeed);
            if (hPres > density) {
                continue;
            }
            let hx = es_hash12(hSeed + vec2<f32>(11.7, 23.4));
            let hy = es_hash12(hSeed + vec2<f32>(37.1, 5.9));
            let hSize = es_hash12(hSeed + vec2<f32>(53.3, 17.2));

            let dropPos = nb + vec2<f32>(0.20 + hx * 0.60, 0.20 + hy * 0.60);
            let diff = fBase - dropPos;
            let dist = length(diff);
            let dir = diff / max(dist, 0.0005);

            // 1. Lifecycle Envelope: crisp landing -> calm resting bead -> slow smooth dissipation
            let appear = smoothstep(0.0, 0.04, age);
            let dissipate = 1.0 - smoothstep(0.74, 0.99, age);
            let lifeEnv = appear * dissipate;
            if (lifeEnv <= 0.001) {
                continue;
            }

            // 2. Damped Surface-Tension Wobble right after impact
            let ang = atan2(diff.y, diff.x);
            let damp = exp(-age * 11.0);
            let wobbleOsc = sin(age * 44.0 + hSize * 6.283185) * damp;
            let shapeWobble = 1.0 + wobbleOsc * (0.18 * cos(2.0 * ang + hx * 6.28) + 0.08 * sin(3.0 * ang + hy * 6.28));
            let radPulse = 1.0 + wobbleOsc * 0.10;

            // Mix of medium beads and occasional larger hero droplets (like real spray on PVC!)
            let sizeCurve = hSize * hSize;
            let baseR = (0.17 + sizeCurve * 0.30) * (0.55 + 0.45 * lifeEnv) * radPulse;
            let effR = baseR * shapeWobble;

            // 3. Smooth Hemispherical Metaball Potential + Analytic Gradient (coalescing puddles!)
            if (dist < effR) {
                let q = 1.0 - dist / max(effR, 0.001);
                let pot = q * q * lifeEnv;
                metaField = metaField + pot;
                let dPot = (2.0 * q / max(effR, 0.001)) * lifeEnv;
                metaGx = metaGx + dir.x * dPot;
                metaGy = metaGy + dir.y * dPot;
                wetClear = max(wetClear, smoothstep(effR * 1.15, effR * 0.35, dist) * lifeEnv);
            }

            // 4. Directional Cast Contact Shadow projected away from the live table light source!
            let shDiff = diff + lDirXY * (baseR * 0.30);
            let shDist = length(shDiff);
            if (shDist < baseR * 1.08) {
                let sh = smoothstep(baseR * 1.08, baseR * 0.42, shDist) * lifeEnv * (0.45 + 0.55 * sizeCurve);
                shadowAcc = max(shadowAcc, sh);
            }

            // 5. Subtle Expanding Impact Splash Ripple Ring (briefly radiates & wobbles neighbors on impact)
            if (age < 0.22) {
                let ripProg = age / 0.22;
                let ripR = baseR * 0.70 + ripProg * (0.48 + sizeCurve * 0.22);
                let ripW = 0.075 + ripProg * 0.05;
                let dRing = (dist - ripR) / ripW;
                let ringEnv = exp(-(dRing * dRing)) * (1.0 - ripProg) * (1.0 - ripProg);
                let ringSlope = -dRing * ringEnv * 0.52;
                rippleGx = rippleGx + dir.x * ringSlope;
                rippleGy = rippleGy + dir.y * ringSlope;
                wetClear = max(wetClear, ringEnv * 0.45);
            }
        }
    }

    // Crisp liquid surface-tension edge threshold + steep spherical rim curve
    let dropMask = smoothstep(0.15, 0.28, metaField);
    // Edge proximity inside the droplet (0 at crown, 1 at steep outer meniscus wall)
    let edgeCurve = clamp(1.0 - smoothstep(0.18, 0.72, metaField), 0.0, 1.0) * dropMask;
    let nx = metaGx * 0.48 * dropMask + rippleGx * (0.48 + 0.52 * dropMask);
    let ny = metaGy * 0.48 * dropMask + rippleGy * (0.48 + 0.52 * dropMask);

    var out: EsRainEval;
    out.nx = nx;
    out.ny = ny;
    out.mask = dropMask;
    out.edge = edgeCurve;
    out.shadow = shadowAcc * (1.0 - dropMask * 0.92);
    out.wetClear = clamp(max(wetClear, dropMask), 0.0, 1.0);
    return out;
}

// Sparse, crisp clinging micro-droplets between major raindrop impacts (zero noise!)
fn es_rain_micro_beads(uv: vec2<f32>, scaleX: f32, t: f32, seed: f32, density: f32, lDirXY: vec2<f32>) -> vec4<f32> {
    let pGrid = vec2<f32>(uv.x * scaleX, uv.y * (scaleX * 1.4));
    let cell = floor(pGrid);
    let f = fract(pGrid);

    let phase = es_hash12(cell + vec2<f32>(seed, 17.3));
    let life = t * 0.07 + phase * 8.0;
    let cyc = floor(life);
    let age = fract(life);

    let hs = cell + vec2<f32>(cyc * 13.7 + seed, cyc * 29.1);
    let h1 = es_hash12(hs);
    if (h1 > density) {
        return vec4<f32>(0.0);
    }
    let hx = es_hash12(hs + vec2<f32>(7.1, 41.3));
    let hy = es_hash12(hs + vec2<f32>(23.9, 11.2));
    let env = smoothstep(0.0, 0.06, age) * (1.0 - smoothstep(0.75, 0.99, age));

    let diff = f - vec2<f32>(0.24 + hx * 0.52, 0.24 + hy * 0.52);
    let r = (0.11 + h1 * 0.14) * env;
    let dist = length(diff);
    let mask = smoothstep(r, r * 0.22, dist);
    let nrm = (diff / max(r, 0.001)) * mask;
    let shDist = length(diff + lDirXY * (r * 0.34));
    let sh = smoothstep(r * 1.12, r * 0.40, shDist) * env * (1.0 - mask * 0.90) * 0.55;
    return vec4<f32>(nrm.x, nrm.y, mask, sh);
}

@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base0 = sample_scene(in.uv);
    let mode = i32(round(ufx.u0));
    let seed = ufx.card_index * 3.17 + 1.5;
    let t = ufx.time;
    let u = in.uv.x;
    let v = in.uv.y;

    // 1. Live 3D Table Light Direction (from BatchRenderer2D::globalLight_ — drives speculars, caustics & cast shadows!)
    let lRaw = vec3<f32>(ufx.light_dx, ufx.light_dy, max(ufx.light_dz, 0.26));
    let lDir = normalize(select(vec3<f32>(-0.52, -0.58, 0.62), lRaw, length(lRaw) > 0.01));

    // 2. Calm, Sparse Top-Down Raindrop Layer (~1/3 previous count) + Delicate Micro-Beads
    let heavy = (mode == 2);
    let rate = select(0.14, 0.26, heavy);
    let rMain = es_topdown_rain(in.uv, select(3.7, 4.9, heavy), t, seed, rate, select(0.32, 0.54, heavy), lDir.xy);
    let rFine = es_rain_micro_beads(in.uv + vec2<f32>(0.29, 0.17), select(11.5, 14.5, heavy), t, seed + 23.1, select(0.24, 0.42, heavy), lDir.xy);

    let fineWeight = 1.0 - rMain.mask * 0.92;
    let dropNx = rMain.nx + rFine.x * 0.58 * fineWeight;
    let dropNy = rMain.ny + rFine.y * 0.58 * fineWeight;
    let dropMask = clamp(max(rMain.mask, rFine.z * fineWeight), 0.0, 1.0);
    let edgeCurve = clamp(max(rMain.edge, length(rFine.xy) * rFine.z * fineWeight), 0.0, 1.0);
    let castShadow = clamp(max(rMain.shadow, rFine.w * fineWeight), 0.0, 0.72);
    let wetClear = clamp(max(rMain.wetClear, rFine.z), 0.0, 1.0);
    let slopeMag = clamp(length(vec2<f32>(dropNx, dropNy)), 0.0, 1.0);

    // 3. Real Convex-Lens Refraction (water beads visibly magnify & bend card pips/diamonds underneath!)
    let edgeMask = smoothstep(0.0, 0.025, u) * smoothstep(0.0, 0.025, 1.0 - u) *
                   smoothstep(0.0, 0.020, v) * smoothstep(0.0, 0.020, 1.0 - v);
    let refractStr = select(0.032, 0.040, heavy) * edgeMask;
    let refrUv = in.uv - vec2<f32>(dropNx, dropNy / 1.4) * refractStr;
    var col = sample_scene(refrUv).rgb;

    // Mode 1 (Misty Rain): soft 4-tap condensation fog on dry areas, cleared where raindrops splash & pool!
    if (mode == 1) {
        let fogAmt = clamp((1.0 - wetClear) * 0.74, 0.0, 0.78);
        if (fogAmt > 0.01) {
            let br: f32 = 0.0085;
            let f1 = sample_scene(in.uv + vec2<f32>( br,  br * 0.5)).rgb;
            let f2 = sample_scene(in.uv + vec2<f32>(-br, -br * 0.5)).rgb;
            let f3 = sample_scene(in.uv + vec2<f32>( br * 0.5, -br * 0.7)).rgb;
            let f4 = sample_scene(in.uv + vec2<f32>(-br * 0.5,  br * 0.7)).rgb;
            let mistCol = (col + f1 + f2 + f3 + f4) * 0.20;
            let veiled = mix(mistCol, vec3<f32>(0.76, 0.82, 0.88), 0.14);
            col = mix(col, veiled, fogAmt);
        }
    }

    // 4. Photorealistic Hemispherical Water Dome Optics (driven directly by the live table light source!)
    // Steep outer meniscus wall bends light strongly -> crisp dark TIR rim + pinpoint specular + glowing exit caustic!
    let nz = sqrt(max(0.06, 1.0 - min(slopeMag * slopeMag * 0.72, 0.94)));
    let N = normalize(vec3<f32>(dropNx * 1.35, dropNy * 1.35, nz));
    let V = vec3<f32>(0.0, 0.0, 1.0);
    let H = normalize(lDir + V);

    let ndl = dot(N, lDir);
    let activeWater = clamp(max(dropMask, slopeMag * 1.15), 0.0, 1.0);

    // A. Grounded directional cast shadow on the card surface away from the light source
    col = col * (1.0 - castShadow * 0.54);

    // B. Crisp Dark Total-Internal-Reflection (TIR) Outer Rim around each hemispherical bead
    //    (gives dark glossy water beads that unmistakable photorealistic glass-bead outline!)
    let tirRim = smoothstep(0.32, 0.95, edgeCurve) * dropMask;
    let rimDark = tirRim * clamp(0.58 + ndl * 0.36, 0.25, 0.92) * 0.58;
    col = col * (1.0 - rimDark);

    // C. Pinpoint Razor-Sharp Specular Highlight facing the live table light source
    let specPin   = pow(clamp(dot(N, H), 0.0, 1.0), 140.0) * activeWater;
    let specTight = pow(clamp(dot(N, H), 0.0, 1.0), 36.0)  * activeWater;
    let fresnel   = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 2.8) * dropMask;

    // D. Focused Refracted Internal Caustic Crescent on the OPPOSITE side from the light!
    //    (Picks up the refracted color of pips/diamonds underneath — e.g. glowing cyan on blue, crimson on red, silver on obsidian!)
    let exitArc = pow(clamp(-ndl, 0.0, 1.0), 2.2) * smoothstep(0.18, 0.88, edgeCurve) * dropMask;
    let focusedTint = clamp(mix(vec3<f32>(0.78, 0.86, 0.95), col * 1.95 + vec3<f32>(0.16), 0.72), vec3<f32>(0.0), vec3<f32>(1.0));

    var specCol = vec3<f32>(0.97, 0.99, 1.00);
    var causticCol = focusedTint;

    if (mode == 3) {
        // Neon Night Rain: cool midnight sheen + electric cyan/magenta glints on droplets & ripples!
        col = col * vec3<f32>(0.90, 0.95, 1.04);
        let neonMix = clamp(0.5 + dropNx * 0.90, 0.0, 1.0);
        specCol = mix(vec3<f32>(0.35, 0.92, 1.00), vec3<f32>(1.00, 0.42, 0.90), neonMix);
        causticCol = mix(focusedTint, mix(vec3<f32>(0.95, 0.35, 0.85), vec3<f32>(0.25, 0.88, 1.00), neonMix), 0.65);
    }

    let glint = specCol * (specPin * 1.15 + specTight * 0.22 + fresnel * 0.24)
              + causticCol * (exitArc * 0.78);
    let outRgb = clamp(col + glint, vec3<f32>(0.0), vec3<f32>(1.0));

    return vec4<f32>(mix(base0.rgb, outRgb, clamp(ufx.intensity, 0.0, 1.0)), base0.a);
}
)";
    cardOnlyEffects_.push_back(std::move(rainFx));
}

std::vector<const PostFxDef*> PostFxSystem::availableCardStyles() {
    (void)availableEffects();
    ensureCardBuiltins();
    std::vector<const PostFxDef*> out;
    if (!effects_.empty()) {
        out.push_back(&effects_[0]); // "none"
    }
    for (const auto& c : cardOnlyEffects_) {
        out.push_back(&c);
    }
    for (size_t i = 1; i < effects_.size(); ++i) {
        const auto& e = effects_[i];
        // Skip screen-space geometric warp / depth-of-field shaders that don't make sense per-card
        if (!e.mouseWarp.empty() || e.id == "tilt_shift") continue;
        out.push_back(&e);
    }
    return out;
}

const PostFxDef* PostFxSystem::getCardStyleById(const std::string& id) {
    (void)availableEffects();
    ensureCardBuiltins();
    for (const auto& c : cardOnlyEffects_) {
        if (c.id == id) return &c;
    }
    return getEffectById(id);
}

void PostFxSystem::resolveCardStyleParams(const std::string& styleId,
                                          const std::string& optionId,
                                          float outU[4],
                                          float& outParam1,
                                          float& outParam2) {
    outU[0] = outU[1] = outU[2] = outU[3] = 0.0f;
    outParam1 = 0.0f;
    outParam2 = 0.0f;

    const PostFxDef* def = getCardStyleById(styleId);
    if (!def) return;

    outParam1 = def->defaultParam1;
    outParam2 = def->defaultParam2;

    if (!def->options.empty()) {
        const PostFxOptionChoice* chosen = &def->options[0];
        for (const auto& opt : def->options) {
            if (opt.id == optionId) {
                chosen = &opt;
                break;
            }
        }
        for (int i = 0; i < 4; ++i) outU[i] = chosen->u[i];
        if (chosen->param1 != 0.0f) outParam1 = chosen->param1;
        if (chosen->param2 != 0.0f) outParam2 = chosen->param2;
    }
}

void PostFxSystem::registerEffect(const PostFxDef& def) {
    if (def.id.empty()) return;
    if (!scanned_) {
        scanPostFx("postfx");
    }
    for (auto& e : effects_) {
        if (e.id == def.id) {
            e = def;
            return;
        }
    }
    effects_.push_back(def);
}

void PostFxSystem::resolveParams(const std::string& effectId,
                                 const std::string& optionId,
                                 float outU[4],
                                 float& outParam1,
                                 float& outParam2) const {
    outU[0] = outU[1] = outU[2] = outU[3] = 0.0f;
    outParam1 = 0.0f;
    outParam2 = 0.0f;

    const PostFxDef* def = getEffectById(effectId);
    if (!def) return;

    outParam1 = def->defaultParam1;
    outParam2 = def->defaultParam2;

    if (!def->options.empty()) {
        const PostFxOptionChoice* chosen = &def->options[0];
        for (const auto& opt : def->options) {
            if (opt.id == optionId) {
                chosen = &opt;
                break;
            }
        }
        for (int i = 0; i < 4; ++i) outU[i] = chosen->u[i];
        if (chosen->param1 != 0.0f) outParam1 = chosen->param1;
        if (chosen->param2 != 0.0f) outParam2 = chosen->param2;
    }
}

void PostFxSystem::warpMouseCoords(const std::string& effectId,
                                   const std::string& optionId,
                                   float intensity,
                                   float width,
                                   float height,
                                   float& ioX,
                                   float& ioY) const {
    const float inten = std::clamp(intensity, 0.0f, 1.0f);
    if (effectId.empty() || effectId == "none" || inten <= 0.001f || width <= 1.0f || height <= 1.0f) {
        return;
    }
    const PostFxDef* def = getEffectById(effectId);
    if (!def || (def->mouseWarp != "crt" && def->builtinFilter != "crt")) {
        return;
    }

    float u[4]{};
    float p1 = 0.0f, p2 = 0.0f;
    resolveParams(effectId, optionId, u, p1, p2);
    const float curveStrength = ((p1 > 0.0f) ? p1 : 0.95f) * inten;

    const float nu = ioX / width;
    const float nv = ioY / height;
    const float dx = nu - 0.5f;
    const float dy = nv - 0.5f;
    const float dist = std::hypot(dx, dy);
    const float warp = std::pow(dist, 5.0f) * curveStrength;

    const float wu = nu + dx * warp;
    const float wv = nv + dy * warp;

    // Resolution-independent UV bezel fraction matching the CRT shader
    const float frame = 0.015f * inten;
    const float denom = std::max(1.0f - 2.0f * frame, 0.001f);
    const float su = (wu - frame) / denom;
    const float sv = (wv - frame) / denom;

    ioX = su * width;
    ioY = sv * height;
}

void PostFxSystem::scanPostFx(const std::string& dir) {
    effects_.clear();

    PostFxDef noneDef;
    noneDef.id = "none";
    noneDef.name = "None (Off)";
    noneDef.description = "No full-screen post-processing";
    effects_.push_back(std::move(noneDef));

    const std::vector<std::string> candidateDirs = {
        dir,
        "/" + dir,
        "../" + dir,
        "../../" + dir,
        "../../../" + dir,
        "assets/" + dir,
        "../assets/" + dir,
        "./" + dir
    };

    std::string resolvedDir;
    for (const auto& d : candidateDirs) {
        std::error_code ec;
        if (fs::exists(d, ec) && fs::is_directory(d, ec)) {
            resolvedDir = d;
            break;
        }
    }

    if (!resolvedDir.empty()) {
        std::vector<fs::path> files;
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(resolvedDir, ec)) {
            if (entry.is_regular_file(ec) && entry.path().extension() == ".eats") {
                files.push_back(entry.path());
            }
        }
        std::sort(files.begin(), files.end());

        for (const auto& fpath : files) {
            PostFxDef def;
            std::string err;
            if (loadEatsFile(fpath.string(), def, &err)) {
                effects_.push_back(std::move(def));
            } else if (!err.empty()) {
                std::cerr << "[PostFxSystem] Failed to load " << fpath.string() << ": " << err << "\n";
            }
        }
    }

    scanned_ = true;
}

bool PostFxSystem::loadEatsFile(const std::string& filePath, PostFxDef& outDef, std::string* errOut) {
    std::ifstream ifs(filePath);
    if (!ifs.is_open()) {
        if (errOut) *errOut = "Cannot open file";
        return false;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    std::string source = ss.str();

    outDef = PostFxDef{};
    outDef.filePath = filePath;
    outDef.id = fs::path(filePath).stem().string();
    outDef.name = outDef.id;

    eatsbits::eatscript::Evaluator eval;
    bool hasMeta = false;
    std::string inlineWgsl;

    auto handleMeta = [&](const std::vector<eatsbits::eatscript::Value>& args,
                          const std::map<std::string, eatsbits::eatscript::Value>&) -> eatsbits::eatscript::Value {
        if (args.empty() || !args[0].isDict()) return eatsbits::eatscript::Value(false);
        const auto& dict = args[0].asDict();
        auto getStr = [&](const char* key, const std::string& def = "") -> std::string {
            auto it = dict.find(key);
            return (it != dict.end() && it->second.isString()) ? it->second.asString() : def;
        };
        auto getFloat = [&](const char* key, float def = 0.0f) -> float {
            auto it = dict.find(key);
            return (it != dict.end() && it->second.isNumber()) ? it->second.asFloat(def) : def;
        };

        outDef.id = getStr("id", outDef.id);
        outDef.name = getStr("name", outDef.name);
        outDef.author = getStr("author");
        outDef.description = getStr("description");
        outDef.shaderFunc = getStr("shader");
        outDef.builtinFilter = getStr("filter");
        outDef.mouseWarp = getStr("mouse_warp");
        inlineWgsl = getStr("wgsl");
        outDef.optionLabel = getStr("option_label", "Preset");
        outDef.gpuCost = getStr("gpu_cost", "Low");
        outDef.defaultParam1 = getFloat("param1", 0.0f);
        outDef.defaultParam2 = getFloat("param2", 0.0f);

        auto optIt = dict.find("options");
        if (optIt != dict.end() && optIt->second.isList()) {
            for (const auto& item : optIt->second.asList()) {
                if (!item.isDict()) continue;
                const auto& od = item.asDict();
                PostFxOptionChoice ch;
                if (auto it = od.find("id"); it != od.end() && it->second.isString()) ch.id = it->second.asString();
                if (auto it = od.find("name"); it != od.end() && it->second.isString()) ch.name = it->second.asString();
                if (auto it = od.find("param1"); it != od.end() && it->second.isNumber()) ch.param1 = it->second.asFloat(0.0f);
                if (auto it = od.find("param2"); it != od.end() && it->second.isNumber()) ch.param2 = it->second.asFloat(0.0f);
                if (auto it = od.find("u"); it != od.end() && it->second.isList()) {
                    const auto& ul = it->second.asList();
                    for (size_t i = 0; i < 4 && i < ul.size(); ++i) {
                        ch.u[i] = ul[i].asFloat(0.0f);
                    }
                }
                if (!ch.id.empty()) {
                    if (ch.name.empty()) ch.name = ch.id;
                    outDef.options.push_back(std::move(ch));
                }
            }
        }
        hasMeta = true;
        return eatsbits::eatscript::Value(true);
    };

    eval.registerMemberFunction("sol", "set_postfx", handleMeta);
    eval.registerMemberFunction("sol", "define_postfx", handleMeta);
    eval.registerFunction("set_postfx", handleMeta);
    eval.registerFunction("define_postfx", handleMeta);

    // No-op ctx stubs in case script has on_post_process
    eval.registerMemberFunction("ctx", "apply_filter", [&](const auto& args, const auto&) {
        if (!args.empty() && args[0].isString() && outDef.builtinFilter.empty()) {
            outDef.builtinFilter = args[0].asString();
        }
        return eatsbits::eatscript::Value(true);
    });
    eval.registerMemberFunction("ctx", "apply_shader", [&](const auto& args, const auto&) {
        if (!args.empty() && args[0].isString() && outDef.shaderFunc.empty()) {
            outDef.shaderFunc = args[0].asString();
        }
        return eatsbits::eatscript::Value(true);
    });

    try {
        eatsbits::eatscript::Lexer lexer(source);
        auto tokens = lexer.tokenize();
        eatsbits::eatscript::Parser parser(std::move(tokens));
        auto program = parser.parse();
        if (program) eval.evaluate(*program);
    } catch (const std::exception& ex) {
        if (errOut) *errOut = ex.what();
        return false;
    }

    if (!hasMeta) {
        if (errOut) *errOut = "Missing sol.set_postfx({...}) metadata";
        return false;
    }

    if (!inlineWgsl.empty()) {
        if (inlineWgsl.find("struct PostFxUniforms") != std::string::npos) {
            outDef.wgslSource = inlineWgsl;
        } else {
            outDef.wgslSource = eatsbits::eatscript::WgslShaderTranspiler::buildPostFxPreamble() + "\n" + inlineWgsl;
        }
        outDef.supportsAnimation = (inlineWgsl.find("ufx.time") != std::string::npos);
        return true;
    }

    if (!outDef.builtinFilter.empty()) {
        outDef.wgslSource = buildBuiltinFilterWgsl(outDef.builtinFilter);
        if (outDef.wgslSource.empty()) {
            if (errOut) *errOut = "Unknown built-in filter: " + outDef.builtinFilter;
            return false;
        }
        outDef.supportsAnimation = (outDef.wgslSource.find("ufx.time") != std::string::npos);
        return true;
    }

    eatsbits::eatscript::WgslShaderTranspiler transpiler;
    std::string transpileErr;
    outDef.wgslSource = transpiler.transpilePostFxSource(source, outDef.shaderFunc, &transpileErr);
    if (outDef.wgslSource.empty()) {
        if (errOut) *errOut = transpileErr.empty() ? "Failed to transpile Eatscript shader to WGSL" : transpileErr;
        return false;
    }
    outDef.supportsAnimation = transpiler.lastUsedTime();
    return true;
}

std::string PostFxSystem::buildBuiltinFilterWgsl(const std::string& filterName) {
    std::string pre = eatsbits::eatscript::WgslShaderTranspiler::buildPostFxPreamble();

    if (filterName == "tilt_shift") {
        return pre + R"(
@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base = sample_scene(in.uv);
    let focusY: f32 = select(0.50, ufx.param1, ufx.param1 > 0.0 && ufx.param1 <= 1.0);
    let focusHalfW: f32 = select(0.20, ufx.param2, ufx.param2 > 0.0 && ufx.param2 <= 1.0);
    let dist: f32 = abs(in.uv.y - focusY);
    let blurT: f32 = smoothstep(focusHalfW * 0.70, focusHalfW + 0.36, dist);

    if (blurT <= 0.005) {
        return base;
    }

    let inten: f32 = clamp(ufx.intensity, 0.0, 1.0);
    // Tame two-ring weighted disc blur (max ~3.6px) to avoid sparse-tap ghosting and edge artifacts
    let radius: f32 = (0.45 + 3.15 * inten) * blurT;
    let texel = vec2<f32>(ufx.texel_x, ufx.texel_y) * radius;
    let innerOffsets = array<vec2<f32>, 4>(
        vec2<f32>( 0.45,  0.00), vec2<f32>(-0.45,  0.00),
        vec2<f32>( 0.00,  0.45), vec2<f32>( 0.00, -0.45)
    );
    let outerOffsets = array<vec2<f32>, 8>(
        vec2<f32>( 1.00,  0.00), vec2<f32>(-1.00,  0.00),
        vec2<f32>( 0.00,  1.00), vec2<f32>( 0.00, -1.00),
        vec2<f32>( 0.707,  0.707), vec2<f32>(-0.707,  0.707),
        vec2<f32>( 0.707, -0.707), vec2<f32>(-0.707, -0.707)
    );
    var acc: vec3<f32> = base.rgb * 2.0;
    var wsum: f32 = 2.0;
    for (var i: i32 = 0; i < 4; i = i + 1) {
        acc = acc + sample_scene(in.uv + innerOffsets[i] * texel).rgb * 1.25;
        wsum = wsum + 1.25;
    }
    for (var i: i32 = 0; i < 8; i = i + 1) {
        acc = acc + sample_scene(in.uv + outerOffsets[i] * texel).rgb * 0.75;
        wsum = wsum + 0.75;
    }
    var blurred = acc / wsum;
    // Slight miniature saturation boost in focused zone
    let luma = dot(blurred, vec3<f32>(0.299, 0.587, 0.114));
    let satBoost = 1.0 + 0.12 * (1.0 - blurT) * inten;
    blurred = clamp(vec3<f32>(luma) + (blurred - vec3<f32>(luma)) * satBoost, vec3<f32>(0.0), vec3<f32>(1.0));
    return vec4<f32>(mix(base.rgb, blurred, inten), base.a);
}
)";
    }

    if (filterName == "dither" || filterName == "bayer") {
        return pre + R"(
@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base = sample_scene(in.uv);
    let levels: f32 = select(4.0, clamp(ufx.param1, 2.0, 32.0), ufx.param1 >= 2.0);
    let pxScale: f32 = select(1.0, clamp(ufx.param2, 1.0, 6.0), ufx.param2 >= 1.0);
    let resScale: f32 = max(1.0, round(ufx.height / 720.0));
    let effPxScale: f32 = clamp(pxScale * resScale, 1.0, 18.0);
    let px = floor(in.uv.x * ufx.width / effPxScale);
    let py = floor(in.uv.y * ufx.height / effPxScale);
    let threshold = bayer4x4(px, py) - 0.5;
    let spread = 1.0 / max(levels - 1.0, 1.0);
    let dithered = clamp(floor((base.rgb + vec3<f32>(threshold * spread)) * (levels - 1.0) + 0.5) / max(levels - 1.0, 1.0), vec3<f32>(0.0), vec3<f32>(1.0));
    return vec4<f32>(mix(base.rgb, dithered, clamp(ufx.intensity, 0.0, 1.0)), base.a);
}
)";
    }

    if (filterName == "crt") {
        return pre + R"(
fn crt_rnd(c: vec2<f32>) -> f32 {
    return fract(sin(dot(c, vec2<f32>(12.9898, 78.233))) * 43758.5453);
}

fn crt_hsl2rgb(c: vec3<f32>) -> vec3<f32> {
    let K = vec4<f32>(1.0, 2.0 / 3.0, 1.0 / 3.0, 3.0);
    let p = abs(fract(c.xxx + K.xyz) * 6.0 - K.www);
    return c.z * mix(K.xxx, clamp(p - K.xxx, vec3<f32>(0.0), vec3<f32>(1.0)), c.y);
}

fn crt_rgb_distort(uv: vec2<f32>, offset: f32) -> vec3<f32> {
    let r = sample_scene(uv + vec2<f32>(offset, 0.0)).r;
    let g = sample_scene(uv).g;
    let b = sample_scene(uv - vec2<f32>(offset, 0.0)).b;
    return vec3<f32>(r, g, b);
}

fn crt_light_factor(uv: vec2<f32>, t: f32) -> f32 {
    let intensity: f32 = 1.15;
    let ambient: f32 = 0.38;
    let lightX: f32 = 0.5 + sin(t * 0.85) * 0.30;
    let lightPos = vec2<f32>(lightX, 0.2);
    let dist = length(uv - lightPos);
    let falloff = pow(clamp(1.0 - (dist / 1.5), 0.0, 1.0), 0.85);
    return mix(ambient, 1.0 + intensity, falloff);
}

fn crt_tex(uv_in: vec2<f32>, bSize: f32, bColor: vec3<f32>, isFrame: bool, fSize: f32) -> vec3<f32> {
    let t = ufx.time;
    let grilleLvl: f32 = 0.95;
    let grilleDensity: f32 = 800.0;
    let scanlineLvl: f32 = 0.84;
    let rgbOffset: f32 = 0.0009;
    let noiseLevel: f32 = 0.045;
    let glassTint: f32 = 0.14;
    let vignetteStart: f32 = 0.25;
    let vignetteLvl: f32 = 20.0;

    var color = vec3<f32>(0.0);
    let isBorder = (uv_in.x < bSize || uv_in.x > 1.0 - bSize ||
                    uv_in.y < bSize || uv_in.y > 1.0 - bSize);
    let screenUV = (uv_in - vec2<f32>(bSize, bSize)) / max(1.0 - 2.0 * bSize, 0.001);

    if (isBorder && bSize > 0.0) {
        if (screenUV.x < 0.0 || screenUV.x > 1.0 || screenUV.y < 0.0 || screenUV.y > 1.0) {
            color = bColor;
        } else {
            color = crt_rgb_distort(screenUV, rgbOffset);
        }
    } else {
        if (screenUV.x < 0.0 || screenUV.x > 1.0 || screenUV.y < 0.0 || screenUV.y > 1.0) {
            color = bColor;
        } else {
            color = crt_rgb_distort(screenUV, rgbOffset);
        }
    }

    // Aperture Grille
    var grillePattern = sin(uv_in.x * grilleDensity * 3.14159265);
    grillePattern = grilleLvl + (1.0 - grilleLvl) * grillePattern;
    color = color * (0.5 + 0.5 * grillePattern);

    // Scanlines
    let scanlinePattern = sin(uv_in.y * ufx.height * 3.14159265);
    color = color * (scanlineLvl + (1.0 - scanlineLvl) * scanlinePattern);

    // Subtle phosphor grain
    color = color + crt_rnd(uv_in + vec2<f32>(t, t * 0.7)) * noiseLevel * 0.5;

    // Glass tint gradient
    let gt = 0.5 + 0.5 * uv_in.y;
    color = color + crt_hsl2rgb(vec3<f32>(0.0, 0.3, gt)) * glassTint * 0.35;

    // Corner-hugging CRT Vignette: uv * (1 - uv.yx)
    var vUv = uv_in;
    if (isFrame) {
        vUv = (vUv - 0.5) * (1.0 / max(1.0 - fSize, 0.001)) + 0.5;
    }
    vUv = clamp(vUv, vec2<f32>(0.0), vec2<f32>(1.0));
    vUv = vUv * (1.0 - vUv.yx);
    color = color * pow(max(vUv.x * vUv.y * vignetteLvl, 0.0), vignetteStart);

    // Overhead light source
    let lightFactor = crt_light_factor(uv_in, t);
    color = color * vec3<f32>(1.0, 0.98, 0.95) * lightFactor;
    return color;
}

@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let inten: f32 = clamp(ufx.intensity, 0.0, 1.0);
    if (inten <= 0.001) {
        return sample_scene(in.uv);
    }

    let center = vec2<f32>(0.5, 0.5);
    let distFromCenter = length(in.uv - center);
    let pxSize = vec2<f32>(ufx.texel_x, ufx.texel_y);

    let curveStrength: f32 = select(0.95, ufx.param1, ufx.param1 > 0.0) * inten;
    let curveDistance: f32 = 5.0;
    let uv = in.uv + (in.uv - center) * pow(distFromCenter, curveDistance) * curveStrength;

    let frameHue: f32 = 0.025;
    let frameSat: f32 = 0.10;
    let frameLight: f32 = 0.025;
    let frameReflect: f32 = 0.55;
    let frameGrain: f32 = 0.15;
    let borderSize: f32 = 0.0;

    let bColor = vec3<f32>(0.0, 0.0, 0.0);
    // Resolution-independent bezel fraction matching PostFxSystem::warpMouseCoords
    let frame: f32 = 0.015 * inten;
    let border = borderSize * pxSize.x;
    let suv = (uv - vec2<f32>(frame, frame)) / max(1.0 - 2.0 * frame, 0.001);

    let isFrame = (uv.x < frame || uv.x > (1.0 - frame) ||
                   uv.y < frame || uv.y > (1.0 - frame));

    var color = vec3<f32>(0.0);
    if (isFrame) {
        let nX = 100.0 * pxSize.x;
        let nY = 100.0 * pxSize.y;
        let distX = min(uv.x, 1.0 - uv.x);
        let distY = min(uv.y, 1.0 - uv.y);
        let minDist = min(distX, distY);
        let fIntensity = mix(frameLight, 0.0, clamp(minDist / max(nX, nY) * 4.0, 0.0, 1.0));

        let f = vec2<f32>(borderSize * pxSize.x, borderSize * pxSize.y);
        var reflectedUV = suv;
        if (reflectedUV.x < f.x) {
            reflectedUV.x = f.x - (reflectedUV.x - f.x);
        } else if (reflectedUV.x > 1.0 - f.x) {
            reflectedUV.x = 1.0 - f.x - (reflectedUV.x - (1.0 - f.x));
        }
        if (reflectedUV.y < f.y) {
            reflectedUV.y = f.y - (reflectedUV.y - f.y);
        } else if (reflectedUV.y > 1.0 - f.y) {
            reflectedUV.y = 1.0 - f.y - (reflectedUV.y - (1.0 - f.y));
        }

        var blurred = vec3<f32>(0.0);
        let blurStep = 2.5 * pxSize.x;
        for (var bx: i32 = -1; bx <= 1; bx = bx + 1) {
            for (var by: i32 = -1; by <= 1; by = by + 1) {
                let bPos = clamp(reflectedUV + vec2<f32>(f32(bx) * blurStep, f32(by) * blurStep),
                                 vec2<f32>(0.0), vec2<f32>(1.0));
                blurred = blurred + sample_scene(bPos).rgb;
            }
        }
        blurred = blurred / 18.0;

        color = crt_hsl2rgb(vec3<f32>(frameHue, frameSat, fIntensity));
        color = color * (1.0 - frameGrain * crt_rnd(suv));
        color = color + blurred * frameReflect * 0.5;

        let lf = crt_light_factor(uv, ufx.time);
        color = color * vec3<f32>(1.0, 0.98, 0.95) * lf;
    } else {
        let crtCol = crt_tex(suv, border, bColor, false, frame);
        if (inten < 0.999) {
            color = mix(sample_scene(suv).rgb, crtCol, inten);
        } else {
            color = crtCol;
        }
    }

    return vec4<f32>(clamp(color, vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}
)";
    }

    if (filterName == "vignette") {
        return pre + R"(
@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base = sample_scene(in.uv);
    let d = length(in.uv - vec2<f32>(0.5, 0.5)) * 1.4142;
    let vig = 1.0 - smoothstep(0.45, 1.15, d) * 0.55;
    return vec4<f32>(mix(base.rgb, base.rgb * vig, clamp(ufx.intensity, 0.0, 1.0)), base.a);
}
)";
    }

    if (filterName == "realism") {
        return pre + R"(
fn real_rnd(c: vec2<f32>) -> f32 {
    return fract(sin(dot(c, vec2<f32>(12.9898, 78.233))) * 43758.5453);
}

@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base = sample_scene(in.uv);

    // u0: saturation multiplier (e.g. 0.40..0.68, default 0.55)
    // u1: optical lens soften radius in texels (default 0.85)
    // u2: subtle filmic contrast (default 1.06)
    // u3: warm/cool balance (-0.04..+0.04)
    let sat: f32 = select(0.55, ufx.u0, ufx.u0 > 0.0);
    let blurPx: f32 = select(0.85, ufx.u1, ufx.u1 > 0.0);
    let contrast: f32 = select(1.06, ufx.u2, ufx.u2 > 0.0);
    let warmth: f32 = ufx.u3;

    // 1. Subtle 9-tap Gaussian optical lens soften (tones down razor-sharp digital edges)
    let step = vec2<f32>(ufx.texel_x, ufx.texel_y) * blurPx;
    var col = base.rgb * 0.25;
    col = col + sample_scene(in.uv + vec2<f32>( step.x,  0.0)).rgb * 0.125;
    col = col + sample_scene(in.uv + vec2<f32>(-step.x,  0.0)).rgb * 0.125;
    col = col + sample_scene(in.uv + vec2<f32>( 0.0,  step.y)).rgb * 0.125;
    col = col + sample_scene(in.uv + vec2<f32>( 0.0, -step.y)).rgb * 0.125;
    col = col + sample_scene(in.uv + vec2<f32>( step.x,  step.y)).rgb * 0.0625;
    col = col + sample_scene(in.uv + vec2<f32>(-step.x,  step.y)).rgb * 0.0625;
    col = col + sample_scene(in.uv + vec2<f32>( step.x, -step.y)).rgb * 0.0625;
    col = col + sample_scene(in.uv + vec2<f32>(-step.x, -step.y)).rgb * 0.0625;

    // 2. Desaturate vivid digital primaries toward natural real-world pigment tones
    let luma = dot(col, vec3<f32>(0.2126, 0.7152, 0.0722));
    col = mix(vec3<f32>(luma), col, sat);

    // 3. Soft filmic highlight roll-off & gentle midtone contrast
    col = (col / (vec3<f32>(1.0) + col * 0.14)) * 1.12;
    col = clamp((col - vec3<f32>(0.45)) * contrast + vec3<f32>(0.45), vec3<f32>(0.0), vec3<f32>(1.0));

    // 4. Subtle natural white-balance shift
    col.r = clamp(col.r + warmth, 0.0, 1.0);
    col.b = clamp(col.b - warmth, 0.0, 1.0);

    // 5. Barely-perceptible optical vignette & sensor micro-grain (breaks up flat CG gradients)
    let d = length((in.uv - vec2<f32>(0.5, 0.5)) * vec2<f32>(1.25, 1.25));
    let vig = 1.0 - smoothstep(0.55, 1.25, d) * 0.14;
    let grain = (real_rnd(in.uv * vec2<f32>(ufx.width, ufx.height) + vec2<f32>(ufx.time * 0.1)) - 0.5) * 0.012;
    col = clamp(col * vig + vec3<f32>(grain), vec3<f32>(0.0), vec3<f32>(1.0));

    return vec4<f32>(mix(base.rgb, col, clamp(ufx.intensity, 0.0, 1.0)), base.a);
}
)";
    }

    if (filterName == "bloom" || filterName == "glow") {
        return pre + R"(
@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let base = sample_scene(in.uv);
    let thresh: f32 = select(0.68, ufx.param1, ufx.param1 > 0.0);
    let texel = vec2<f32>(ufx.texel_x, ufx.texel_y) * 3.0;
    var glow = vec3<f32>(0.0);
    for (var dy: i32 = -2; dy <= 2; dy = dy + 1) {
        for (var dx: i32 = -2; dx <= 2; dx = dx + 1) {
            let s = sample_scene(in.uv + vec2<f32>(f32(dx), f32(dy)) * texel).rgb;
            let lum = dot(s, vec3<f32>(0.299, 0.587, 0.114));
            glow = glow + s * max(lum - thresh, 0.0);
        }
    }
    glow = glow / 12.0;
    let outRgb = clamp(base.rgb + glow * clamp(ufx.intensity, 0.0, 2.0), vec3<f32>(0.0), vec3<f32>(1.0));
    return vec4<f32>(outRgb, base.a);
}
)";
    }

    return "";
}

} // namespace solengine

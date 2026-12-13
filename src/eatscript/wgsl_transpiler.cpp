#include "eatsbits/eatscript/wgsl_transpiler.hpp"
#include "eatsbits/eatscript/lexer.hpp"
#include "eatsbits/eatscript/parser.hpp"
#include <iomanip>
#include <sstream>

namespace eatsbits::eatscript {

std::string WgslShaderTranspiler::buildPostFxPreamble() {
    return R"(
struct PostFxUniforms {
    u0: f32,
    u1: f32,
    u2: f32,
    u3: f32,
    intensity: f32,
    param1: f32,
    param2: f32,
    time: f32,
    width: f32,
    height: f32,
    texel_x: f32,
    texel_y: f32,
};

@group(0) @binding(0) var<uniform> ufx: PostFxUniforms;
@group(0) @binding(1) var sceneTex: texture_2d<f32>;
@group(0) @binding(2) var sceneSampler: sampler;

struct VsOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) uv: vec2<f32>,
};

@vertex
fn vs_main(@builtin(vertex_index) vid: u32) -> VsOut {
    var out: VsOut;
    let x = f32((vid << 1u) & 2u) * 2.0 - 1.0;
    let y = f32(vid & 2u) * 2.0 - 1.0;
    out.pos = vec4<f32>(x, -y, 0.0, 1.0);
    out.uv = vec2<f32>(x * 0.5 + 0.5, y * 0.5 + 0.5);
    return out;
}

fn es_bool(x: f32) -> bool {
    return x != 0.0;
}

fn es_mod(a: f32, b: f32) -> f32 {
    if (b == 0.0) { return 0.0; }
    return a - b * floor(a / b);
}

fn hypot(x: f32, y: f32) -> f32 {
    return length(vec2<f32>(x, y));
}

fn es_hash12(p: vec2<f32>) -> f32 {
    var p3 = fract(vec3<f32>(p.x, p.y, p.x) * 0.1031);
    p3 = p3 + dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

fn noise2d(x: f32, y: f32) -> f32 {
    let i = floor(vec2<f32>(x, y));
    let f = fract(vec2<f32>(x, y));
    let u = f * f * (3.0 - 2.0 * f);
    let a = es_hash12(i + vec2<f32>(0.0, 0.0));
    let b = es_hash12(i + vec2<f32>(1.0, 0.0));
    let c = es_hash12(i + vec2<f32>(0.0, 1.0));
    let d = es_hash12(i + vec2<f32>(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

fn fbm(x_in: f32, y_in: f32, octaves_in: f32) -> f32 {
    var val: f32 = 0.0;
    var amp: f32 = 0.5;
    var x: f32 = x_in;
    var y: f32 = y_in;
    let octs = clamp(i32(octaves_in), 1, 8);
    for (var i: i32 = 0; i < 8; i = i + 1) {
        if (i >= octs) { break; }
        val = val + amp * noise2d(x, y);
        x = x * 2.03 + 1.7;
        y = y * 2.03 + 9.2;
        amp = amp * 0.5;
    }
    return val;
}

fn sample_scene(uv: vec2<f32>) -> vec4<f32> {
    return textureSampleLevel(sceneTex, sceneSampler, clamp(uv, vec2<f32>(0.0), vec2<f32>(1.0)), 0.0);
}

fn sample_r(u: f32, v: f32) -> f32 {
    return sample_scene(vec2<f32>(u, v)).r;
}

fn sample_g(u: f32, v: f32) -> f32 {
    return sample_scene(vec2<f32>(u, v)).g;
}

fn sample_b(u: f32, v: f32) -> f32 {
    return sample_scene(vec2<f32>(u, v)).b;
}

fn sample_lum(u: f32, v: f32) -> f32 {
    let c = sample_scene(vec2<f32>(u, v)).rgb;
    return dot(c, vec3<f32>(0.299, 0.587, 0.114));
}

fn bayer4x4(px: f32, py: f32) -> f32 {
    let ix = i32(es_mod(floor(px), 4.0));
    let iy = i32(es_mod(floor(py), 4.0));
    let idx = iy * 4 + ix;
    var m = array<f32, 16>(
         0.0,  8.0,  2.0, 10.0,
        12.0,  4.0, 14.0,  6.0,
         3.0, 11.0,  1.0,  9.0,
        15.0,  7.0, 13.0,  5.0
    );
    return (m[idx] + 0.5) / 16.0;
}

fn sdf_suit(x: f32, y: f32, suit_f: f32) -> f32 {
    let suitInt = i32(round(suit_f));
    let ax = abs(x);
    if (suitInt == 2) {
        return (ax * 1.15 + abs(y) * 0.92 - 0.55) * 0.75;
    } else if (suitInt == 1) {
        let sc: f32 = 1.28;
        let px = ax * sc;
        let py = (0.44 - y) * sc;
        var d: f32 = 0.0;
        if (py + px > 1.0) {
            d = hypot(px - 0.25, py - 0.75) - 0.35355339;
        } else {
            let d1 = hypot(px, py - 1.0);
            let t = 0.5 * max(px + py, 0.0);
            let d2 = hypot(px - t, py - t);
            let s = select(-1.0, 1.0, px - py >= 0.0);
            d = min(d1, d2) * s;
        }
        return d / sc;
    } else if (suitInt == 3) {
        let dTop = hypot(x, y + 0.25) - 0.24;
        let dSides = hypot(ax - 0.24, y - 0.04) - 0.23;
        let dStem = max(ax - 0.07 - max(0.0, y - 0.05) * 0.22, abs(y - 0.26) - 0.22);
        return min(dTop, min(dSides, dStem));
    } else {
        let sc: f32 = 1.42;
        let px = ax * sc;
        let py = (y + 0.48) * sc;
        var body: f32 = 0.0;
        if (py + px > 1.0) {
            body = hypot(px - 0.25, py - 0.75) - 0.35355339;
        } else {
            let d1 = hypot(px, py - 1.0);
            let t = 0.5 * max(px + py, 0.0);
            let d2 = hypot(px - t, py - t);
            let s = select(-1.0, 1.0, px - py >= 0.0);
            body = min(d1, d2) * s;
        }
        body = body / sc;
        let st = clamp((y - 0.16) / 0.32, 0.0, 1.0);
        let halfW = 0.042 + 0.135 * st * st;
        let dStem = max(ax - halfW, abs(y - 0.32) - 0.16);
        return min(body, dStem);
    }
}

fn es_aa_stroke(dist: f32, lw: f32) -> f32 {
    return 1.0 - smoothstep(lw * 0.45, lw * 1.35, abs(dist));
}

fn gear_wire(x: f32, y: f32, r_in: f32, teeth_in: f32, spokes_in: f32, rot: f32, lw_in: f32) -> f32 {
    let r = max(r_in, 0.005);
    let lw = max(lw_in, 0.0004);
    let d = hypot(x, y);
    if (d > r * 1.14 + lw * 2.5) { return 0.0; }

    let a = atan2(y, x) - rot;
    let tN = max(floor(teeth_in + 0.5), 4.0);
    let twRaw = cos(a * tN) * 2.4;
    let tw = clamp(twRaw, -1.0, 1.0);
    let rRoot = r * 0.89;
    let rTip = r * 1.04;
    let rTooth = mix(rRoot, rTip, 0.5 + 0.5 * tw);
    let flankGrad = select(1.0, 1.0 + abs(sin(a * tN)) * 0.65, abs(twRaw) < 1.0);
    var ink = es_aa_stroke((d - rTooth) / flankGrad, lw);

    ink = max(ink, es_aa_stroke(d - r * 0.77, lw));
    ink = max(ink, es_aa_stroke(d - r * 0.71, lw * 0.85) * 0.75);
    ink = max(ink, es_aa_stroke(d - r * 0.24, lw));
    ink = max(ink, es_aa_stroke(d - r * 0.09, lw * 0.85) * 0.85);

    let dash = smoothstep(-0.1, 0.2, sin(a * tN * 2.0));
    ink = max(ink, es_aa_stroke(d - rRoot, lw * 0.75) * dash * 0.45);

    let sN = floor(spokes_in + 0.5);
    if (sN >= 1.0 && d >= r * 0.23 && d <= r * 0.72) {
        let seg = 6.2831853 / sN;
        let da = abs(es_mod(a + seg * 0.5, seg) - seg * 0.5);
        let pPerp = d * sin(min(da, 1.5707963));
        let tRad = clamp((d - r * 0.24) / max(r * 0.47, 0.00001), 0.0, 1.0);
        let spokeHw = r * (0.062 - 0.020 * tRad);
        let spokeMask = smoothstep(r * 0.23, r * 0.25, d) * (1.0 - smoothstep(r * 0.70, r * 0.72, d));
        ink = max(ink, es_aa_stroke(pPerp - spokeHw, lw * 0.9) * spokeMask * 0.9);
    }
    return clamp(ink, 0.0, 1.0);
}

fn astrolabe_ring(x: f32, y: f32, r_in: f32, ticks_in: f32, band_w_in: f32, lw_in: f32) -> f32 {
    let r = max(r_in, 0.005);
    let bw = max(band_w_in, 0.001);
    let lw = max(lw_in, 0.0004);
    let d = hypot(x, y);
    if (abs(d - r) > bw * 0.85 + lw * 3.0) { return 0.0; }

    let rOut = r + bw * 0.5;
    let rInner = max(0.001, r - bw * 0.5);
    var ink = max(es_aa_stroke(d - rOut, lw), es_aa_stroke(d - rInner, lw));

    let tN = floor(ticks_in + 0.5);
    if (tN >= 1.0 && d >= rInner - lw && d <= rOut + lw) {
        let a = atan2(y, x);
        let seg = 6.2831853 / tN;
        let da = abs(es_mod(a + seg * 0.5, seg) - seg * 0.5);
        let pPerp = d * sin(min(da, 1.5707963));
        let bandMask = smoothstep(rInner - lw * 0.5, rInner + lw * 0.5, d) *
                       (1.0 - smoothstep(rOut - lw * 0.5, rOut + lw * 0.5, d));
        ink = max(ink, es_aa_stroke(pPerp, lw * 0.8) * bandMask * 0.8);
    }
    return clamp(ink, 0.0, 1.0);
}

fn compass_star(x: f32, y: f32, r_in: f32, points_in: f32, rot: f32, lw_in: f32) -> f32 {
    let r = max(r_in, 0.005);
    let lw = max(lw_in, 0.0004);
    let d = hypot(x, y);
    if (d > r + lw * 3.0) { return 0.0; }

    let n = max(floor(points_in + 0.5), 3.0);
    let seg = 6.2831853 / n;
    let a = atan2(y, x) - rot;
    let da = abs(es_mod(a + seg * 0.5, seg) - seg * 0.5);
    let lx = d * cos(da);
    let ly = d * sin(da);

    let bx = r * 0.18 * cos(seg * 0.5);
    let by = r * 0.18 * sin(seg * 0.5);
    let ex = bx - r;
    let ey = by;
    let px = lx - r;
    let py = ly;
    let denom = max(ex * ex + ey * ey, 0.0000001);
    let h = clamp((px * ex + py * ey) / denom, 0.0, 1.0);
    let distEdge = hypot(px - ex * h, py - ey * h);

    let spineMask = 1.0 - smoothstep(r - lw, r + lw, lx);
    let distSpine = select(d, ly, lx >= 0.0);

    var ink = es_aa_stroke(distEdge, lw);
    ink = max(ink, es_aa_stroke(distSpine, lw * 0.8) * spineMask * 0.72);
    return clamp(ink, 0.0, 1.0);
}

fn orrery_rays(x: f32, y: f32, r_inner: f32, r_outer: f32, count_in: f32, rot: f32, lw_in: f32) -> f32 {
    let lw = max(lw_in, 0.0004);
    let d = hypot(x, y);
    if (d < r_inner - lw * 2.0 || d > r_outer + lw * 2.0) { return 0.0; }

    let n = max(floor(count_in + 0.5), 1.0);
    let seg = 6.2831853 / n;
    let a = atan2(y, x) - rot;
    let da = abs(es_mod(a + seg * 0.5, seg) - seg * 0.5);
    let pPerp = d * sin(min(da, 1.5707963));
    let radMask = smoothstep(r_inner - lw, r_inner + lw, d) * (1.0 - smoothstep(r_outer - lw, r_outer + lw, d));
    return clamp(es_aa_stroke(pPerp, lw) * radMask, 0.0, 1.0);
}
)";
}

std::string WgslShaderTranspiler::buildBackgroundPreamble() {
    return R"(
struct BgBakeUniforms {
    u0: f32,
    u1: f32,
    u2: f32,
    u3: f32,
    base_r: f32,
    base_g: f32,
    base_b: f32,
    seed: f32,
    width: f32,
    height: f32,
    texel_x: f32,
    texel_y: f32,
    time: f32,
    _pad0: f32,
    _pad1: f32,
    _pad2: f32,
};

@group(0) @binding(0) var<uniform> ubg: BgBakeUniforms;

struct VsOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) uv: vec2<f32>,
};

@vertex
fn vs_main(@builtin(vertex_index) vid: u32) -> VsOut {
    var out: VsOut;
    let x = f32((vid << 1u) & 2u) * 2.0 - 1.0;
    let y = f32(vid & 2u) * 2.0 - 1.0;
    out.pos = vec4<f32>(x, -y, 0.0, 1.0);
    out.uv = vec2<f32>(x * 0.5 + 0.5, y * 0.5 + 0.5);
    return out;
}

fn es_bool(x: f32) -> bool {
    return x != 0.0;
}

fn es_mod(a: f32, b: f32) -> f32 {
    if (b == 0.0) { return 0.0; }
    return a - b * floor(a / b);
}

fn hypot(x: f32, y: f32) -> f32 {
    return length(vec2<f32>(x, y));
}

fn es_hash12(p: vec2<f32>) -> f32 {
    var p3 = fract(vec3<f32>(p.x, p.y, p.x) * 0.1031);
    p3 = p3 + dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

fn noise2d(x: f32, y: f32) -> f32 {
    let i = floor(vec2<f32>(x, y));
    let f = fract(vec2<f32>(x, y));
    let u = f * f * (3.0 - 2.0 * f);
    let a = es_hash12(i + vec2<f32>(0.0, 0.0));
    let b = es_hash12(i + vec2<f32>(1.0, 0.0));
    let c = es_hash12(i + vec2<f32>(0.0, 1.0));
    let d = es_hash12(i + vec2<f32>(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

fn fbm(x_in: f32, y_in: f32, octaves_in: f32) -> f32 {
    var val: f32 = 0.0;
    var amp: f32 = 0.5;
    var x: f32 = x_in;
    var y: f32 = y_in;
    let octs = clamp(i32(octaves_in), 1, 8);
    for (var i: i32 = 0; i < 8; i = i + 1) {
        if (i >= octs) { break; }
        val = val + amp * noise2d(x, y);
        x = x * 2.03 + 1.7;
        y = y * 2.03 + 9.2;
        amp = amp * 0.5;
    }
    return val;
}

fn bayer4x4(px: f32, py: f32) -> f32 {
    let ix = i32(es_mod(floor(px), 4.0));
    let iy = i32(es_mod(floor(py), 4.0));
    let idx = iy * 4 + ix;
    var m = array<f32, 16>(
         0.0,  8.0,  2.0, 10.0,
        12.0,  4.0, 14.0,  6.0,
         3.0, 11.0,  1.0,  9.0,
        15.0,  7.0, 13.0,  5.0
    );
    return (m[idx] + 0.5) / 16.0;
}

fn sdf_suit(x: f32, y: f32, suit_f: f32) -> f32 {
    let suitInt = i32(round(suit_f));
    let ax = abs(x);
    if (suitInt == 2) {
        return (ax * 1.15 + abs(y) * 0.92 - 0.55) * 0.75;
    } else if (suitInt == 1) {
        let sc: f32 = 1.28;
        let px = ax * sc;
        let py = (0.44 - y) * sc;
        var d: f32 = 0.0;
        if (py + px > 1.0) {
            d = hypot(px - 0.25, py - 0.75) - 0.35355339;
        } else {
            let d1 = hypot(px, py - 1.0);
            let t = 0.5 * max(px + py, 0.0);
            let d2 = hypot(px - t, py - t);
            let s = select(-1.0, 1.0, px - py >= 0.0);
            d = min(d1, d2) * s;
        }
        return d / sc;
    } else if (suitInt == 3) {
        let dTop = hypot(x, y + 0.25) - 0.24;
        let dSides = hypot(ax - 0.24, y - 0.04) - 0.23;
        let dStem = max(ax - 0.07 - max(0.0, y - 0.05) * 0.22, abs(y - 0.26) - 0.22);
        return min(dTop, min(dSides, dStem));
    } else {
        let sc: f32 = 1.42;
        let px = ax * sc;
        let py = (y + 0.48) * sc;
        var body: f32 = 0.0;
        if (py + px > 1.0) {
            body = hypot(px - 0.25, py - 0.75) - 0.35355339;
        } else {
            let d1 = hypot(px, py - 1.0);
            let t = 0.5 * max(px + py, 0.0);
            let d2 = hypot(px - t, py - t);
            let s = select(-1.0, 1.0, px - py >= 0.0);
            body = min(d1, d2) * s;
        }
        body = body / sc;
        let st = clamp((y - 0.16) / 0.32, 0.0, 1.0);
        let halfW = 0.042 + 0.135 * st * st;
        let dStem = max(ax - halfW, abs(y - 0.32) - 0.16);
        return min(body, dStem);
    }
}

fn es_aa_stroke(dist: f32, lw: f32) -> f32 {
    return 1.0 - smoothstep(lw * 0.45, lw * 1.35, abs(dist));
}

fn gear_wire(x: f32, y: f32, r_in: f32, teeth_in: f32, spokes_in: f32, rot: f32, lw_in: f32) -> f32 {
    let r = max(r_in, 0.005);
    let lw = max(lw_in, 0.0004);
    let d = hypot(x, y);
    if (d > r * 1.14 + lw * 2.5) { return 0.0; }

    let a = atan2(y, x) - rot;
    let tN = max(floor(teeth_in + 0.5), 4.0);
    let twRaw = cos(a * tN) * 2.4;
    let tw = clamp(twRaw, -1.0, 1.0);
    let rRoot = r * 0.89;
    let rTip = r * 1.04;
    let rTooth = mix(rRoot, rTip, 0.5 + 0.5 * tw);
    let flankGrad = select(1.0, 1.0 + abs(sin(a * tN)) * 0.65, abs(twRaw) < 1.0);
    var ink = es_aa_stroke((d - rTooth) / flankGrad, lw);

    ink = max(ink, es_aa_stroke(d - r * 0.77, lw));
    ink = max(ink, es_aa_stroke(d - r * 0.71, lw * 0.85) * 0.75);
    ink = max(ink, es_aa_stroke(d - r * 0.24, lw));
    ink = max(ink, es_aa_stroke(d - r * 0.09, lw * 0.85) * 0.85);

    let dash = smoothstep(-0.1, 0.2, sin(a * tN * 2.0));
    ink = max(ink, es_aa_stroke(d - rRoot, lw * 0.75) * dash * 0.45);

    let sN = floor(spokes_in + 0.5);
    if (sN >= 1.0 && d >= r * 0.23 && d <= r * 0.72) {
        let seg = 6.2831853 / sN;
        let da = abs(es_mod(a + seg * 0.5, seg) - seg * 0.5);
        let pPerp = d * sin(min(da, 1.5707963));
        let tRad = clamp((d - r * 0.24) / max(r * 0.47, 0.00001), 0.0, 1.0);
        let spokeHw = r * (0.062 - 0.020 * tRad);
        let spokeMask = smoothstep(r * 0.23, r * 0.25, d) * (1.0 - smoothstep(r * 0.70, r * 0.72, d));
        ink = max(ink, es_aa_stroke(pPerp - spokeHw, lw * 0.9) * spokeMask * 0.9);
    }
    return clamp(ink, 0.0, 1.0);
}

fn astrolabe_ring(x: f32, y: f32, r_in: f32, ticks_in: f32, band_w_in: f32, lw_in: f32) -> f32 {
    let r = max(r_in, 0.005);
    let bw = max(band_w_in, 0.001);
    let lw = max(lw_in, 0.0004);
    let d = hypot(x, y);
    if (abs(d - r) > bw * 0.85 + lw * 3.0) { return 0.0; }

    let rOut = r + bw * 0.5;
    let rInner = max(0.001, r - bw * 0.5);
    var ink = max(es_aa_stroke(d - rOut, lw), es_aa_stroke(d - rInner, lw));

    let tN = floor(ticks_in + 0.5);
    if (tN >= 1.0 && d >= rInner - lw && d <= rOut + lw) {
        let a = atan2(y, x);
        let seg = 6.2831853 / tN;
        let da = abs(es_mod(a + seg * 0.5, seg) - seg * 0.5);
        let pPerp = d * sin(min(da, 1.5707963));
        let bandMask = smoothstep(rInner - lw * 0.5, rInner + lw * 0.5, d) *
                       (1.0 - smoothstep(rOut - lw * 0.5, rOut + lw * 0.5, d));
        ink = max(ink, es_aa_stroke(pPerp, lw * 0.8) * bandMask * 0.8);
    }
    return clamp(ink, 0.0, 1.0);
}

fn compass_star(x: f32, y: f32, r_in: f32, points_in: f32, rot: f32, lw_in: f32) -> f32 {
    let r = max(r_in, 0.005);
    let lw = max(lw_in, 0.0004);
    let d = hypot(x, y);
    if (d > r + lw * 3.0) { return 0.0; }

    let n = max(floor(points_in + 0.5), 3.0);
    let seg = 6.2831853 / n;
    let a = atan2(y, x) - rot;
    let da = abs(es_mod(a + seg * 0.5, seg) - seg * 0.5);
    let lx = d * cos(da);
    let ly = d * sin(da);

    let bx = r * 0.18 * cos(seg * 0.5);
    let by = r * 0.18 * sin(seg * 0.5);
    let ex = bx - r;
    let ey = by;
    let px = lx - r;
    let py = ly;
    let denom = max(ex * ex + ey * ey, 0.0000001);
    let h = clamp((px * ex + py * ey) / denom, 0.0, 1.0);
    let distEdge = hypot(px - ex * h, py - ey * h);

    let spineMask = 1.0 - smoothstep(r - lw, r + lw, lx);
    let distSpine = select(d, ly, lx >= 0.0);

    var ink = es_aa_stroke(distEdge, lw);
    ink = max(ink, es_aa_stroke(distSpine, lw * 0.8) * spineMask * 0.72);
    return clamp(ink, 0.0, 1.0);
}

fn orrery_rays(x: f32, y: f32, r_inner: f32, r_outer: f32, count_in: f32, rot: f32, lw_in: f32) -> f32 {
    let lw = max(lw_in, 0.0004);
    let d = hypot(x, y);
    if (d < r_inner - lw * 2.0 || d > r_outer + lw * 2.0) { return 0.0; }

    let n = max(floor(count_in + 0.5), 1.0);
    let seg = 6.2831853 / n;
    let a = atan2(y, x) - rot;
    let da = abs(es_mod(a + seg * 0.5, seg) - seg * 0.5);
    let pPerp = d * sin(min(da, 1.5707963));
    let radMask = smoothstep(r_inner - lw, r_inner + lw, d) * (1.0 - smoothstep(r_outer - lw, r_outer + lw, d));
    return clamp(es_aa_stroke(pPerp, lw) * radMask, 0.0, 1.0);
}
)";
}

std::string WgslShaderTranspiler::indent() const {
    return std::string(static_cast<size_t>(indentLevel_) * 4, ' ');
}

std::string WgslShaderTranspiler::transpilePostFxSource(const std::string& source,
                                                        const std::string& funcName,
                                                        std::string* errorOut) {
    Lexer lexer(source);
    auto tokens = lexer.tokenize();
    Parser parser(std::move(tokens));
    auto prog = parser.parse();

    const FunctionDef* target = nullptr;
    if (prog) {
        for (const auto& stmt : prog->statements) {
        if (stmt->kind == StmtKind::FunctionDef) {
            auto* fn = static_cast<const FunctionDef*>(stmt.get());
            if (!funcName.empty()) {
                if (fn->name == funcName) {
                    target = fn;
                    break;
                }
            } else if (fn->name != "on_draw_background" && fn->name != "on_post_process") {
                target = fn;
                break;
            }
        }
    }
    }

    if (!target) {
        if (errorOut) *errorOut = "No shader function found in Eatscript source.";
        return "";
    }
    return transpilePostFx(target, errorOut);
}

std::string WgslShaderTranspiler::transpileBackgroundSource(const std::string& source,
                                                            const std::string& funcName,
                                                            std::string* errorOut) {
    Lexer lexer(source);
    auto tokens = lexer.tokenize();
    Parser parser(std::move(tokens));
    auto prog = parser.parse();

    const FunctionDef* target = nullptr;
    if (prog) {
        for (const auto& stmt : prog->statements) {
            if (stmt->kind == StmtKind::FunctionDef) {
                auto* fn = static_cast<const FunctionDef*>(stmt.get());
                if (!funcName.empty()) {
                    if (fn->name == funcName) {
                        target = fn;
                        break;
                    }
                } else if (fn->name != "on_draw_background" && fn->name != "on_draw_table" && fn->name != "on_post_process") {
                    target = fn;
                    break;
                }
            }
        }
    }

    if (!target) {
        if (errorOut) *errorOut = "No background shader function found in Eatscript source.";
        return "";
    }
    return transpileBackground(target, errorOut);
}

std::string WgslShaderTranspiler::transpileBackground(const FunctionDef* func, std::string* errorOut) {
    if (!func) {
        if (errorOut) *errorOut = "Null FunctionDef.";
        return "";
    }

    body_.clear();
    error_.clear();
    usesTime_ = false;
    indentLevel_ = 1;
    declaredLocals_ = {
        "u", "v", "nx", "ny", "px", "py",
        "in_r", "in_g", "in_b", "in_a",
        "r", "g", "b", "a",
        "u0", "u1", "u2", "u3",
        "tint_r", "tint_g", "tint_b", "tint_active",
        "light_x", "light_y", "light_z", "light_intensity",
        "light_u", "light_v", "light_nx", "light_ny", "light_nz",
        "w", "h", "canvas_w", "canvas_h",
        "width", "height", "texel_x", "texel_y",
        "seed", "time", "intensity", "aspect"
    };

    for (const auto& stmt : func->body) {
        emitStmt(stmt.get());
        if (!error_.empty()) {
            if (errorOut) *errorOut = error_;
            return "";
        }
    }

    std::ostringstream ss;
    ss << buildBackgroundPreamble();
    ss << R"(
@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let u: f32 = in.uv.x;
    let v: f32 = in.uv.y;
    let aspect: f32 = ubg.height / max(ubg.width, 1.0);
    let nx: f32 = u * 2.0 - 1.0;
    let ny: f32 = (v * 2.0 - 1.0) * aspect;
    let px: f32 = u * ubg.width;
    let py: f32 = v * ubg.height;

    let in_r: f32 = ubg.base_r;
    let in_g: f32 = ubg.base_g;
    let in_b: f32 = ubg.base_b;
    let in_a: f32 = 1.0;

    var r: f32 = in_r;
    var g: f32 = in_g;
    var b: f32 = in_b;
    var a: f32 = 1.0;

    let u0: f32 = ubg.u0;
    let u1: f32 = ubg.u1;
    let u2: f32 = ubg.u2;
    let u3: f32 = ubg.u3;
    var tint_r: f32 = ubg.u0;
    var tint_g: f32 = ubg.u1;
    var tint_b: f32 = ubg.u2;
    var tint_active: f32 = ubg.u3;
    let w: f32 = ubg.width;
    let h: f32 = ubg.height;
    let canvas_w: f32 = ubg.width;
    let canvas_h: f32 = ubg.height;
    let width: f32 = ubg.width;
    let height: f32 = ubg.height;
    let texel_x: f32 = ubg.texel_x;
    let texel_y: f32 = ubg.texel_y;
    let seed: f32 = ubg.seed;
    let time: f32 = ubg.time;
    let intensity: f32 = 1.0;
    let light_u: f32 = 0.32;
    let light_v: f32 = 0.28;
    let light_x: f32 = light_u * ubg.width;
    let light_y: f32 = light_v * ubg.height;
    let light_z: f32 = 550.0;
    let light_intensity: f32 = 1.0;
    let light_nx: f32 = light_u * 2.0 - 1.0;
    let light_ny: f32 = (light_v * 2.0 - 1.0) * aspect;
    let light_nz: f32 = (light_z * 2.0) / max(ubg.width, 1.0);

)";
    ss << body_;
    ss << R"(
    let outRgb = clamp(vec3<f32>(r, g, b), vec3<f32>(0.0), vec3<f32>(1.0));
    return vec4<f32>(outRgb, 1.0);
}
)";
    return ss.str();
}

std::string WgslShaderTranspiler::transpilePostFx(const FunctionDef* func, std::string* errorOut) {
    if (!func) {
        if (errorOut) *errorOut = "Null FunctionDef.";
        return "";
    }

    body_.clear();
    error_.clear();
    usesTime_ = false;
    indentLevel_ = 1;
    declaredLocals_ = {
        "u", "v", "nx", "ny", "px", "py",
        "in_r", "in_g", "in_b", "in_a",
        "r", "g", "b", "a",
        "u0", "u1", "u2", "u3",
        "intensity", "param1", "param2", "time",
        "width", "height", "texel_x", "texel_y"
    };

    for (const auto& stmt : func->body) {
        emitStmt(stmt.get());
        if (!error_.empty()) {
            if (errorOut) *errorOut = error_;
            return "";
        }
    }

    std::ostringstream ss;
    ss << buildPostFxPreamble();
    ss << R"(
@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let u: f32 = in.uv.x;
    let v: f32 = in.uv.y;
    let aspect: f32 = ufx.height / max(ufx.width, 1.0);
    let nx: f32 = u * 2.0 - 1.0;
    let ny: f32 = (v * 2.0 - 1.0) * aspect;
    let px: f32 = u * ufx.width;
    let py: f32 = v * ufx.height;

    let baseCol = sample_scene(in.uv);
    let in_r: f32 = baseCol.r;
    let in_g: f32 = baseCol.g;
    let in_b: f32 = baseCol.b;
    let in_a: f32 = baseCol.a;

    var r: f32 = in_r;
    var g: f32 = in_g;
    var b: f32 = in_b;
    var a: f32 = in_a;

    let u0: f32 = ufx.u0;
    let u1: f32 = ufx.u1;
    let u2: f32 = ufx.u2;
    let u3: f32 = ufx.u3;
    let intensity: f32 = ufx.intensity;
    let param1: f32 = ufx.param1;
    let param2: f32 = ufx.param2;
    let time: f32 = ufx.time;
    let width: f32 = ufx.width;
    let height: f32 = ufx.height;
    let texel_x: f32 = ufx.texel_x;
    let texel_y: f32 = ufx.texel_y;

)";
    ss << body_;
    ss << R"(
    let mixW: f32 = clamp(ufx.intensity, 0.0, 1.0);
    let outRgb = mix(baseCol.rgb, clamp(vec3<f32>(r, g, b), vec3<f32>(0.0), vec3<f32>(1.0)), mixW);
    return vec4<f32>(outRgb, clamp(a, 0.0, 1.0));
}
)";
    return ss.str();
}

void WgslShaderTranspiler::emitStmt(const Stmt* stmt) {
    if (!stmt || !error_.empty()) return;

    switch (stmt->kind) {
        case StmtKind::Assign: {
            auto* as = static_cast<const AssignStmt*>(stmt);
            std::string val = emitExpr(as->value.get());
            if (declaredLocals_.count(as->variableName)) {
                body_ += indent() + as->variableName + " = " + val + ";\n";
            } else {
                declaredLocals_.insert(as->variableName);
                body_ += indent() + "var " + as->variableName + ": f32 = " + val + ";\n";
            }
            break;
        }
        case StmtKind::Expr: {
            auto* es = static_cast<const ExprStmt*>(stmt);
            std::string val = emitExpr(es->expression.get());
            body_ += indent() + "_ = " + val + ";\n";
            break;
        }
        case StmtKind::Return: {
            auto* rs = static_cast<const ReturnStmt*>(stmt);
            if (rs->value && rs->value->kind == ExprKind::List) {
                auto* list = static_cast<const ListLiteral*>(rs->value.get());
                if (list->elements.size() >= 3) {
                    std::string er = emitExpr(list->elements[0].get());
                    std::string eg = emitExpr(list->elements[1].get());
                    std::string eb = emitExpr(list->elements[2].get());
                    body_ += indent() + "r = " + er + ";\n";
                    body_ += indent() + "g = " + eg + ";\n";
                    body_ += indent() + "b = " + eb + ";\n";
                    if (list->elements.size() >= 4) {
                        std::string ea = emitExpr(list->elements[3].get());
                        body_ += indent() + "a = " + ea + ";\n";
                    }
                }
            }
            break;
        }
        case StmtKind::If: {
            auto* ifs = static_cast<const IfStmt*>(stmt);
            std::string cond = emitExpr(ifs->condition.get());
            body_ += indent() + "if (es_bool(" + cond + ")) {\n";
            indentLevel_++;
            for (const auto& s : ifs->thenBranch) emitStmt(s.get());
            indentLevel_--;
            if (!ifs->elseBranch.empty()) {
                body_ += indent() + "} else {\n";
                indentLevel_++;
                for (const auto& s : ifs->elseBranch) emitStmt(s.get());
                indentLevel_--;
            }
            body_ += indent() + "}\n";
            break;
        }
        default:
            break;
    }
}

std::string WgslShaderTranspiler::emitExpr(const Expr* expr) {
    if (!expr) return "0.0";

    switch (expr->kind) {
        case ExprKind::Number: {
            auto* num = static_cast<const NumberLiteral*>(expr);
            std::ostringstream ss;
            ss << std::fixed << std::setprecision(6) << num->value;
            std::string s = ss.str();
            if (s.find('.') == std::string::npos) s += ".0";
            return s;
        }
        case ExprKind::Boolean: {
            auto* b = static_cast<const BooleanLiteral*>(expr);
            return b->value ? "1.0" : "0.0";
        }
        case ExprKind::Identifier: {
            auto* id = static_cast<const IdentifierExpr*>(expr);
            if (id->name == "pi" || id->name == "PI") return "3.14159265";
            if (!declaredLocals_.count(id->name)) {
                error_ = "Undeclared identifier in WGSL transpiler: " + id->name;
                return "0.0";
            }
            if (id->name == "time") usesTime_ = true;
            return id->name;
        }
        case ExprKind::Member: {
            auto* mem = static_cast<const MemberExpr*>(expr);
            if (mem->object->kind == ExprKind::Identifier) {
                auto* id = static_cast<const IdentifierExpr*>(mem->object.get());
                if (id->name == "math" && mem->member == "pi") return "3.14159265";
            }
            return "0.0";
        }
        case ExprKind::Unary: {
            auto* un = static_cast<const UnaryExpr*>(expr);
            std::string inner = emitExpr(un->operand.get());
            if (un->op == TokenType::Minus) return "(-(" + inner + "))";
            if (un->op == TokenType::Not) return "select(0.0, 1.0, !es_bool(" + inner + "))";
            return inner;
        }
        case ExprKind::Binary: {
            auto* bin = static_cast<const BinaryExpr*>(expr);
            std::string l = emitExpr(bin->left.get());
            std::string r = emitExpr(bin->right.get());
            switch (bin->op) {
                case TokenType::Plus: return "(" + l + " + " + r + ")";
                case TokenType::Minus: return "(" + l + " - " + r + ")";
                case TokenType::Multiply: return "(" + l + " * " + r + ")";
                case TokenType::Divide: return "(" + l + " / " + r + ")";
                case TokenType::Modulo: return "es_mod(" + l + ", " + r + ")";
                case TokenType::Power: return "pow(" + l + ", " + r + ")";
                case TokenType::Equals: return "select(0.0, 1.0, " + l + " == " + r + ")";
                case TokenType::NotEquals: return "select(0.0, 1.0, " + l + " != " + r + ")";
                case TokenType::Less: return "select(0.0, 1.0, " + l + " < " + r + ")";
                case TokenType::LessEqual: return "select(0.0, 1.0, " + l + " <= " + r + ")";
                case TokenType::Greater: return "select(0.0, 1.0, " + l + " > " + r + ")";
                case TokenType::GreaterEqual: return "select(0.0, 1.0, " + l + " >= " + r + ")";
                case TokenType::And: return "select(0.0, 1.0, es_bool(" + l + ") && es_bool(" + r + "))";
                case TokenType::Or: return "select(0.0, 1.0, es_bool(" + l + ") || es_bool(" + r + "))";
                default: return "0.0";
            }
        }
        case ExprKind::Call: {
            auto* call = static_cast<const CallExpr*>(expr);
            std::string fnName;
            if (call->callee->kind == ExprKind::Identifier) {
                fnName = static_cast<const IdentifierExpr*>(call->callee.get())->name;
            } else if (call->callee->kind == ExprKind::Member) {
                fnName = static_cast<const MemberExpr*>(call->callee.get())->member;
            }

            std::vector<std::string> args;
            args.reserve(call->args.size());
            for (const auto& a : call->args) args.push_back(emitExpr(a.get()));

            auto arg = [&](size_t idx, const std::string& def = "0.0") -> std::string {
                return idx < args.size() ? args[idx] : def;
            };

            if (fnName == "lerp") fnName = "mix";
            if (fnName == "noise" || fnName == "noise2d") fnName = "noise2d";
            if (fnName == "fbm2d") fnName = "fbm";

            if (fnName == "sin" || fnName == "cos" || fnName == "tan" || fnName == "asin" ||
                fnName == "acos" || fnName == "atan" || fnName == "tanh" || fnName == "exp" ||
                fnName == "log" || fnName == "floor" || fnName == "ceil" || fnName == "round" ||
                fnName == "sqrt" || fnName == "abs" || fnName == "fract" || fnName == "sign") {
                return fnName + "(" + arg(0) + ")";
            }
            if (fnName == "mod" || fnName == "fmod") {
                return "es_mod(" + arg(0) + ", " + arg(1) + ")";
            }
            if (fnName == "hash" || fnName == "hash2" || fnName == "hash2d") {
                return "es_hash12(vec2<f32>(" + arg(0) + ", " + arg(1) + "))";
            }
            if (fnName == "min" || fnName == "max" || fnName == "atan2" || fnName == "pow" ||
                fnName == "step" || fnName == "hypot" || fnName == "noise2d" ||
                fnName == "sample_r" || fnName == "sample_g" || fnName == "sample_b" ||
                fnName == "sample_lum" || fnName == "bayer4x4") {
                return fnName + "(" + arg(0) + ", " + arg(1) + ")";
            }
            if (fnName == "length") {
                return "hypot(" + arg(0) + ", " + arg(1) + ")";
            }
            if (fnName == "fbm") {
                return "fbm(" + arg(0) + ", " + arg(1) + ", " + arg(2, "4.0") + ")";
            }
            if (fnName == "clamp" || fnName == "mix" || fnName == "smoothstep" || fnName == "sdf_suit") {
                return fnName + "(" + arg(0) + ", " + arg(1) + ", " + arg(2) + ")";
            }
            if (fnName == "gear_wire") {
                return "gear_wire(" + arg(0) + ", " + arg(1) + ", " + arg(2, "0.12") + ", " +
                       arg(3, "18.0") + ", " + arg(4, "5.0") + ", " + arg(5, "0.0") + ", " + arg(6, "0.002") + ")";
            }
            if (fnName == "astrolabe_ring") {
                return "astrolabe_ring(" + arg(0) + ", " + arg(1) + ", " + arg(2, "0.35") + ", " +
                       arg(3, "36.0") + ", " + arg(4, "0.022") + ", " + arg(5, "0.002") + ")";
            }
            if (fnName == "compass_star") {
                return "compass_star(" + arg(0) + ", " + arg(1) + ", " + arg(2, "0.18") + ", " +
                       arg(3, "4.0") + ", " + arg(4, "0.0") + ", " + arg(5, "0.002") + ")";
            }
            if (fnName == "orrery_rays") {
                return "orrery_rays(" + arg(0) + ", " + arg(1) + ", " + arg(2, "0.08") + ", " +
                       arg(3, "0.95") + ", " + arg(4, "16.0") + ", " + arg(5, "0.0") + ", " + arg(6, "0.0018") + ")";
            }
            if (fnName == "random") {
                return "es_hash12(vec2<f32>(px + time * 13.7, py + time * 29.3))";
            }
            error_ = "Unsupported shader function in WGSL transpiler: " + fnName;
            return "0.0";
        }
        default:
            return "0.0";
    }
}

} // namespace eatsbits::eatscript

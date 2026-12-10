---
title: Tabletop Themes, ProcTex & PostFX
---

# Tabletop Themes, ProcTex & PostFX

SolEngine tabletops are rendered as procedural surfaces with real-time dynamic lighting, gobos, relief bump mapping, lacquer clearcoat, and optional screen-space PostFX passes.

👉 Full single-page reference: [ProcTex Nodes](/engine/cheatsheet#proctex) · [Themes & PostFX](/engine/cheatsheet#themes_postfx)

---

## Tabletop Themes (`sol.define_theme`)

Themes can be authored in three ways — **Eatscript per-pixel shaders**, **ProcTex node graphs (`tex.*`)**, or **native WGSL/GLSL shaders** — and can expose selectable variants via `options`:

```python
def sands_shader(u, v, nx, ny, in_r, in_g, in_b, px, py):
    ripple = math.sin(v * 90.0 + u * 12.0) * 0.03
    return [0.90 + ripple, 0.78 + ripple, 0.57 + ripple]

sol.define_theme({
    id: "sands",
    name: "Sands",
    author: "Maddest Labs",
    description: "Pure procedural sand tabletops.",
    version: 1,
    procedural: true,
    lacquer: 0.2,
    relief_bump: 2.6,
    option_label: "Surface",
    options: [
        { id: "fine", name: "Fine Beach", u: [0.92, 0.79, 0.58, 0.2] }
    ],
    shader: sands_shader
})
```

---

## Procedural Texture Synthesis (`tex.*` / `proctex.*`)

For rich seamless materials (wood planks, woven baize felt, stone tiles, hammered brass, pixel-art mats), use the built-in 34-node **ProcTex** graph:

```python
base  = tex.wood_grain(rings=18.0, turbulence=0.32, pore_density=0.25)
grain = tex.fbm(scale_x=24.0, scale_y=6.0, octaves=4)
h     = tex.blend(base, grain, mode="overlay", weight=0.2)
col   = tex.gradient_map(h, [
    [0.0, "#1c120b"],
    [0.5, "#472c1a"],
    [1.0, "#754b2c"]
])
tex.output_pbr(col, h, roughness=0.42, normal_strength=3.0)
```

Key categories in `tex.*`:
- **Generators:** `constant`, `fbm`, `worley`, `gabor`, `wood_grain`, `brick_grid`, `weave`, `scratches`
- **Warps & Height Ops:** `warp`, `directional_warp`, `slope_blur`, `blur`, `bevel`, `remap`, `smoothstep`, `histogram_scan`, `highpass`, `make_seamless`, `curvature`, `ambient_occlusion`
- **Color & Output:** `gradient_map` / `color_ramp`, `color_blend`, `adjust_color`, `splatter_specks`, `resynthesize`, `shade_pbr`, `pixel_art`, `output`, `output_pbr`

---

## Screen-Space PostFX (`sol.define_postfx`)

PostFX passes run across the final composited frame (CRT scanlines, dithering, film grain, vintage vignette, bloom) with optional mouse-coordinate warping (`mouse_warp: "crt"`):

```python
sol.define_postfx({
    id: "crt_trinitron",
    name: "Trinitron CRT",
    author: "Maddest Labs",
    description: "CRT scanlines, subtle barrel curvature, and RGB phosphor mask",
    mouse_warp: "crt",
    option_label: "Tube",
    gpu_cost: "Low",
    options: [
        { id: "curved", name: "Curved Glass",  param1: 0.95 },
        { id: "flat",   name: "Flat Aperture", param1: 0.35 }
    ],
    wgsl: """
    // sample_scene(uv) samples the rendered tabletop frame
    """
})
```

For full pipeline specs, see [THEME_PIPELINE.md](../pipelines/THEME_PIPELINE.md), [EATSCRIPT_BACKGROUND_PIPELINE.md](../pipelines/EATSCRIPT_BACKGROUND_PIPELINE.md), and [PROCEDURAL_PIPELINE.md](../pipelines/PROCEDURAL_PIPELINE.md).

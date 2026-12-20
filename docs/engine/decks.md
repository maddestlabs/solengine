---
title: Decks & Card Backs
---

# Decks & Card Backs

SolEngine renders card faces and card backs onto a high-resolution procedural **`CardCanvas`** (default `360×504`) supporting vector primitives, SVG, binary vectors, bitmaps, classic playing-card helpers, Baroque sculpted relief, PBR metallic foil materials, and per-pixel shaders — all in a single `.eats` file.

👉 Full single-page reference: [Card Canvas Cheatsheet](/engine/cheatsheet#card_canvas)

---

## Defining a Deck (`sol.define_deck`)

```python
def render_face(ctx, rank, suit):
    ctx.clear("#f8f3e6")
    ctx.set_corner_radius(22)
    ctx.draw_card_face(rank, suit, {
        red_color: "#b8252a",
        black_color: "#1b1d22"
    })

sol.define_deck({
    id: "atelier_classic",
    name: "Atelier Classic",
    author: "SolEngine",
    description: "Warm ivory stock with crisp custom indices and pips.",
    on_draw_card: render_face
})
```

### Layered Drawing Capabilities

1. **Classic & Pixel-Art Helpers (`ctx.*` / `classic_deck.*`):** Compose or override individual pieces — `ctx.draw_corner_indices`, `ctx.draw_pip_layout`, `ctx.draw_court`, `ctx.draw_suit`, `ctx.draw_rank`, `ctx.draw_text`, and crisp pixel-grid helpers (`ctx.draw_pixel_card_base`, `ctx.draw_pixel_rank`, `ctx.draw_pixel_suit`, `ctx.draw_pixel_indices`, `ctx.draw_pixel_pips`, `ctx.draw_pixel_sprite`, `ctx.draw_pixel_bitmap`).
2. **Vector, SVG & Bitmap Assets:** Mix `ctx.fill_rounded_rect`, `ctx.draw_svg`, `ctx.draw_svg_file`, `ctx.draw_vector`, `ctx.draw_image_file`, and `ctx.draw_tiled_detail` freely.
3. **Symmetry Scopes:** Wrap decorative strokes in `ctx.begin_symmetry(true, true) ... ctx.end_symmetry()` (4-way mirror) or `ctx.begin_radial_symmetry(8) ... ctx.end_radial_symmetry()` (rosette/mandala).
4. **Baroque Relief, Clockwork Drafting & Metallic Foil:** Enable sculpted height-map baking with `ctx.set_elevation(height, bulge)` and `ctx.set_material("gold")` while drawing `ctx.draw_baroque_cartouche`, `ctx.draw_baroque_arch`, `ctx.draw_gem_pip`, `ctx.draw_baroque_court_bust`, `ctx.draw_sculpted_svg`, or horological primitives (`ctx.draw_gear`, `ctx.draw_astrolabe_ring`, `ctx.draw_compass_rose`, `ctx.draw_orrery_rays`), then finish with `ctx.apply_finish(...)`.

---

## Standalone Card Backs (`sol.define_card_back`)

Standalone card backs live independently of decks so players can mix-and-match any deck with any back. Seeded backs automatically randomize deterministically with the user's seed:

```python
sol.define_card_back({
    id: "classic_atelier",
    name: "Classic Atelier",
    author: "Maddest Labs",
    description: "Seed-randomized heritage playing card backs with metallic foil trims.",
    seeded: true
})

def classic_atelier_shader(u, v, nx, ny, in_r, in_g, in_b, px, py):
    # u, v in [0, 1]; nx, ny in [-1, 1]; px, py in canvas pixels
    grain = (fbm(px * 0.22, py * 0.22) - 0.5) * 0.026
    return [0.98 + grain, 0.96 + grain, 0.91 + grain]
```

For full pipeline specs, see [DECK_PIPELINE.md](../pipelines/DECK_PIPELINE.md), [EATSCRIPT_CARD_CUSTOMIZATION.md](../pipelines/EATSCRIPT_CARD_CUSTOMIZATION.md), and [PROCEDURAL_BAROQUE_ART_PIPELINE.md](../pipelines/PROCEDURAL_BAROQUE_ART_PIPELINE.md).

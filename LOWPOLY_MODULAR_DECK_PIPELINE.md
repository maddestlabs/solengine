# Low-Poly Zero-Bezier & Modular Seeded Deck Pipeline

This document specifies the end-to-end architecture, benchmarks, proven workflows, semantic palette system, and C++ `EMSH v3` integration plan for **ultra-compact, 360p-crisp, zero-Bezier `EMSH v3` playing card decks** using **Nano Banana 3 + `PyTopo` (topological shared-edge vectorization)** and **In-Context Multi-Zone Modular Seeding**.

---

## 1. Problem & Breakthrough Summary

| Deck | Format | `.eats` Size | Runtime Cost & Notes |
| :--- | :--- | :---: | :--- |
| `decks/steampunk_vector.eats` | `EVECZ` (Beziers) | 4,425 KB | Heavy CPU curve flattening/triangulation, poor contrast, slow load |
| `decks/steampunk_raster.eats` | `JPG` (3240×3024) | 2,762 KB | Heavy 9.8 MP JPEG decode & texture upload |
| `decks/sol_classic.eats` | `EMSHZ` (EMSH v3) | 150.8 KB | Baseline target — instant GPU mesh upload |
| **`decks/steampunk_lowpoly.eats`** | **`EMSHZ` (EMSH v3)** | **166.1 KB** | **Zero Beziers, 16.6× smaller than raster, crisp at 360p, instant GPU load** |
| **Modular Seeded Deck (target)** | **`EMSHZ` (EMSH v3)** | **~80–115 KB** | **Structural + facial + skin/hair/lip diversity per seed at near-zero extra size** |

### Key Technical Breakthroughs
1. **Design Nano Banana art *for* straight-line vectorization**: Prompting Nano Banana 3 for **outline-free, flat-shaded, large-facet low-poly polygons** (zero black ink outlines, zero filigree, zero gradients) on a locked **11-color high-contrast palette** eliminates posterization artifacts and produces art that reads cleanly even at **360p**.
2. **`PyTopo` outperforms EatsTrace by ~3× on both quality and size**:
   - Per-color-layer tracers simplify adjacent layers independently, creating hairline cracks, blunted triangle tips, and wobbly seam-trap edges.
   - **`PyTopo`** (`tools/compare_python_lowpoly_tracer.py`) builds a **crack-free planar boundary graph** over the Oklab-quantized label map: every 3+ color junction is pinned, and every shared boundary chain is simplified **once** with RDP and reused identically (reversed) by both neighbors → **100% watertight, zero cracks, zero overlaps, ~3× fewer triangles**.
3. **Feature-Preserving Cleanup**:
   - Exempting high-contrast feature colors (`#141312` charcoal eyes/brows, `#c81928` crimson lips) from thin-sliver absorption (`protected_min_area_px=5`) with a light pre-filter (`bilateral_d=3, sigmaColor=18`) at `work_width=720` preserves razor-sharp eyes and expressions across all court cards and Jokers.
   - Exterior-only background parchment flood-fill ensures interior `#f3ead6` polygons (such as midtone skin facets on cheeks and hands) are **preserved as solid geometry** rather than punched out as transparent holes.
4. **Protrusions Past Frame + 180° Mirroring**:
   - Court cards keep the full top half (`x: 0..100%`, `y: 0..50%`) with only the top-left corner index box (`x < 14.5%, y < 34%`) cleared to exterior parchment. Protruding crowns, hats, and props are preserved at near-zero cost and mirror 180° symmetrically via `EMSH v3`.
   - Courts with a diagonal waist sash whose hand crosses `y = 50%` (e.g., `clubs_12_queen`) are listed in `FULL_CARD_COURTS` and traced full-card.

---

## 2. Locked 11-Color Generation Palette & 19-Slot Semantic `EMSH v3` Palette

During **Nano Banana 3 image generation**, prompts stay locked to the proven **11-color visual palette** so generated facets stay bold, clean, and posterization-free.

During **`PyTopo` vector extraction**, vertices inside semantic ROIs (face/neck/hands, hair/brows, lips, eye sclera) are automatically promoted to **dedicated semantic palette indices** (`uint8_t colorIdx`, supporting up to 255 slots with **zero increase** in mesh byte size):

```python
# 0..10: Base Generation & Structural Palette (Garments, Metals, Suits, Background)
SEMANTIC_PALETTE = [
    "#f3ead6",  #  0: BG_PARCHMENT      — Exterior card face (omitted from hero meshes)
    "#fbf6ea",  #  1: EYE_WHITE         — Fixed crisp ivory (eye sclera, neutral highlights)
    "#c9b799",  #  2: NEUTRAL_SHADOW    — Neutral parchment/linen shadow
    "#141312",  #  3: INK_DARK          — Pupils, lashes, black suits, deep structural shadow (protected)
    "#1f3b4d",  #  4: GARMENT_DARK      — Deep Victorian slate navy (cloaks / garments)
    "#3a6073",  #  5: GARMENT_ACCENT    — Muted steampunk teal (goggle lenses / steel)
    "#d8a84e",  #  6: METAL_LIGHT       — Burnished gold / bright brass
    "#9e6b27",  #  7: METAL_MID         — Antique bronze / dark brass midtone
    "#6b3e19",  #  8: METAL_DARK        — Aged leather / deep bronze shadow
    "#c81928",  #  9: ACCENT_RED        — Crimson velvet / Hearts / Diamonds (protected)
    "#7a111a",  # 10: ACCENT_RED_DARK   — Deep burgundy / ruby shadow

    # 11..13: Semantic Skin Ramp (Face + Neck + Hands — automatically stay matched!)
    "#fbf6ea",  # 11: SKIN_HIGHLIGHT    — Lit face/nose/knuckle planes
    "#f3ead6",  # 12: SKIN_MID          — Midtone cheek/forehead/hand planes (interior only!)
    "#c9b799",  # 13: SKIN_SHADOW       — Jaw/cheekbone/neck/finger shadow planes

    # 14..16: Semantic Hair Ramp (Hair + Eyebrows + Optional Beards)
    "#3a6073",  # 14: HAIR_HIGHLIGHT    — Lit hair crown/wave facets
    "#1f3b4d",  # 15: HAIR_MID          — Primary hair body facets
    "#141312",  # 16: HAIR_SHADOW       — Deep hair shadow & eyebrows

    # 17..18: Semantic Lip Ramp (Mouth ROI only)
    "#c81928",  # 17: LIP_LIGHT         — Primary / upper lip highlight
    "#7a111a",  # 18: LIP_DARK          — Lower lip / mouth shadow
]
```

### Why This Solves Diversity at 0 KB Extra Geometry
- **Protected Eye Whites & Pupils**: Because eye sclera stay on slot `1` (`EYE_WHITE`) and pupils/lashes stay on slot `3` (`INK_DARK`), eyes stay crisp and expressive across every skin tone from pale porcelain to light brown.
- **3-Tone Faceted Hair**: Prompting mannequins with 3 distinct hair luminance facets (`#3a6073`, `#1f3b4d`, `#141312`) ensures every remapped hair color (black, espresso, chestnut, dusty red, copper red, honey blond, ash blond, silver) retains crisp 3D low-poly shading.
- **Natural Brows & Matched Hands**: Mapping eyebrows to `HAIR_SHADOW` (16) and hands to `SKIN_*` (11–13) ensures blonds/redheads get cohesive brows and every court card's hands automatically match its face tone.
- **Clean Composition with SolEngine Card Styles**: Semantic palette remapping happens during `EMSH v3` mesh assembly (before GPU atlas baking), so SolEngine's built-in Card Style shaders still tint/recolor the finished deck harmoniously.

### Built-In Realistic Diversity Ramps (Pure EatScript Tables, 0 KB Mesh Cost)

| Category | Preset Ramps (Highlight / Mid / Shadow) |
| :--- | :--- |
| **Skin Tones** *(light brown → pale white)* | **Pale Porcelain** (`#fdf6f0 / #f2e0d4 / #cfb4a4`), **Fair Ivory** (`#fbf0e4 / #eccfb8 / #c4a085`), **Warm Peach** (`#f7e2cc / #e2bc9b / #b58966`), **Golden Olive** (`#ebd0b0 / #cfa77e / #9e7550`), **Warm Tan** (`#dfb88e / #bf8e60 / #8c5e38`), **Light Brown** (`#c9976b / #a36e45 / #724728`) |
| **Hair Colors** *(realistic spectrum)* | **Jet Black** (`#3c434d / #1e2228 / #111214`), **Espresso Brown** (`#634330 / #3f281b / #24150d`), **Chestnut Brown** (`#8f5c38 / #633c22 / #3d2211`), **Dusty Red / Auburn** (`#a65a44 / #7c3b2b / #4d2016`), **Copper Red** (`#cc6835 / #9e431c / #66240c`), **Honey Blond** (`#e8c77b / #c49c4b / #8c6927`), **Ash Blond** (`#ede0bc / #cab88e / #96835c`), **Silver / Platinum** (`#e6e8eb / #b0b6bf / #727985`) |
| **Lip Colors** *(darker → lighter reds)* | **Deep Plum** (`#6e2336 / #471220`), **Dark Wine** (`#8f1f2c / #5c0f19`), **Classic Crimson** (`#c81928 / #7a111a`), **Dusty Rose** (`#bf5e66 / #873a42`), **Warm Terracotta** (`#c45d4a / #8a3829`), **Light Coral Red** (`#de625b / #a63d38`) |

---

## 3. Modular Seeded Deck Workflow (In-Context Multi-Zone Extraction)

Generating isolated accessories on blank `1:1` chroma backgrounds caused 3D tilt, perspective, and scale drift. We solve this completely with **In-Context Multi-Zone Pixel-Diff Extraction** plus **Oklab + Quantized-Label Diffing**:

### Layering Stack (Bottom → Top, mirrored 180° per court card)
1. **Suit-Agnostic Frame** (`frame_classic`, `frame_chamfered`, `frame_double`) — instanced per deck seed.
2. **Base Mannequin** (`base_jack`, `base_queen`, `base_king`) — clean low-poly portrait with no crown, eyewear, or held prop, inward gripping hand, 3-tone hair facets, and **suit emblem + frame stripped** so all 4 suits share the same 3 mannequins.
3. **Optional Facial Diversity Overlay** (`face_0..3`, ~0.9–1.2 KB each) — in-context edit inside the inner face oval varying brow arch, nose bridge, eye shape, cheekbones, jawline, lip fullness, and expression while **locking the eye-center line and head silhouette** so all headgear, eyewear, and beards remain 100% aligned.
4. **Optional Modular Garment** (`outfit_*`, `y >= 44%` torso ROI) — redesigns torso clothing below the chin while keeping head, face, hands, and frame pixel-locked.
5. **Optional Headgear** (`crown_*`, `hat_*`, `cap_*`) — in-context head ROI, traced directly in card coordinates `[0..360] × [0..252]`.
6. **Optional Eyewear** (`eye_goggles`, `eye_spectacles`, `eye_monocle`, or bare) — in-context eye/brow ROI.
7. **Optional Facial Hair (Kings / Jacks)** (`beard_royal`, `beard_imperial`, `mustache_handlebar`) — in-context jaw/chin ROI mapped to `HAIR_*` slots.
8. **Held Prop** (`prop_scepter`, `prop_rose`, `prop_keystaff`, `prop_sword`, `prop_astrolabe`) — chroma-key `#ff00ff` (`bilateral_d=0`), anchored at grip point `(0, 0)`, placed into the mannequin's actual gripping hand with subtle per-seed scale/tilt and bottom shaft kept cleanly above `y = 248` (no midline clutter).
9. **Real Hand-Front Overlay** (`hand_front_*`, ~0.2 KB) — extracted directly from the base mannequin's actual gripping fingers/thumb (using `SKIN_*` slots) and drawn **on top of the prop shaft** so every prop passes cleanly through her real Nano Banana hand with zero synthetic look.
10. **Court Suit Emblem + Corner Rank & Pip** — instanced per suit/rank (so Hearts/Diamonds/Spades/Clubs share all court mannequins).

### Upgraded Pixel-Diff Extraction (`PyTopo` v3)
To eliminate tiny stray shading specks (e.g., Nano Banana shifting a single cheek/eyelid shadow facet during an accessory edit):
- **Oklab Perceptual ΔE + Quantized Palette-Index Diff**: Keep pixels inside the zone ROI only where **both** Oklab ΔE exceeds threshold (`> 0.08`) **and** the nearest 11-color palette index changed.
- **Explicit Negative Sub-ROIs (Exclusion Masks)**: Protect the eyes/nose/lips box during headgear and garment extraction, and protect the outer frame border during torso extraction.
- **Semantic Post-Tagging**: Automatically remap vertex `colorIdx` in face/hand/hair/lip ROIs to slots `11..18` while keeping eye sclera on `1` (`EYE_WHITE`) and pupils/lashes on `3` (`INK_DARK`).

### Design & Compatibility Rules
- **Forehead goggles vs. crowns**: Pair forehead goggles with top hats/caps/bare head only; pair crowns with spectacles, monocle, or bare eyes.
- **Avoid halo/back-of-head rays on tiaras**: Prompt headgear to sit cleanly *on top* of the head/brow rather than radiating behind the head.
- **No synthetic pasted hand overlay**: Always extract the real gripping fingers directly from the base mannequin PNG.

---

## 4. C++ Engine Integration: Dynamic `EMSH v3` Assembly Hook

In `src/render/vector_binary.cpp`, `VectorMesh::parse` already cleanly separates:
1. `palette[]` (`RGBA32` table)
2. `symbols[]` (quantized SoA delta-varint meshes with `uint8_t colorIdx` per vertex)
3. `cells[]` (list of 24-byte symbol instances: `symIdx, colOverride, instFlags, tx, ty, sx, sy, rot`)

### Proposed EatScript API (`sol.set_emsh_deck` or `sol.set_deck` extension)
Allow any `.eats` deck with `seeded: true` in `sol.define_deck({...})` to ship a single **`EMSH v3` symbol library blob** (`cellCount = 0`) and assemble the 54 cells dynamically in EatScript from `seed`:

```lua
sol.define_deck({
    id: "steampunk_modular",
    name: "Victorian Steampunk (Modular)",
    seeded: true,
    version: 1
})

-- Deterministic PRNG helper (top-level EatScript uses math.floor / abs / sin)
-- Builds 54 cells referencing symbol indices in symbol_blob + optional per-cell palette overrides
sol.set_emsh_deck(symbol_blob, cells, {
    format: "emshz",
    card_w: 360,
    card_h: 504,
    -- Optional deck-level palette overrides: { [slotIdx] = "#rrggbb" }
    -- Each cell in `cells` may also specify `palette = { [11] = "#...", ... }`
    -- to remap skin/hair/lip/suit accent slots per card with zero extra geometry!
})
```

### Required C++ Plumbing
1. **`VectorMesh::parseSymbols` / `VectorMesh::assembleCells`** (`src/render/vector_binary.cpp`):
   - Split symbol-table parsing from cell-instance expansion so EatScript can pass `cells` (each with `instances` + optional sparse `palette_overrides` map `uint8_t -> RGBA32`).
   - During instance expansion, resolve each vertex color via `cellPalette[sv.colorIdx]` (falling back to `basePalette[sv.colorIdx]`, or `colOverride` when `sv.colorIdx == 0xFF`).
2. **`DeckDef::supportsSeed` & Live Preview** (`src/render/card_texture_cache.cpp`, `src/render/table_renderer.cpp`, `src/ui/settings_dialog.cpp`):
   - Detect `seeded: true` / `supports_seed: true` in `CardTextureCache::scanDecksFolder` (mirroring `CardBackDesc::supportsSeed`).
   - Wire `deckSupportsSeed(...)` into Settings Dialog seed controls and live preview refresh in `updatePreviewCardByDef` (without clobbering `activeGpuVectorMesh_` during preview).

---

## 5. Projected 54-Card Modular Deck Size Budget (~85–110 KB Total)

| Component | Count | Est. `EMSHZ` | Notes |
| :--- | :---: | :---: | :--- |
| Suit-agnostic base mannequins (`J`, `Q`, `K`) | 3 | ~6.5 KB | 3-tone skin + 3-tone hair + inward hand |
| Real hand-front overlays (`J`, `Q`, `K`) | 3 | ~0.7 KB | Extracted from base mannequins |
| Alternate diverse faces (`3` per rank) | 9 | ~9.5 KB | Locked eye-line & head outline |
| Modular garments (`2–3` per rank) | 7 | ~14.0 KB | In-context torso pixel-diff |
| Headgear + Eyewear + Beards | ~15 | ~12.0 KB | Shared/per-rank in-context overlays |
| Chroma-keyed held props | 6 | ~10.0 KB | Scepter, rose, keystaff, sword, astrolabe, wrench |
| Frames + Suit Emblems + Ranks + Pips | ~25 | ~10.0 KB | Deterministic low-poly geometry |
| Hero Aces (4) + Modular Jokers (2 + hats/props) | 6+ | ~24.0 KB | Full bespoke hero centerpieces |
| **Total 54-Card Seeded Modular Deck** | — | **~87–105 KB** | **Infinite structural + facial + skin/hair/lip diversity** |

---

## 6. File & Asset Inventory

### Production Deck & Core Tracer
- `decks/steampunk_lowpoly.eats` — Completed 54-card **Victorian Steampunk (Low-Poly)** deck (**166.1 KB**, 39,314 tris, 11 colors, zero Beziers).
- `tools/build_steampunk_lowpoly_deck.py` — Full 54-card builder (Nano Banana 3 restyle + `PyTopo` + deterministic low-poly spot cards, chamfered ranks, faceted clockwork pips, `EMSH v3` packer, and 54-card preview renderer).
- `tools/compare_python_lowpoly_tracer.py` — Core `PyTopo` implementation (`quantize_and_despeckle`, `extract_topological_polygons`) + EatsTrace benchmark.

### Modular Seeded Queen POC
- `tools/pilot_modular_lowpoly_queen.py` — v1 chroma-key modular generator & shared helpers (`vectorize_chroma_part_pytopo`, `measure_sym_emshz`, `draw_sym`).
- `tools/pilot_modular_lowpoly_queen_v2.py` — v3 in-context multi-zone pixel-diff extractor & 8-seed showcase (`modular_queen_seeds_v3.jpg`).
- `tools/pilot_modular_lowpoly_queen_v3.py` — v4 semantic palette slots (skin/hair/lip/protected eye whites), Oklab + label-diff extraction, real hand-front overlay, and in-context facial diversity showcase (`modular_queen_seeds_v4.jpg`).

#!/usr/bin/env python3
"""
Proof-of-Concept: Modular Seeded Low-Poly Queen (Nano Banana 3 + PyTopo + EMSH v3)
===================================================================================
Demonstrates structural seeded randomization beyond simple color swaps:
  1. Generates 1 clean Base Queen (torso + face + hands, NO crown/eyewear/prop) from our
     verified low-poly Queen of Spades anchor.
  2. Generates 9 modular swappable parts on a clean flat chroma-magenta (#ff00ff) backdrop,
     style-locked to our exact 11-color outline-free low-poly Victorian Steampunk aesthetic:
       - 3 Headgear:  Spiked Brass Crown, Steampunk Top Hat, Celestial Astrolabe Tiara
       - 3 Eyewear:   Brass Goggles, Round Spectacles, Ornate Monocle
       - 3 Props:     Clockwork Scepter, Mechanical Crimson Rose, Brass Key-Staff
  3. Strips chroma backdrop, auto-anchors each part, and traces every part into its own
     tiny zero-Bezier EMSH v3 symbol via PyTopo.
  4. Renders an 8-seed showcase grid (4x2 double-headed cards) combining different
     headgear, eyewear, props, parametric face/prop scale & tilt, and per-part material
     palettes — plus exact KB-per-part EMSHZ measurements!
"""

import argparse
import concurrent.futures
import math
import os
import struct
import sys
import time
import zlib
from pathlib import Path
from typing import Dict, List, Tuple

import cv2
import mapbox_earcut as earcut
import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import deck_pipeline
from build_sol_classic import Palette, SymMesh, _write_var_u32, _zigzag
from build_steampunk_lowpoly_deck import (
    CARD_H,
    CARD_W,
    LOWPOLY_STEAMPUNK_PALETTE,
    _add_poly_to_sym,
    build_chamfered_rank_symbols,
    build_corner_pip_symbol,
)
from compare_python_lowpoly_tracer import (
    extract_topological_polygons,
    hex_to_rgb,
    quantize_and_despeckle,
)

# Palette + chroma key index 11 (#ff00ff) for clean part isolation
CHROMA_HEX = "#ff00ff"
CHROMA_PALETTE = LOWPOLY_STEAMPUNK_PALETTE + [CHROMA_HEX]

MODULAR_PARTS = {
    # Headgear (anchored bottom-center on forehead)
    "crown_brass": (
        "headgear",
        "An ornate spiked Victorian brass clockwork crown with a small faceted crimson ruby gem in the center and chunky angular brass battlements.",
    ),
    "hat_tophat": (
        "headgear",
        "A jaunty Victorian steampunk top hat in deep slate navy with a burnished brass hatband, a chunky 6-tooth octagonal brass gear badge, and a bold faceted crimson feather plume.",
    ),
    "tiara_astrolabe": (
        "headgear",
        "A regal celestial brass astrolabe diadem / sunburst tiara with sharp geometric gold rays, angular bronze crescent arcs, and a central faceted teal crystal.",
    ),
    # Eyewear (anchored center on eye bridge)
    "eye_goggles": (
        "eyewear",
        "A pair of chunky hexagonal brass steampunk goggles with faceted muted-teal glass lenses and a short bronze leather bridge strap, viewed slightly three-quarter right.",
    ),
    "eye_spectacles": (
        "eyewear",
        "A pair of crisp octagonal-rimmed Victorian brass spectacles with thin straight brass frames and translucent-looking pale teal faceted lenses, viewed slightly three-quarter right.",
    ),
    "eye_monocle": (
        "eyewear",
        "A single ornate octagonal brass steampunk monocle with a faceted teal lens on the right side and a short chunky geometric brass chain hanging cleanly down the right side.",
    ),
    # Held Props / Weapons (anchored near lower-center grip, tilted slightly right)
    "prop_scepter": (
        "prop",
        "A vertical ornate Victorian brass clockwork scepter topped with a bold chunky 8-tooth octagonal brass gear finial and a faceted crimson gem core.",
    ),
    "prop_rose": (
        "prop",
        "A vertical mechanical steampunk rose with bold angular faceted crimson-red petals, a straight burnished brass stem, and two sharp geometric gold leaves.",
    ),
    "prop_keystaff": (
        "prop",
        "A vertical ornate Victorian steampunk clockwork key-staff in burnished gold and bronze with a large geometric filigree bow top and chunky angular key teeth.",
    ),
}


def build_base_queen_prompt() -> str:
    return (
        "Modify this low-poly Victorian Steampunk Queen of Spades playing card (Image 1) to create a CLEAN MODULAR BASE MANNEQUIN:\n"
        "1. REMOVE her brass goggles completely (leave a clean forehead and clean eyebrows).\n"
        "2. REMOVE her headdress/crown completely (give her sleek, neat dark charcoal hair framing her face cleanly, leaving empty flat antique parchment #f3ead6 above her head).\n"
        "3. REMOVE the clockwork scepter from her right hand and the small gear wand from her left hand (keep her gloved/ivory hands empty in a clean royal pose inside the inner golden rectangular frame).\n"
        "4. KEEP EVERYTHING ELSE IDENTICAL: exact same outline-free flat-shaded low-poly geometric facet style, exact same regal face, eyes, crimson lips, velvet/navy/brass royal robes, horizontal waist sash at 50% height, double-headed mirrored layout, faceted spade emblem, golden inner frame, and flat antique cream parchment (#f3ead6) background.\n"
        "5. STRICTLY FLAT 11-COLOR PALETTE (zero black ink outlines, zero gradients, zero paper texture): "
        "#f3ead6, #fbf6ea, #c9b799, #141312, #1f3b4d, #3a6073, #d8a84e, #9e6b27, #6b3e19, #c81928, #7a111a."
    )


def build_part_prompt(part_name: str, category: str, desc: str) -> str:
    aspect_hint = {
        "headgear": "Center the headgear horizontally in the middle of the frame, filling ~65% of the width, viewed slightly three-quarter facing right to fit a Victorian playing card Queen's head.",
        "eyewear": "Center the eyewear horizontally in the middle of the frame, filling ~65% of the width, front-three-quarter angle matching a playing card Queen's face.",
        "prop": "Draw the prop standing diagonally/upright (tilted ~15 degrees clockwise) centered in the frame, filling ~80% of the height.",
    }[category]
    return (
        f"Draw ONLY this single isolated Victorian Steampunk playing-card modular accessory: {desc}\n\n"
        f"Image 1 is the LOCKED ultra-minimalist outline-free low-poly art style reference — match its exact LARGE flat-shaded straight-edged triangular facets, "
        f"ZERO black ink outlines, and bold geometric simplicity.\n\n"
        f"CRITICAL RULES:\n"
        f"1. ISOLATED OBJECT ON SOLID BRIGHT MAGENTA (#ff00ff): Place the single object centered on a 100% FLAT, UNIFORM, SOLID NEON MAGENTA (#ff00ff) background. "
        f"NO character, NO face, NO hands, NO card frame, NO drop shadow, NO glow, NO gradient on the background!\n"
        f"2. {aspect_hint}\n"
        f"3. STRAIGHT-EDGED LOW-POLY FACETS ONLY: Build the object strictly from ~15-45 bold, clean straight-edged polygons. ZERO black outlines, ZERO fine filigree, ZERO tiny specks, ZERO gradients.\n"
        f"4. STRICTLY FLAT PALETTE: Use ONLY flat solid colors from: #fbf6ea, #c9b799, #141312, #1f3b4d, #3a6073, #d8a84e, #9e6b27, #6b3e19, #c81928, #7a111a (plus #ff00ff ONLY for the solid background)."
    )


def generate_asset(name: str, prompt: str, ref_paths: List[str], out_png: Path, api_key: str, aspect: str = "1:1", force: bool = False) -> bool:
    if out_png.exists() and not force:
        print(f"  [skip] {out_png.name} cached")
        return True
    out_png.parent.mkdir(parents=True, exist_ok=True)
    for attempt in range(3):
        try:
            print(f"  [Nano Banana] Generating {name} (attempt {attempt + 1})...")
            img_bytes = deck_pipeline._call_raster_2k_rest(
                api_key=api_key,
                model_name="gemini-nano-banana-3",
                prompt_text=prompt,
                image_paths=ref_paths,
                aspect_ratio=aspect,
                image_size="1K" if aspect == "1:1" else "2K",
            )
            if img_bytes:
                out_png.write_bytes(img_bytes)
                print(f"  -> Saved {out_png.name} ({len(img_bytes):,} B)")
                return True
        except Exception as e:
            print(f"  -> Error on {name}: {e}")
            time.sleep((attempt + 1) * 4)
    return False


def vectorize_chroma_part_pytopo(
    png_path: Path,
    pal_idx: Dict[str, int],
    anchor_mode: str = "center",
    target_w: float = 100.0,
    rdp_eps: float = 1.6,
    work_size: int = 512,
) -> Tuple[SymMesh, float, float]:
    """
    Chroma-key (#ff00ff) + PyTopo vectorize an isolated modular part into a normalized SymMesh
    centered around its semantic anchor (0, 0):
      - 'bottom_center' (headgear): x=0 center, y=0 bottom edge
      - 'center' (eyewear): x=0, y=0 center
      - 'grip' (held prop): x=0 center, y=0 at 72% down from top (hand grip point)
    Returns (SymMesh, norm_w, norm_h).
    """
    im = Image.open(png_path).convert("RGB")
    im = im.resize((work_size, work_size), Image.Resampling.LANCZOS)
    arr = np.asarray(im)

    # Pre-mask obvious magenta pixels cleanly before bilateral filter so magenta never bleeds into edges
    r, g, b = arr[:, :, 0].astype(np.int32), arr[:, :, 1].astype(np.int32), arr[:, :, 2].astype(np.int32)
    is_mag = (r > 165) & (b > 165) & (g < 120) & ((r + b - 2 * g) > 190)
    # Dilate magenta mask by 1px to kill any thin purple AA fringe on silhouette
    kernel = np.ones((3, 3), np.uint8)
    is_mag = cv2.dilate(is_mag.astype(np.uint8), kernel, iterations=1) > 0

    arr_clean = arr.copy()
    arr_clean[is_mag] = (255, 0, 255)

    prot_indices = (
        CHROMA_PALETTE.index("#141312"),
        CHROMA_PALETTE.index("#c81928"),
    )
    reg_id, reg_col = quantize_and_despeckle(
        arr_clean,
        CHROMA_PALETTE,
        min_area_px=14,
        sliver_max_area=90,
        sliver_max_thickness=1.30,
        protected_colors=prot_indices,
        protected_min_area_px=5,
        bilateral_d=0,  # Zero blur so magenta never bleeds!
    )
    chroma_idx = len(LOWPOLY_STEAMPUNK_PALETTE)
    regions = extract_topological_polygons(reg_id, reg_col, rdp_eps=rdp_eps)

    # Find foreground bounding box across all non-chroma regions
    fg_xs, fg_ys = [], []
    for cidx_raw, loops in regions:
        if cidx_raw == chroma_idx:
            continue
        for lp in loops:
            for px, py in lp:
                fg_xs.append(px)
                fg_ys.append(py)
    if not fg_xs:
        return SymMesh(), 1.0, 1.0

    bx0, bx1 = min(fg_xs), max(fg_xs)
    by0, by1 = min(fg_ys), max(fg_ys)
    bw = max(bx1 - bx0, 1.0)
    bh = max(by1 - by0, 1.0)
    scale = target_w / bw

    if anchor_mode == "bottom_center":
        ax, ay = (bx0 + bx1) * 0.5, by1
    elif anchor_mode == "grip":
        ax, ay = (bx0 + bx1) * 0.5, by0 + bh * 0.68
    else:
        ax, ay = (bx0 + bx1) * 0.5, (by0 + by1) * 0.5

    sym = SymMesh()
    for cidx_raw, loops in regions:
        if cidx_raw == chroma_idx:
            continue
        cidx = pal_idx[LOWPOLY_STEAMPUNK_PALETTE[cidx_raw]]

        def signed_area(pts):
            a = 0.0
            n = len(pts)
            for i in range(n):
                x1, y1 = pts[i]
                x2, y2 = pts[(i + 1) % n]
                a += x1 * y2 - x2 * y1
            return 0.5 * a

        areas = [abs(signed_area(lp)) for lp in loops]
        outer_i = max(range(len(loops)), key=lambda i: areas[i])
        if areas[outer_i] < 1.0:
            continue
        ring_list = [loops[outer_i]] + [loops[i] for i in range(len(loops)) if i != outer_i and areas[i] >= 1.0]
        scaled_rings = [[((px - ax) * scale, (py - ay) * scale) for px, py in rg] for rg in ring_list]
        _add_poly_to_sym(sym, scaled_rings, cidx)

    return sym, bw * scale, bh * scale


def measure_sym_emshz(sym: SymMesh, q_max: int = 1023) -> Tuple[int, int, int]:
    """Measure exact compressed EMSH v3 bytes, verts, tris for a single modular SymMesh."""
    if not sym.verts or not sym.indices:
        return 0, 0, 0
    xs = [v[0] for v in sym.verts]
    ys = [v[1] for v in sym.verts]
    min_x, max_x = min(xs), max(xs)
    min_y, max_y = min(ys), max(ys)
    span_x = max(max_x - min_x, 1e-4)
    span_y = max(max_y - min_y, 1e-4)

    dedup_verts = []
    v_map = {}
    remap = [0] * len(sym.verts)
    for i, (x, y, cidx) in enumerate(sym.verts):
        qx = max(0, min(q_max, int(round((x - min_x) / span_x * float(q_max)))))
        qy = max(0, min(q_max, int(round((y - min_y) / span_y * float(q_max)))))
        key = (qx, qy, cidx & 0xFF)
        ni = v_map.get(key)
        if ni is None:
            ni = len(dedup_verts)
            v_map[key] = ni
            dedup_verts.append(key)
        remap[i] = ni

    dedup_indices = []
    for k in range(0, len(sym.indices), 3):
        a, b, c = remap[sym.indices[k]], remap[sym.indices[k + 1]], remap[sym.indices[k + 2]]
        if a != b and b != c and a != c:
            dedup_indices.extend((a, b, c))

    out = bytearray()
    out.extend(struct.pack("<ffffHIH", min_x, min_y, max_x, max_y, len(dedup_verts), len(dedup_indices), q_max))
    prev = 0
    for qx, _qy, _cidx in dedup_verts:
        _write_var_u32(out, _zigzag(qx - prev))
        prev = qx
    prev = 0
    for _qx, qy, _cidx in dedup_verts:
        _write_var_u32(out, _zigzag(qy - prev))
        prev = qy
    for _qx, _qy, cidx in dedup_verts:
        out.append(cidx)
    prev = 0
    for idx in dedup_indices:
        _write_var_u32(out, _zigzag(idx - prev))
        prev = idx
    return len(zlib.compress(bytes(out), level=9)), len(dedup_verts), len(dedup_indices) // 3


def draw_sym(draw: ImageDraw.ImageDraw, sym: SymMesh, pal_rgb: List[Tuple[int, int, int]],
             tx: float, ty: float, sx: float, sy: float, rot_deg: float, ss: float,
             rot180_card: bool = False) -> None:
    rad = math.radians(rot_deg)
    ca, sa = math.cos(rad), math.sin(rad)
    t_pts = []
    for vx, vy, _vc in sym.verts:
        lx, ly = vx * sx, vy * sy
        wx = lx * ca - ly * sa + tx
        wy = lx * sa + ly * ca + ty
        if rot180_card:
            wx = CARD_W - wx
            wy = CARD_H - wy
        t_pts.append((wx * ss, wy * ss))
    for k in range(0, len(sym.indices), 3):
        i0, i1, i2 = sym.indices[k], sym.indices[k + 1], sym.indices[k + 2]
        cidx = sym.verts[i0][2]
        draw.polygon([t_pts[i0], t_pts[i1], t_pts[i2]], fill=pal_rgb[cidx])


def main():
    ap = argparse.ArgumentParser(description="Modular Seeded Low-Poly Queen Proof of Concept.")
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args()

    style_anchor = Path("assets/deck_cards/steampunk_lowpoly/png/spades_12_queen.png")
    out_dir = Path("assets/deck_cards/modular_queen_pilot")
    png_dir = out_dir / "png"
    png_dir.mkdir(parents=True, exist_ok=True)

    api_key = deck_pipeline._load_gemini_api_key()
    if not api_key:
        print("Error: GEMINI_API_KEY not found.")
        sys.exit(1)

    print("=== Step 1: Generate Base Queen Mannequin + 9 Modular Parts via Nano Banana 3 ===")
    base_png = png_dir / "base_queen.png"
    if not generate_asset("base_queen", build_base_queen_prompt(), [str(style_anchor)], base_png, api_key, aspect="2:3", force=args.force):
        sys.exit(1)

    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as ex:
        futs = {}
        for pname, (cat, desc) in MODULAR_PARTS.items():
            p_out = png_dir / f"{pname}.png"
            prompt = build_part_prompt(pname, cat, desc)
            futs[ex.submit(generate_asset, pname, prompt, [str(style_anchor)], p_out, api_key, "1:1", args.force)] = pname
        for f in concurrent.futures.as_completed(futs):
            if not f.result():
                print(f"Failed generating {futs[f]}")
                sys.exit(1)

    print("\n=== Step 2: Vectorize Base Queen + 9 Modular Parts with PyTopo ===")
    pal_idx = {hx: i for i, hx in enumerate(LOWPOLY_STEAMPUNK_PALETTE)}

    # Vectorize base Queen top half (exact same PyTopo as our deck!)
    from build_steampunk_lowpoly_deck import vectorize_hero_card_pytopo
    base_sym = vectorize_hero_card_pytopo(base_png, "spades_12_queen", pal_idx, rdp_eps=1.65, work_width=720)
    b_kb, b_v, b_t = measure_sym_emshz(base_sym)
    print(f"  [base_queen]       EMSHZ={b_kb/1024:.2f} KB ({b_t:4d} tris, {b_v:4d} verts)")

    part_syms: Dict[str, SymMesh] = {}
    total_parts_bytes = 0
    for pname, (cat, _desc) in MODULAR_PARTS.items():
        if cat == "headgear":
            sym, _, _ = vectorize_chroma_part_pytopo(png_dir / f"{pname}.png", pal_idx, anchor_mode="bottom_center", target_w=108.0)
        elif cat == "eyewear":
            sym, _, _ = vectorize_chroma_part_pytopo(png_dir / f"{pname}.png", pal_idx, anchor_mode="center", target_w=72.0)
        else:
            sym, _, _ = vectorize_chroma_part_pytopo(png_dir / f"{pname}.png", pal_idx, anchor_mode="grip", target_w=64.0)
        kb, v, t = measure_sym_emshz(sym)
        total_parts_bytes += kb
        part_syms[pname] = sym
        print(f"  [{pname:<16s}] EMSHZ={kb/1024:.2f} KB ({t:4d} tris, {v:4d} verts)")

    print(f"  -> Total for Base + ALL 9 Modular Parts = {(b_kb + total_parts_bytes)/1024:.2f} KB EMSHZ!")

    print("\n=== Step 3: Render 8-Seed Combinatorial Modular Queen Showcase ===")
    # Anchor coordinates in 360x504 card space (matching our Queen of Spades proportions)
    HEAD_X, FOREHEAD_Y = 228.0, 74.0
    EYE_X, EYE_Y = 236.0, 96.0
    HAND_R_X, HAND_R_Y = 278.0, 200.0

    # Curated palette themes to pair with structural seed variations
    palettes = [
        ("Brass & Navy",     ["#f3ead6","#fbf6ea","#c9b799","#141312","#1f3b4d","#3a6073","#d8a84e","#9e6b27","#6b3e19","#c81928","#7a111a"]),
        ("Silver & Emerald", ["#f6f2e8","#fffdf8","#cfc8b8","#141312","#1c4a3b","#2e7d64","#cfd6de","#8a95a3","#4c5663","#c81928","#7a111a"]),
        ("Copper & Plum",    ["#ebdcb9","#f7eedc","#bda57e","#141312","#432145","#7a4999","#df8e72","#a8553b","#6c2f1e","#b81838","#6e0f24"]),
        ("Verdigris & Teal", ["#eceee8","#f9faf6","#bec4bc","#141312","#1d2e5c","#3b8ea5","#7fb5a3","#4b8071","#2c5047","#d42c1c","#821810"]),
    ]

    # 8 distinct seeded combinations: (label, headgear, eyewear, prop, pal_idx, hat_scale, hat_rot, prop_scale, prop_rot)
    seeds = [
        ("Seed #1: Crown + Goggles + Scepter",    "crown_brass",     "eye_goggles",    "prop_scepter",  0, 1.02, -3.0, 1.05,  6.0),
        ("Seed #2: Top Hat + Spectacles + Rose",  "hat_tophat",      "eye_spectacles", "prop_rose",     1, 1.06, -5.0, 1.08,  8.0),
        ("Seed #3: Astrolabe + Monocle + Key",    "tiara_astrolabe", "eye_monocle",    "prop_keystaff", 2, 1.08,  2.0, 1.05,  5.0),
        ("Seed #4: Top Hat + Goggles + Scepter",  "hat_tophat",      "eye_goggles",    "prop_scepter",  3, 0.96,  4.0, 1.12, 10.0),
        ("Seed #5: Crown + Spectacles + Key",     "crown_brass",     "eye_spectacles", "prop_keystaff", 1, 1.08,  1.0, 0.96,  3.0),
        ("Seed #6: Astrolabe + Goggles + Rose",   "tiara_astrolabe", "eye_goggles",    "prop_rose",     0, 1.00, -4.0, 1.04,  9.0),
        ("Seed #7: Crown + None + Rose",          "crown_brass",     None,             "prop_rose",     2, 1.04, -2.0, 1.10,  7.0),
        ("Seed #8: Top Hat + Monocle + Key",      "hat_tophat",      "eye_monocle",    "prop_keystaff", 3, 1.02, -6.0, 1.00,  4.0),
    ]

    rank_q = build_chamfered_rank_symbols(pal_idx["#141312"])["Q"]
    pip_sp = build_corner_pip_symbol("spades", pal_idx)

    cw, ch = 360, 504
    pad = 24
    hdr = 34
    cols, rows = 4, 2
    sheet = Image.new("RGB", (pad + cols * (cw + pad), pad + rows * (ch + hdr + pad)), (24, 26, 30))
    sdraw = ImageDraw.Draw(sheet)

    ss = 2.0
    for idx, (lbl, hg, ew, pr, p_i, h_sc, h_rot, p_sc, p_rot) in enumerate(seeds):
        pal_name, pal_hex = palettes[p_i]
        pal_rgb = [hex_to_rgb(h) for h in pal_hex]
        card = Image.new("RGB", (int(CARD_W * ss), int(CARD_H * ss)), pal_rgb[0])
        cdraw = ImageDraw.Draw(card)

        for rot180 in (False, True):
            # 1. Base Queen torso + face
            draw_sym(cdraw, base_sym, pal_rgb, 0.0, 0.0, 1.0, 1.0, 0.0, ss, rot180_card=rot180)
            # 2. Eyewear (goggles sit slightly higher on forehead vs spectacles/monocle on eyes)
            if ew:
                ey = FOREHEAD_Y - 2.0 if ew == "eye_goggles" else EYE_Y
                ex = EYE_X - 4.0 if ew == "eye_goggles" else EYE_X
                draw_sym(cdraw, part_syms[ew], pal_rgb, ex, ey, 1.0, 1.0, -2.0, ss, rot180_card=rot180)
            # 3. Headgear (crown / top hat / astrolabe tiara)
            if hg:
                hy = FOREHEAD_Y - 12.0 if ew == "eye_goggles" else FOREHEAD_Y + 2.0
                draw_sym(cdraw, part_syms[hg], pal_rgb, HEAD_X, hy, h_sc, h_sc, h_rot, ss, rot180_card=rot180)
            # 4. Held Prop / Weapon extending dynamically past the right frame!
            if pr:
                draw_sym(cdraw, part_syms[pr], pal_rgb, HAND_R_X, HAND_R_Y, p_sc, p_sc, p_rot, ss, rot180_card=rot180)
            # 5. Crisp corner Q + Spade pip
            draw_sym(cdraw, rank_q, pal_rgb, 26.0, 44.0, 1.24, 1.38, 0.0, ss, rot180_card=rot180)
            draw_sym(cdraw, pip_sp, pal_rgb, 26.0, 92.0, 1.26, 1.26, 0.0, ss, rot180_card=rot180)

        card_sm = card.resize((cw, ch), Image.Resampling.LANCZOS)
        c = idx % cols
        r = idx // cols
        x0 = pad + c * (cw + pad)
        y0 = pad + r * (ch + hdr + pad)
        sdraw.text((x0 + 4, y0 + 10), f"{lbl} ({pal_name})", fill=(235, 232, 222))
        sheet.paste(card_sm, (x0, y0 + hdr))

    out_jpg = out_dir / "modular_queen_seeds.jpg"
    sheet.save(out_jpg, "JPEG", quality=93)
    print(f"\nSaved 8-seed modular showcase: {out_jpg}")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""
Proof-of-Concept v2: In-Context Pixel-Diff Modular Low-Poly Queen + Gripping Hand
=================================================================================
Solves 3D perspective, scale, and alignment drift completely:
  1. Passes `base_queen.png` directly to Nano Banana 3 and asks it to place ONLY the
     accessory (headgear or eyewear) directly onto her exact head/eyes at her exact
     3/4 perspective angle, leaving the rest of the card unchanged.
  2. Pixel-diff extraction (`|with_part - base_queen|`) inside a clean ROI isolates
     ONLY the newly added accessory pixels -> PyTopo traces them directly in card
     coordinates [0..360] x [0..252] with ZERO manual positioning or perspective drift!
  3. Adds a crisp ~0.3 KB faceted low-poly `hand_grip` overlay symbol layered on top
     of each held prop (base_queen -> prop -> hand_grip) so every scepter/rose/key-staff
     passes cleanly through her gripped gloved hand!
"""

import argparse
import concurrent.futures
import os
import sys
import time
from pathlib import Path
from typing import Dict, List, Tuple

import cv2
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import deck_pipeline
from build_sol_classic import SymMesh
from build_steampunk_lowpoly_deck import (
    CARD_H,
    CARD_W,
    LOWPOLY_STEAMPUNK_PALETTE,
    _add_poly_to_sym,
    build_chamfered_rank_symbols,
    build_corner_pip_symbol,
    vectorize_hero_card_pytopo,
)
from compare_python_lowpoly_tracer import (
    extract_topological_polygons,
    hex_to_rgb,
    quantize_and_despeckle,
)
from pilot_modular_lowpoly_queen import (
    CHROMA_PALETTE,
    draw_sym,
    measure_sym_emshz,
    vectorize_chroma_part_pytopo,
)

# In-context accessories: (category, ROI in top-half normalized coords (x0, y0, x1, y1), edit prompt)
IN_CONTEXT_PARTS = {
    "crown_brass": (
        "headgear",
        (0.38, 0.00, 0.88, 0.36),
        "Add ONLY an ornate spiked Victorian brass clockwork crown with a small faceted crimson center gem resting naturally and level on the top of her head (matching her exact 3/4 facing-right head angle). Keep her face, eyes, hair below the crown, robes, frame, spade emblem, and everything else 100% IDENTICAL to Image 1!",
    ),
    "hat_tophat": (
        "headgear",
        (0.38, 0.00, 0.90, 0.38),
        "Add ONLY a stylish Victorian steampunk top hat in deep slate navy with a burnished brass hatband, a chunky 6-tooth octagonal brass gear badge, and a small crimson feather plume resting naturally on the top of her head (matching her exact 3/4 facing-right head angle). Keep her face, eyes, hair below the hat brim, robes, frame, spade emblem, and everything else 100% IDENTICAL to Image 1!",
    ),
    "tiara_astrolabe": (
        "headgear",
        (0.38, 0.00, 0.88, 0.36),
        "Add ONLY a regal celestial brass astrolabe diadem / sunburst tiara with sharp geometric gold rays and a central faceted teal crystal resting naturally and level across the top of her forehead/crown (matching her exact 3/4 facing-right head angle, NOT tilted backward). Keep her face, eyes, hair below the tiara, robes, frame, spade emblem, and everything else 100% IDENTICAL to Image 1!",
    ),
    "eye_goggles": (
        "eyewear",
        (0.45, 0.08, 0.84, 0.36),
        "Add ONLY a pair of chunky hexagonal brass steampunk goggles with faceted muted-teal glass lenses resting snugly across her forehead right above her eyebrows (matching her exact 3/4 facing-right head angle). Keep her eyes, nose, lips, hair, robes, frame, and everything else 100% IDENTICAL to Image 1!",
    ),
    "eye_spectacles": (
        "eyewear",
        (0.45, 0.14, 0.84, 0.44),
        "Add ONLY a pair of crisp octagonal-rimmed Victorian brass spectacles with thin straight brass frames and translucent pale-teal lenses sitting naturally across the bridge of her nose directly over both of her eyes (matching her exact 3/4 facing-right perspective, just like steampunk goggles fit her face). Keep her eyes visible, hair, robes, frame, and everything else 100% IDENTICAL to Image 1!",
    ),
    "eye_monocle": (
        "eyewear",
        (0.45, 0.14, 0.86, 0.50),
        "Add ONLY a SMALL, properly-proportioned single octagonal brass steampunk monocle fitted snugly over ONLY her left eye (the eye on the viewer's right side of her face, matching her exact 3/4 perspective) with a short thin geometric brass chain draping down her right cheek. Do NOT cover her other eye or nose! Keep everything else 100% IDENTICAL to Image 1!",
    ),
}


def build_in_context_prompt(edit_instruction: str) -> str:
    return (
        f"Edit this outline-free low-poly Victorian Steampunk Queen playing card (Image 1):\n"
        f"{edit_instruction}\n\n"
        f"STRICT CONSISTENCY RULES:\n"
        f"1. PIXEL-LOCKED PRESERVATION: Do NOT move, resize, recolor, or alter the Queen's face, expression, robes, hands, "
        f"rectangular golden frame, spade emblem, corner Q, or flat antique parchment (#f3ead6) background. ONLY add the requested accessory!\n"
        f"2. MATCH EXACT LOW-POLY STYLE: Outline-free flat-shaded straight-edged geometric polygons ONLY. ZERO black ink outlines, "
        f"ZERO gradients, ZERO drop shadows, ZERO blur, ZERO texture.\n"
        f"3. LOCKED 11-COLOR PALETTE: #f3ead6, #fbf6ea, #c9b799, #141312, #1f3b4d, #3a6073, #d8a84e, #9e6b27, #6b3e19, #c81928, #7a111a."
    )


def generate_in_context_part(name: str, base_png: Path, out_png: Path, edit_inst: str, api_key: str, force: bool = False) -> bool:
    if out_png.exists() and not force:
        print(f"  [skip] {out_png.name} cached")
        return True
    out_png.parent.mkdir(parents=True, exist_ok=True)
    prompt = build_in_context_prompt(edit_inst)
    for attempt in range(3):
        try:
            print(f"  [Nano Banana IC] Generating {name} (attempt {attempt + 1})...")
            img_bytes = deck_pipeline._call_raster_2k_rest(
                api_key=api_key,
                model_name="gemini-nano-banana-3",
                prompt_text=prompt,
                image_paths=[str(base_png)],
                aspect_ratio="2:3",
                image_size="2K",
            )
            if img_bytes:
                out_png.write_bytes(img_bytes)
                print(f"  -> Saved {out_png.name} ({len(img_bytes):,} B)")
                return True
        except Exception as e:
            print(f"  -> Error on {name}: {e}")
            time.sleep((attempt + 1) * 4)
    return False


def extract_in_context_part_pytopo(
    base_png: Path,
    part_png: Path,
    roi_norm: Tuple[float, float, float, float],
    pal_idx: Dict[str, int],
    rdp_eps: float = 1.55,
    work_w: int = 720,
) -> SymMesh:
    """
    Extract ONLY the newly added accessory from `part_png` by pixel-diffing against `base_png`
    inside `roi_norm` on the top half (720x504), then trace with PyTopo directly in card coords
    [0..360] x [0..252] -> ZERO manual positioning or perspective drift!
    """
    work_h_full = int(round(work_w * (CARD_H / CARD_W)))  # 1008
    half_h = work_h_full // 2  # 504

    base_im = Image.open(base_png).convert("RGB").resize((work_w, work_h_full), Image.Resampling.LANCZOS).crop((0, 0, work_w, half_h))
    part_im = Image.open(part_png).convert("RGB").resize((work_w, work_h_full), Image.Resampling.LANCZOS).crop((0, 0, work_w, half_h))

    base_arr = np.asarray(base_im, dtype=np.float32)
    part_arr = np.asarray(part_im, dtype=np.float32)

    # Perceptual RGB Euclidean diff
    diff = np.sqrt(np.sum((part_arr - base_arr) ** 2, axis=-1))

    # Restrict strictly to ROI
    rx0, ry0, rx1, ry1 = roi_norm
    roi_mask = np.zeros((half_h, work_w), dtype=bool)
    roi_mask[int(half_h * ry0) : int(half_h * ry1), int(work_w * rx0) : int(work_w * rx1)] = True

    # Threshold diff & clean small jitter specks
    fg = (diff > 28.0) & roi_mask
    # Morphological close (small 3x3) to bridge 1-2px color matches inside the accessory, then fill tiny holes
    k3 = np.ones((3, 3), np.uint8)
    fg = cv2.morphologyEx(fg.astype(np.uint8), cv2.MORPH_CLOSE, k3) > 0
    fg = ndimage.binary_fill_holes(fg)

    # Keep only meaningful connected components (drop tiny compression jitter specks < 30 px^2)
    lbl, n = ndimage.label(fg)
    if n > 0:
        areas = np.bincount(lbl.ravel())
        keep = areas >= 30
        keep[0] = False
        fg = keep[lbl]

    # Build chroma-masked image (non-accessory pixels -> #ff00ff)
    masked = np.asarray(part_im).copy()
    masked[~fg] = (255, 0, 255)

    prot_indices = (
        CHROMA_PALETTE.index("#141312"),
        CHROMA_PALETTE.index("#c81928"),
    )
    reg_id, reg_col = quantize_and_despeckle(
        masked,
        CHROMA_PALETTE,
        min_area_px=12,
        sliver_max_area=75,
        sliver_max_thickness=1.25,
        protected_colors=prot_indices,
        protected_min_area_px=4,
        bilateral_d=0,
    )
    chroma_idx = len(LOWPOLY_STEAMPUNK_PALETTE)
    regions = extract_topological_polygons(reg_id, reg_col, rdp_eps=rdp_eps)

    sx = CARD_W / float(work_w)
    sy = (CARD_H * 0.5) / float(half_h)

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
        scaled_rings = [[(px * sx, py * sy) for px, py in rg] for rg in ring_list]
        _add_poly_to_sym(sym, scaled_rings, cidx)

    return sym


def build_gripping_hand_symbol(pal_idx: Dict[str, int]) -> SymMesh:
    """
    Crisp faceted low-poly gloved gripping hand + brass cuff centered at (0,0) grip point.
    Drawn ON TOP of any held prop so scepters, roses, and key-staves pass cleanly through her fingers!
    """
    sym = SymMesh()
    c_ivory = pal_idx["#fbf6ea"]
    c_parch = pal_idx["#f3ead6"]
    c_shad = pal_idx["#c9b799"]
    c_gold = pal_idx["#d8a84e"]
    c_bronze = pal_idx["#9e6b27"]
    c_dark = pal_idx["#6b3e19"]
    c_cloak = pal_idx["#1f3b4d"]

    # Short sleeve + brass wrist cuff extending lower-right from grip
    _add_poly_to_sym(sym, [[(6, 4), (24, 14), (16, 30), (-2, 18)]], c_cloak)
    _add_poly_to_sym(sym, [[(4, 2), (16, 10), (10, 22), (-2, 14)]], c_bronze)
    _add_poly_to_sym(sym, [[(4, 2), (13, 8), (9, 14), (0, 8)]], c_gold)

    # Palm / knuckle base
    _add_poly_to_sym(sym, [[(-10, -8), (6, -12), (12, 2), (2, 12), (-10, 8)]], c_parch)
    # 4 curled faceted fingers wrapping OVER the prop shaft (x=-10..+5, y=-11..+9)
    for fi, fy in enumerate([-9.0, -3.5, 2.0, 7.2]):
        _add_poly_to_sym(sym, [[(-11, fy - 2.2), (3, fy - 3.0), (5, fy + 1.8), (-9, fy + 2.4)]], c_ivory if fi < 2 else c_parch)
        _add_poly_to_sym(sym, [[(-9, fy + 1.4), (5, fy + 0.8), (4, fy + 2.5), (-8, fy + 2.8)]], c_shad)
    # Thumb wrapping upward on the inside
    _add_poly_to_sym(sym, [[(-4, -12), (7, -14), (10, -6), (2, -5)]], c_ivory)
    _add_poly_to_sym(sym, [[(2, -5), (10, -6), (8, -2), (1, -2)]], c_shad)
    # Subtle bronze cuff rivet
    _add_poly_to_sym(sym, [[(7, 12), (11, 12), (11, 16), (7, 16)]], c_dark)
    return sym


IN_CONTEXT_OUTFITS = {
    "outfit_admiral": (
        (0.14, 0.44, 0.88, 1.00),
        "Redesign ONLY her royal torso garment/outfit below her chin into a bold Victorian Airship Admiral double-breasted jacket with chunky angular gold shoulder epaulets, crisp geometric brass-trimmed lapels, and bold diagonal brass buttons across her chest. Keep her head, face, eyes, hair, both hands' positions, rectangular golden frame, spade emblem, and everything else 100% IDENTICAL to Image 1!",
    ),
    "outfit_corset": (
        (0.14, 0.44, 0.88, 1.00),
        "Redesign ONLY her royal torso garment/outfit below her chin into a bold Steampunk brass-plated corset bodice with a large chunky 8-tooth octagonal brass gear medallion at center chest, layered angular copper/bronze shoulder pauldrons, and bold crimson sash panels. Keep her head, face, eyes, hair, both hands' positions, rectangular golden frame, spade emblem, and everything else 100% IDENTICAL to Image 1!",
    ),
}

BASE_HANDS_IN_PROMPT = (
    "Edit ONLY the arm and hand placement of this low-poly Victorian Steampunk Queen playing card (Image 1): "
    "bring BOTH of her ivory hands slightly inward toward the center of her torso (about 40 pixels closer to center on each side) "
    "in a neat, natural royal closed-grip posture (right hand ready to hold a vertical scepter/rose shaft cleanly). "
    "CRITICAL: Keep her head, face, eyes, hair, neck, golden rectangular frame, spade emblem, corner Q, and horizontal waist sash 100% PIXEL-LOCKED and IDENTICAL to Image 1!"
)


def main():
    ap = argparse.ArgumentParser(description="Modular Queen v3: In-Context Pixel-Diff + Inward Hands + Modular Garments.")
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args()

    out_dir = Path("assets/deck_cards/modular_queen_pilot")
    png_dir = out_dir / "png"
    ic_dir = out_dir / "png_in_context"
    ic_dir.mkdir(parents=True, exist_ok=True)

    base_png_orig = png_dir / "base_queen.png"
    base_png_v2 = ic_dir / "base_queen_hands_in.png"
    if not base_png_orig.exists():
        print(f"Error: {base_png_orig} not found. Run pilot_modular_lowpoly_queen.py first.")
        sys.exit(1)

    api_key = deck_pipeline._load_gemini_api_key()
    if not api_key:
        print("Error: GEMINI_API_KEY not found.")
        sys.exit(1)

    print("=== Step 1: Generate Inward-Hand Base Queen + 2 Modular Garments (preserving all head/eye parts!) ===")
    if not generate_in_context_part("base_queen_hands_in", base_png_orig, base_png_v2, BASE_HANDS_IN_PROMPT, api_key, args.force):
        sys.exit(1)

    with concurrent.futures.ThreadPoolExecutor(max_workers=3) as ex:
        futs = {}
        for name, (_cat, _roi, inst) in IN_CONTEXT_PARTS.items():
            futs[ex.submit(generate_in_context_part, name, base_png_orig, ic_dir / f"{name}_ic.png", inst, api_key, args.force)] = name
        for oname, (_roi, inst) in IN_CONTEXT_OUTFITS.items():
            futs[ex.submit(generate_in_context_part, oname, base_png_v2, ic_dir / f"{oname}_ic.png", inst, api_key, args.force)] = oname
        for f in concurrent.futures.as_completed(futs):
            if not f.result():
                print(f"Failed generating {futs[f]}")
                sys.exit(1)

    print("\n=== Step 2: Pixel-Diff + PyTopo Extraction (Exact Card Coordinates!) ===")
    pal_idx = {hx: i for i, hx in enumerate(LOWPOLY_STEAMPUNK_PALETTE)}

    base_sym = vectorize_hero_card_pytopo(base_png_v2, "spades_12_queen", pal_idx, rdp_eps=1.65, work_width=720)
    b_kb, b_v, b_t = measure_sym_emshz(base_sym)
    print(f"  [base_queen_v2   ] EMSHZ={b_kb/1024:.2f} KB ({b_t:4d} tris, {b_v:4d} verts)")

    ic_syms: Dict[str, SymMesh] = {}
    total_kb = b_kb
    for name, (_cat, roi, _inst) in IN_CONTEXT_PARTS.items():
        if name == "tiara_astrolabe":
            continue
        sym = extract_in_context_part_pytopo(base_png_orig, ic_dir / f"{name}_ic.png", roi, pal_idx)
        kb, v, t = measure_sym_emshz(sym)
        total_kb += kb
        ic_syms[name] = sym
        print(f"  [{name:<16s}] EMSHZ={kb/1024:.2f} KB ({t:4d} tris, {v:4d} verts) [in-context head/eye]")

    outfit_syms: Dict[str, SymMesh] = {}
    for oname, (roi, _inst) in IN_CONTEXT_OUTFITS.items():
        sym = extract_in_context_part_pytopo(base_png_v2, ic_dir / f"{oname}_ic.png", roi, pal_idx)
        kb, v, t = measure_sym_emshz(sym)
        total_kb += kb
        outfit_syms[oname] = sym
        print(f"  [{oname:<16s}] EMSHZ={kb/1024:.2f} KB ({t:4d} tris, {v:4d} verts) [in-context garment]")

    # Reuse our 3 crisp props (shifted ~10px inward to align with the inward hand!)
    prop_syms: Dict[str, SymMesh] = {}
    for pname in ("prop_scepter", "prop_rose", "prop_keystaff"):
        sym, _, _ = vectorize_chroma_part_pytopo(png_dir / f"{pname}.png", pal_idx, anchor_mode="grip", target_w=64.0)
        kb, v, t = measure_sym_emshz(sym)
        total_kb += kb
        prop_syms[pname] = sym
        print(f"  [{pname:<16s}] EMSHZ={kb/1024:.2f} KB ({t:4d} tris, {v:4d} verts)")

    print(f"  -> Total Base + 2 Garments + 5 Head/Eye Parts + 3 Props = {total_kb/1024:.2f} KB EMSHZ!")

    print("\n=== Step 3: Render 8-Seed Modular Showcase v3 ===")
    # Hand moved ~40px inward in 2K (~10px inward in 360px card space: 276 -> 266)
    HAND_R_X, HAND_R_Y = 266.0, 200.0

    palettes = [
        ("Brass & Navy",     ["#f3ead6","#fbf6ea","#c9b799","#141312","#1f3b4d","#3a6073","#d8a84e","#9e6b27","#6b3e19","#c81928","#7a111a"]),
        ("Silver & Emerald", ["#f6f2e8","#fffdf8","#cfc8b8","#141312","#1c4a3b","#2e7d64","#cfd6de","#8a95a3","#4c5663","#c81928","#7a111a"]),
        ("Copper & Plum",    ["#ebdcb9","#f7eedc","#bda57e","#141312","#432145","#7a4999","#df8e72","#a8553b","#6c2f1e","#b81838","#6e0f24"]),
        ("Verdigris & Teal", ["#eceee8","#f9faf6","#bec4bc","#141312","#1d2e5c","#3b8ea5","#7fb5a3","#4b8071","#2c5047","#d42c1c","#821810"]),
    ]

    # (label, outfit, headgear, eyewear, prop, pal_idx, prop_scale, prop_rot)
    seeds = [
        ("Seed #1: Robe + Crown + Specs + Scepter",     None,             "crown_brass", "eye_spectacles", "prop_scepter",  0, 1.04, 6.0),
        ("Seed #2: Admiral + Top Hat + Specs + Rose",   "outfit_admiral", "hat_tophat",  "eye_spectacles", "prop_rose",     1, 1.06, 8.0),
        ("Seed #3: Corset + Crown + Monocle + Key",     "outfit_corset",  "crown_brass", "eye_monocle",    "prop_keystaff", 2, 1.04, 5.0),
        ("Seed #4: Admiral + Top Hat + Goggles + Scep", "outfit_admiral", "hat_tophat",  "eye_goggles",    "prop_scepter",  3, 1.08, 9.0),
        ("Seed #5: Corset + Crown + Bare + Key",        "outfit_corset",  "crown_brass", None,             "prop_keystaff", 1, 0.98, 4.0),
        ("Seed #6: Robe + Top Hat + Goggles + Rose",    None,             "hat_tophat",  "eye_goggles",    "prop_rose",     0, 1.04, 8.0),
        ("Seed #7: Admiral + Crown + Bare + Rose",      "outfit_admiral", "crown_brass", None,             "prop_rose",     2, 1.08, 7.0),
        ("Seed #8: Corset + Top Hat + Monocle + Key",   "outfit_corset",  "hat_tophat",  "eye_monocle",    "prop_keystaff", 3, 1.02, 5.0),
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
    for idx, (lbl, outf, hg, ew, pr, p_i, p_sc, p_rot) in enumerate(seeds):
        pal_name, pal_hex = palettes[p_i]
        pal_rgb = [hex_to_rgb(h) for h in pal_hex]
        card = Image.new("RGB", (int(CARD_W * ss), int(CARD_H * ss)), pal_rgb[0])
        cdraw = ImageDraw.Draw(card)

        for rot180 in (False, True):
            # 1. Base Queen (inward hands)
            draw_sym(cdraw, base_sym, pal_rgb, 0.0, 0.0, 1.0, 1.0, 0.0, ss, rot180_card=rot180)
            # 2. Optional Modular Garment Overlay (exact card coords!)
            if outf:
                draw_sym(cdraw, outfit_syms[outf], pal_rgb, 0.0, 0.0, 1.0, 1.0, 0.0, ss, rot180_card=rot180)
            # 3. In-Context Headgear at exact (0, 0) card coords!
            if hg:
                draw_sym(cdraw, ic_syms[hg], pal_rgb, 0.0, 0.0, 1.0, 1.0, 0.0, ss, rot180_card=rot180)
            # 4. In-Context Eyewear at exact (0, 0) card coords!
            if ew:
                draw_sym(cdraw, ic_syms[ew], pal_rgb, 0.0, 0.0, 1.0, 1.0, 0.0, ss, rot180_card=rot180)
            # 5. Held Prop aligned with inward hand
            if pr:
                draw_sym(cdraw, prop_syms[pr], pal_rgb, HAND_R_X, HAND_R_Y, p_sc, p_sc, p_rot, ss, rot180_card=rot180)
            # 6. Corner Q + Spade pip
            draw_sym(cdraw, rank_q, pal_rgb, 26.0, 44.0, 1.24, 1.38, 0.0, ss, rot180_card=rot180)
            draw_sym(cdraw, pip_sp, pal_rgb, 26.0, 92.0, 1.26, 1.26, 0.0, ss, rot180_card=rot180)

        card_sm = card.resize((cw, ch), Image.Resampling.LANCZOS)
        c = idx % cols
        r = idx // cols
        x0 = pad + c * (cw + pad)
        y0 = pad + r * (ch + hdr + pad)
        sdraw.text((x0 + 4, y0 + 10), f"{lbl} ({pal_name})", fill=(235, 232, 222))
        sheet.paste(card_sm, (x0, y0 + hdr))

    out_jpg = out_dir / "modular_queen_seeds_v3.jpg"
    sheet.save(out_jpg, "JPEG", quality=93)
    print(f"\nSaved v3 8-seed modular showcase: {out_jpg}")


if __name__ == "__main__":
    main()

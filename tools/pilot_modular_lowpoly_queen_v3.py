#!/usr/bin/env python3
"""
Modular Low-Poly Queen POC v3 (Showcase v4)
===========================================
Implements the refined pipeline from docs/pipelines/LOWPOLY_MODULAR_DECK_PIPELINE.md:
  1. 19-Slot Semantic Palette (0..10 base + 11..13 SKIN + 14..16 HAIR + 17..18 LIPS)
     with exterior-only parchment flood-fill (preserving interior skin midtones)
     and protected eye sclera (EYE_WHITE) & pupils (INK_DARK).
  2. In-Context Facial Diversity (3 alternate faces with locked eye-centers & head
     outline -> 100% compatible with all headgear & eyewear, ~1 KB each).
  3. Oklab perceptual dE + quantized palette-index pixel-diff extraction with
     explicit exclusion masks (eliminates stray eyelid/cheek bleed).
  4. Real Hand-Front Overlay extracted directly from base_queen_hands_in.png
     so held props pass cleanly through her real Nano Banana fingers.
  5. Renders a 12-seed showcase (modular_queen_seeds_v4.jpg) covering diverse faces,
     realistic hair colors, skin tones (pale white -> light brown), lip colors
     (deep plum -> light coral), outfits, headgear, eyewear, and held props.
"""

import argparse
import concurrent.futures
import os
import sys
import time
from pathlib import Path
from typing import Dict, List, Optional, Tuple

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
)
from compare_python_lowpoly_tracer import (
    extract_topological_polygons,
    hex_to_rgb,
    quantize_and_despeckle,
)


def rgb_to_oklab(srgb: np.ndarray) -> np.ndarray:
    """Convert sRGB array in [0..1] (..., 3) to Oklab (..., 3)."""
    lin = np.where(srgb <= 0.04045, srgb / 12.92, ((srgb + 0.055) / 1.055) ** 2.4)
    r, g, b = lin[..., 0], lin[..., 1], lin[..., 2]
    l = np.cbrt(np.maximum(0.0, 0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b))
    m = np.cbrt(np.maximum(0.0, 0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b))
    s = np.cbrt(np.maximum(0.0, 0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b))
    L = 0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s
    a = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s
    bb = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s
    return np.stack([L, a, bb], axis=-1)
from pilot_modular_lowpoly_queen import (
    CHROMA_PALETTE,
    draw_sym,
    measure_sym_emshz,
    vectorize_chroma_part_pytopo,
)
from pilot_modular_lowpoly_queen_v2 import (
    IN_CONTEXT_OUTFITS,
    IN_CONTEXT_PARTS,
    generate_in_context_part,
)

# 19-Slot Semantic EMSH v3 Palette (indices 0..18)
SEMANTIC_PALETTE_DEFAULT = list(LOWPOLY_STEAMPUNK_PALETTE) + [
    "#fbf6ea",  # 11: SKIN_HIGHLIGHT
    "#f3ead6",  # 12: SKIN_MID
    "#c9b799",  # 13: SKIN_SHADOW
    "#3a6073",  # 14: HAIR_HIGHLIGHT
    "#1f3b4d",  # 15: HAIR_MID
    "#141312",  # 16: HAIR_SHADOW
    "#c81928",  # 17: LIP_LIGHT
    "#7a111a",  # 18: LIP_DARK
]

# Realistic Diversity Ramps (0 KB geometry — pure palette slot overrides!)
SKIN_RAMPS = {
    "Pale Porcelain": ("#fdf6f0", "#f2e0d4", "#cfb4a4"),
    "Fair Ivory":     ("#fbf0e4", "#eccfb8", "#c4a085"),
    "Warm Peach":     ("#f7e2cc", "#e2bc9b", "#b58966"),
    "Golden Olive":   ("#ebd0b0", "#cfa77e", "#9e7550"),
    "Warm Tan":       ("#dfb88e", "#bf8e60", "#8c5e38"),
    "Light Brown":    ("#c9976b", "#a36e45", "#724728"),
}

HAIR_RAMPS = {
    "Jet Black":      ("#3c434d", "#1e2228", "#111214"),
    "Espresso Brown": ("#634330", "#3f281b", "#24150d"),
    "Chestnut Brown": ("#8f5c38", "#633c22", "#3d2211"),
    "Dusty Red":      ("#a65a44", "#7c3b2b", "#4d2016"),
    "Copper Red":     ("#cc6835", "#9e431c", "#66240c"),
    "Honey Blond":    ("#e8c77b", "#c49c4b", "#8c6927"),
    "Ash Blond":      ("#ede0bc", "#cab88e", "#96835c"),
    "Silver":         ("#e6e8eb", "#b0b6bf", "#727985"),
}

LIP_RAMPS = {
    "Deep Plum":       ("#6e2336", "#471220"),
    "Dark Wine":       ("#8f1f2c", "#5c0f19"),
    "Classic Crimson": ("#c81928", "#7a111a"),
    "Dusty Rose":      ("#bf5e66", "#873a42"),
    "Warm Terracotta": ("#c45d4a", "#8a3829"),
    "Light Coral":     ("#de625b", "#a63d38"),
}

# In-context facial diversity prompts (strictly inner face oval; eye-centers & head outline locked!)
IN_CONTEXT_FACES = {
    "face_regal": (
        (0.51, 0.21, 0.76, 0.58),
        "Edit ONLY the Queen's inner facial features (brows, eye shape, nose bridge, cheekbones, jawline contour, and lips) to give her a sharper, aristocratic, poised regal face: slightly higher arched eyebrows, a sculpted aquiline nose, higher chiseled cheekbones, and slightly fuller poised lips. "
        "CRITICAL LOCK: Keep the EXACT pixel positions of both eye centers/pupils, her outer hair silhouette, neck collar, robes, hands, golden frame, spade emblem, and everything else 100% PIXEL-LOCKED and IDENTICAL to Image 1! Use the exact same skin shading colors (#fbf6ea, #f3ead6, #c9b799) and crimson lips (#c81928/#7a111a).",
    ),
    "face_warm": (
        (0.51, 0.21, 0.76, 0.58),
        "Edit ONLY the Queen's inner facial features (brows, eye shape, nose, cheeks, chin, and lips) to give her a warmer, softer, gentle-smiling youthful face: softer rounded cheeks, a slightly smaller button nose, gently upturned crimson lips in a subtle serene smile, and warm expressive eyes. "
        "CRITICAL LOCK: Keep the EXACT pixel positions of both eye centers/pupils, her outer hair silhouette, neck collar, robes, hands, golden frame, spade emblem, and everything else 100% PIXEL-LOCKED and IDENTICAL to Image 1! Use the exact same skin shading colors (#fbf6ea, #f3ead6, #c9b799) and crimson lips (#c81928/#7a111a).",
    ),
    "face_stern": (
        (0.51, 0.21, 0.76, 0.58),
        "Edit ONLY the Queen's inner facial features (brows, eye shape, nose, cheeks, jawline, and lips) to give her a strong, commanding, mature sovereign face: bolder straighter eyebrows, a slightly broader strong nose bridge, defined angular jawline, subtle mature cheekbone facets, and firm composed lips. "
        "CRITICAL LOCK: Keep the EXACT pixel positions of both eye centers/pupils, her outer hair silhouette, neck collar, robes, hands, golden frame, spade emblem, and everything else 100% PIXEL-LOCKED and IDENTICAL to Image 1! Use the exact same skin shading colors (#fbf6ea, #f3ead6, #c9b799) and crimson lips (#c81928/#7a111a).",
    ),
}


def _signed_area(pts: List[Tuple[float, float]]) -> float:
    a = 0.0
    n = len(pts)
    for i in range(n):
        x1, y1 = pts[i]
        x2, y2 = pts[(i + 1) % n]
        a += x1 * y2 - x2 * y1
    return 0.5 * a


def _regions_to_sym(regions, skip_colors: set, work_w: int, half_h: int) -> SymMesh:
    sx = CARD_W / float(work_w)
    sy = (CARD_H * 0.5) / float(half_h)
    sym = SymMesh()
    for cidx, loops in regions:
        if cidx in skip_colors:
            continue
        areas = [abs(_signed_area(lp)) for lp in loops]
        outer_i = max(range(len(loops)), key=lambda i: areas[i])
        if areas[outer_i] < 1.0:
            continue
        ring_list = [loops[outer_i]] + [loops[i] for i in range(len(loops)) if i != outer_i and areas[i] >= 1.0]
        scaled_rings = [[(px * sx, py * sy) for px, py in rg] for rg in ring_list]
        _add_poly_to_sym(sym, scaled_rings, int(cidx))
    return sym


def promote_semantic_labels(col_map: np.ndarray, is_face_overlay: bool = False) -> np.ndarray:
    """
    Promotes 11-color quantized label map (720x504 top half) into the 19-slot
    semantic palette:
      - Exterior parchment flood-fill stays 0 (BG_PARCHMENT, omitted from mesh)
      - Interior face/neck/hand skin (0, 1, 2) -> 12 (SKIN_MID), 11 (SKIN_HIGHLIGHT), 13 (SKIN_SHADOW)
      - Eye sclera stays 1 (EYE_WHITE) and pupils/lashes stay 3 (INK_DARK)
      - Hair & eyebrows (5, 4, 3) -> 14 (HAIR_HIGHLIGHT), 15 (HAIR_MID), 16 (HAIR_SHADOW)
      - Lips (9, 10) -> 17 (LIP_LIGHT), 18 (LIP_DARK)
    """
    h, w = col_map.shape
    out = col_map.copy()
    yy, xx = np.ogrid[:h, :w]

    # 1. Distinguish exterior parchment (connected to image border OR inside outer frame background)
    #    from interior skin parchment (cheeks, nose, chin, hand).
    parch = (col_map == 0)
    lbl_p, _ = ndimage.label(parch)
    border_labels = set(np.unique(lbl_p[0, :])) | set(np.unique(lbl_p[-1, :])) | set(np.unique(lbl_p[:, 0])) | set(np.unique(lbl_p[:, -1]))
    # Also include the large parchment background inside the golden frame (e.g. near (180, 110) and (585, 110))
    for sx, sy in [(180, 110), (585, 110), (140, 260), (580, 260)]:
        if parch[sy, sx]:
            border_labels.add(int(lbl_p[sy, sx]))
    ext_parch = np.isin(lbl_p, list(border_labels))
    int_parch = parch & ~ext_parch

    # 2. Define semantic ROIs (720x504 top-half coords for base_queen_hands_in.png)
    face_neck_roi = (xx >= 368) & (xx <= 538) & (yy >= 108) & (yy <= 296)
    inner_face_roi = (xx >= 400) & (xx <= 518) & (yy >= 120) & (yy <= 272)
    hand_roi = (xx >= 224) & (xx <= 326) & (yy >= 384) & (yy <= 466)
    # Two tight eye boxes (excludes nose bridge & cheek!)
    eye_boxes = (
        ((xx >= 422) & (xx <= 464) & (yy >= 174) & (yy <= 192))
        | ((xx >= 486) & (xx <= 518) & (yy >= 174) & (yy <= 192))
    )
    # Protect ONLY eye sclera directly adjacent (<= 3px) to dark eye pixels, plus dark eye pixels themselves
    dark_eyes = eye_boxes & (col_map == 3)
    eye_sclera_zone = eye_boxes & ndimage.binary_dilation(dark_eyes, iterations=3)
    lip_roi = (xx >= 445) & (xx <= 506) & (yy >= 240) & (yy <= 274)
    hair_roi = (xx >= 306) & (xx <= 544) & (yy >= 92) & (yy <= 304) & ~eye_boxes

    # 3. Promote Skin (Face/Neck + Hand), protecting ONLY actual eye sclera & dark eyes
    skin_roi = face_neck_roi if is_face_overlay else (face_neck_roi | hand_roi)
    skin_non_eye = skin_roi & ~eye_sclera_zone
    out[skin_non_eye & (col_map == 1)] = 11  # SKIN_HIGHLIGHT
    if is_face_overlay:
        # On extracted face overlays, ALL col_map == 0 inside the face oval are interior SKIN_MID!
        out[skin_non_eye & (col_map == 0)] = 12
    else:
        out[skin_non_eye & int_parch] = 12   # SKIN_MID (interior parchment!)
    out[skin_non_eye & (col_map == 2)] = 13  # SKIN_SHADOW
    # Warm golden cheek/nose shadow inside inner face -> SKIN_SHADOW (prevents brass nose spots on darker skin)
    out[inner_face_roi & ~eye_sclera_zone & (col_map == 6)] = 13

    # Inside eye_sclera_zone, keep ivory as EYE_WHITE (1) and charcoal as INK_DARK (3),
    # while mid/shadow skin pixels still become skin!
    out[eye_sclera_zone & (col_map == 0 if is_face_overlay else int_parch)] = 12
    out[eye_sclera_zone & (col_map == 2)] = 13

    # 4. Promote Lips (9 -> LIP_LIGHT 17, 10 -> LIP_DARK 18)
    out[lip_roi & (col_map == 9)] = 17
    out[lip_roi & (col_map == 10)] = 18

    # 5. Promote Hair & Eyebrows (5 -> 14, 4 -> 15, 3 -> 16)
    if not is_face_overlay:
        out[hair_roi & (col_map == 5)] = 14
        out[hair_roi & (col_map == 4)] = 15
        out[hair_roi & (col_map == 3)] = 16
    else:
        # On face overlays, only promote eyebrows (above eye band, inside face oval) to HAIR_SHADOW (16)
        brow_roi = (xx >= 415) & (xx <= 525) & (yy >= 146) & (yy <= 171)
        out[brow_roi & (col_map == 3)] = 16

    return out


def vectorize_base_queen_semantic(base_png: Path, rdp_eps: float = 1.65, work_w: int = 720) -> Tuple[SymMesh, SymMesh]:
    """
    Vectorizes base_queen_hands_in.png with 19-slot semantic labels AND extracts
    the real hand-front gripping fingers overlay directly from the same label map.
    """
    work_h_full = int(round(work_w * (CARD_H / CARD_W)))  # 1008
    half_h = work_h_full // 2  # 504
    im = Image.open(base_png).convert("RGB").resize((work_w, work_h_full), Image.Resampling.LANCZOS).crop((0, 0, work_w, half_h))
    arr = np.asarray(im).copy()

    # Clear top-left corner index box (rank Q + corner pip) to exterior parchment
    arr[0 : int(half_h * 0.68), 0 : int(work_w * 0.145)] = hex_to_rgb("#f3ead6")

    reg_id, reg_col = quantize_and_despeckle(
        arr,
        LOWPOLY_STEAMPUNK_PALETTE,
        min_area_px=12,
        sliver_max_area=85,
        sliver_max_thickness=1.35,
        protected_colors=(3, 9),
        protected_min_area_px=5,
        bilateral_d=3,
    )
    col_map = reg_col[reg_id]
    sem_map = promote_semantic_labels(col_map, is_face_overlay=False)

    # Re-label connected components on semantic map so PyTopo shares edges cleanly
    reg_id_s, reg_col_s = _relabel_map(sem_map)
    regions = extract_topological_polygons(reg_id_s, reg_col_s, rdp_eps=rdp_eps)
    base_sym = _regions_to_sym(regions, skip_colors={0}, work_w=work_w, half_h=half_h)

    # Extract REAL hand-front overlay (just the gripping fingers/knuckles on the fist)
    # Fist skin pixels in x=[262..324], y=[386..458] (right half of her hand where the shaft passes through)
    yy, xx = np.ogrid[:half_h, :work_w]
    fist_roi = (xx >= 264) & (xx <= 324) & (yy >= 386) & (yy <= 458)
    hand_sem = np.full_like(sem_map, 255)
    is_fist_skin = fist_roi & np.isin(sem_map, [11, 12, 13])
    hand_sem[is_fist_skin] = sem_map[is_fist_skin]
    reg_id_h, reg_col_h = _relabel_map(hand_sem)
    hand_regions = extract_topological_polygons(reg_id_h, reg_col_h, rdp_eps=1.25)
    hand_sym = _regions_to_sym(hand_regions, skip_colors={255}, work_w=work_w, half_h=half_h)

    return base_sym, hand_sym


def _relabel_map(sem_map: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    """Convert a pixel-wise color-index map into (reg_id, reg_col) for PyTopo."""
    h, w = sem_map.shape
    reg_id = np.zeros((h, w), dtype=np.int32)
    reg_cols = [0]
    next_id = 1
    for c in np.unique(sem_map):
        lbl, n = ndimage.label(sem_map == c)
        if n == 0:
            continue
        mask = lbl > 0
        reg_id[mask] = lbl[mask] + (next_id - 1)
        reg_cols.extend([int(c)] * n)
        next_id += n
    return reg_id, np.array(reg_cols, dtype=np.int32)


def extract_in_context_part_oklab(
    base_png: Path,
    part_png: Path,
    roi_norm: Tuple[float, float, float, float],
    exclude_rois_norm: Optional[List[Tuple[float, float, float, float]]] = None,
    is_face: bool = False,
    oklab_thresh: float = 0.075,
    min_comp_px: int = 35,
    rdp_eps: float = 1.50,
    work_w: int = 720,
) -> SymMesh:
    """
    Upgraded In-Context Pixel-Diff Extractor:
      - Uses Oklab perceptual dE AND quantized 11-color palette-index change
        (eliminates minor shading/compression jitter specks like eyelid bleed).
      - Supports explicit negative exclusion ROIs (e.g., protect eyes/lips/frame).
      - Applies semantic promotion when `is_face=True` (SKIN_*, LIP_*, EYE_WHITE, HAIR_SHADOW brows).
    """
    work_h_full = int(round(work_w * (CARD_H / CARD_W)))  # 1008
    half_h = work_h_full // 2  # 504

    base_im = Image.open(base_png).convert("RGB").resize((work_w, work_h_full), Image.Resampling.LANCZOS).crop((0, 0, work_w, half_h))
    part_im = Image.open(part_png).convert("RGB").resize((work_w, work_h_full), Image.Resampling.LANCZOS).crop((0, 0, work_w, half_h))

    base_arr = np.asarray(base_im)
    part_arr = np.asarray(part_im)

    # 1. Oklab perceptual distance
    base_lab = rgb_to_oklab(base_arr.astype(np.float32) / 255.0)
    part_lab = rgb_to_oklab(part_arr.astype(np.float32) / 255.0)
    de_oklab = np.sqrt(np.sum((part_lab - base_lab) ** 2, axis=-1))

    # 2. Quantized 11-color palette index change
    pal_rgb = np.array([hex_to_rgb(h) for h in LOWPOLY_STEAMPUNK_PALETTE], dtype=np.float32) / 255.0
    pal_lab = rgb_to_oklab(pal_rgb)  # (11, 3)
    base_q = np.argmin(np.sum((base_lab[:, :, None, :] - pal_lab[None, None, :, :]) ** 2, axis=-1), axis=-1)
    part_q = np.argmin(np.sum((part_lab[:, :, None, :] - pal_lab[None, None, :, :]) ** 2, axis=-1), axis=-1)

    # 3. Zone ROI minus exclusion ROIs
    rx0, ry0, rx1, ry1 = roi_norm
    roi_mask = np.zeros((half_h, work_w), dtype=bool)
    roi_mask[int(half_h * ry0) : int(half_h * ry1), int(work_w * rx0) : int(work_w * rx1)] = True
    if exclude_rois_norm:
        for ex0, ey0, ex1, ey1 in exclude_rois_norm:
            roi_mask[int(half_h * ey0) : int(half_h * ey1), int(work_w * ex0) : int(work_w * ex1)] = False

    if is_face:
        # For face variants, extract the ENTIRE inner face oval inside ROI where pixels are
        # non-hair/non-exterior-parchment (so alternate face cleanly covers the base face with zero seams!)
        # We compute exterior parchment on part_q and keep all non-exterior-parchment pixels inside the face ROI,
        # excluding hair on the outer left/right border.
        parch = (part_q == 0)
        lbl_p, _ = ndimage.label(parch)
        b_lbls = set(np.unique(lbl_p[0, :])) | set(np.unique(lbl_p[:, -1]))
        if parch[110, 585]:
            b_lbls.add(int(lbl_p[110, 585]))
        ext_parch = np.isin(lbl_p, list(b_lbls))
        # Inner face mask: skin + lips + eyes + brows inside ROI (exclude blue/teal hair 4,5 and large dark hair mass)
        fg = roi_mask & ~ext_parch & np.isin(part_q, [0, 1, 2, 3, 9, 10])
        # Exclude the hair mass connected to the top/left of the ROI
        dark_hair = (part_q == 3) & roi_mask
        lbl_d, _ = ndimage.label(dark_hair)
        # Keep only small dark components inside face (eyes & brows, area < 450 px^2)
        if lbl_d.max() > 0:
            areas_d = np.bincount(lbl_d.ravel())
            big_hair = (areas_d >= 450)[lbl_d] & (lbl_d > 0)
            fg &= ~big_hair
        # Keep largest connected face oval component
        lbl_f, n_f = ndimage.label(fg)
        if n_f > 0:
            areas_f = np.bincount(lbl_f.ravel())
            areas_f[0] = 0
            fg = (lbl_f == int(np.argmax(areas_f)))
        fg = ndimage.binary_fill_holes(fg)
    else:
        # Strict Oklab + palette-index diff for accessories & garments
        fg = (de_oklab > oklab_thresh) & (base_q != part_q) & roi_mask
        k3 = np.ones((3, 3), np.uint8)
        fg = cv2.morphologyEx(fg.astype(np.uint8), cv2.MORPH_CLOSE, k3) > 0
        fg = ndimage.binary_fill_holes(fg)
        lbl, n = ndimage.label(fg)
        if n > 0:
            areas = np.bincount(lbl.ravel())
            keep = areas >= min_comp_px
            keep[0] = False
            fg = keep[lbl]

    masked = part_arr.copy()
    masked[~fg] = (255, 0, 255)

    prot_indices = (
        CHROMA_PALETTE.index("#141312"),
        CHROMA_PALETTE.index("#c81928"),
    )
    reg_id, reg_col = quantize_and_despeckle(
        masked,
        CHROMA_PALETTE,
        min_area_px=10 if is_face else 12,
        sliver_max_area=70,
        sliver_max_thickness=1.25,
        protected_colors=prot_indices,
        protected_min_area_px=4,
        bilateral_d=0,
    )
    chroma_idx = len(LOWPOLY_STEAMPUNK_PALETTE)
    col_map = reg_col[reg_id]

    if is_face:
        # Promote face oval to semantic skin/lip/eye/brow slots while keeping chroma_idx as transparent
        sem_map = col_map.copy()
        non_chroma = (col_map != chroma_idx)
        # Temporarily set chroma to 0 for exterior flood-fill, then restore chroma to 255
        tmp = np.where(non_chroma, col_map, 0)
        promoted = promote_semantic_labels(tmp, is_face_overlay=True)
        sem_map = np.where(non_chroma, promoted, 255)
        reg_id_s, reg_col_s = _relabel_map(sem_map)
        regions = extract_topological_polygons(reg_id_s, reg_col_s, rdp_eps=rdp_eps)
        return _regions_to_sym(regions, skip_colors={255}, work_w=work_w, half_h=half_h)
    else:
        regions = extract_topological_polygons(reg_id, reg_col, rdp_eps=rdp_eps)
        return _regions_to_sym(regions, skip_colors={chroma_idx}, work_w=work_w, half_h=half_h)


def build_palette_rgb(
    base_hex: List[str],
    skin_name: str,
    hair_name: str,
    lip_name: str,
) -> List[Tuple[int, int, int]]:
    pal = list(base_hex)
    sk = SKIN_RAMPS[skin_name]
    hr = HAIR_RAMPS[hair_name]
    lp = LIP_RAMPS[lip_name]
    pal.extend([sk[0], sk[1], sk[2], hr[0], hr[1], hr[2], lp[0], lp[1]])
    return [hex_to_rgb(h) for h in pal]


def main():
    ap = argparse.ArgumentParser(description="Modular Queen v3 (Showcase v4): Semantic Skin/Hair/Lips + Facial Diversity + Real Hand Grip.")
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args()

    out_dir = Path("assets/deck_cards/modular_queen_pilot")
    png_dir = out_dir / "png"
    ic_dir = out_dir / "png_in_context"
    ic_dir.mkdir(parents=True, exist_ok=True)

    base_png_orig = png_dir / "base_queen.png"
    base_png_v2 = ic_dir / "base_queen_hands_in.png"
    if not base_png_v2.exists():
        print(f"Error: {base_png_v2} not found. Run pilot_modular_lowpoly_queen_v2.py first.")
        sys.exit(1)

    api_key = deck_pipeline._load_gemini_api_key()
    if not api_key:
        print("Error: GEMINI_API_KEY not found.")
        sys.exit(1)

    print("=== Step 1: Generate 3 In-Context Diverse Faces on base_queen_hands_in.png ===")
    with concurrent.futures.ThreadPoolExecutor(max_workers=3) as ex:
        futs = {
            ex.submit(generate_in_context_part, fname, base_png_v2, ic_dir / f"{fname}_ic.png", inst, api_key, args.force): fname
            for fname, (_roi, inst) in IN_CONTEXT_FACES.items()
        }
        for f in concurrent.futures.as_completed(futs):
            if not f.result():
                print(f"Failed generating {futs[f]}")
                sys.exit(1)

    print("\n=== Step 2: Semantic PyTopo Extraction + Oklab Diff + Real Hand-Front Overlay ===")
    pal_idx = {hx: i for i, hx in enumerate(LOWPOLY_STEAMPUNK_PALETTE)}

    base_sym, hand_front_sym = vectorize_base_queen_semantic(base_png_v2, rdp_eps=1.65, work_w=720)
    b_kb, b_v, b_t = measure_sym_emshz(base_sym)
    h_kb, h_v, h_t = measure_sym_emshz(hand_front_sym)
    print(f"  [base_queen_sem  ] EMSHZ={b_kb/1024:.2f} KB ({b_t:4d} tris, {b_v:4d} verts)")
    print(f"  [hand_front_real ] EMSHZ={h_kb/1024:.2f} KB ({h_t:4d} tris, {h_v:4d} verts)")
    total_kb = b_kb + h_kb

    # Extract 3 diverse faces
    face_syms: Dict[str, SymMesh] = {}
    for fname, (roi, _inst) in IN_CONTEXT_FACES.items():
        sym = extract_in_context_part_oklab(base_png_v2, ic_dir / f"{fname}_ic.png", roi, is_face=True, rdp_eps=1.35)
        kb, v, t = measure_sym_emshz(sym)
        total_kb += kb
        face_syms[fname] = sym
        print(f"  [{fname:<16s}] EMSHZ={kb/1024:.2f} KB ({t:4d} tris, {v:4d} verts) [semantic face]")

    # Extract headgear & eyewear with Oklab + exclusion masks (protect eyelids for goggles!)
    eye_exclude_for_goggles = [(0.58, 0.34, 0.72, 0.40)]  # protect eye sockets from brow-goggle bleed
    ic_syms: Dict[str, SymMesh] = {}
    for name, (cat, roi, _inst) in IN_CONTEXT_PARTS.items():
        if name == "tiara_astrolabe":
            continue
        excl = eye_exclude_for_goggles if name == "eye_goggles" else None
        sym = extract_in_context_part_oklab(
            base_png_orig,
            ic_dir / f"{name}_ic.png",
            roi,
            exclude_rois_norm=excl,
            oklab_thresh=0.08 if name == "eye_goggles" else 0.065,
            min_comp_px=30,
        )
        kb, v, t = measure_sym_emshz(sym)
        total_kb += kb
        ic_syms[name] = sym
        print(f"  [{name:<16s}] EMSHZ={kb/1024:.2f} KB ({t:4d} tris, {v:4d} verts) [oklab {cat}]")

    # Extract modular garments with Oklab + protect outer frame edges
    frame_excl = [(0.0, 0.0, 0.148, 1.0), (0.852, 0.0, 1.0, 1.0)]
    outfit_syms: Dict[str, SymMesh] = {}
    for oname, (roi, _inst) in IN_CONTEXT_OUTFITS.items():
        sym = extract_in_context_part_oklab(
            base_png_v2,
            ic_dir / f"{oname}_ic.png",
            roi,
            exclude_rois_norm=frame_excl,
            oklab_thresh=0.075,
            min_comp_px=40,
        )
        kb, v, t = measure_sym_emshz(sym)
        total_kb += kb
        outfit_syms[oname] = sym
        print(f"  [{oname:<16s}] EMSHZ={kb/1024:.2f} KB ({t:4d} tris, {v:4d} verts) [oklab garment]")

    # Chroma-key held props
    prop_syms: Dict[str, SymMesh] = {}
    for pname in ("prop_scepter", "prop_rose", "prop_keystaff"):
        sym, _, _ = vectorize_chroma_part_pytopo(png_dir / f"{pname}.png", pal_idx, anchor_mode="grip", target_w=58.0)
        kb, v, t = measure_sym_emshz(sym)
        total_kb += kb
        prop_syms[pname] = sym
        print(f"  [{pname:<16s}] EMSHZ={kb/1024:.2f} KB ({t:4d} tris, {v:4d} verts) [chroma prop]")

    print(f"  -> GRAND TOTAL (Base + Real Hand + 3 Diverse Faces + 2 Garments + 5 Head/Eye + 3 Props) = {total_kb/1024:.2f} KB EMSHZ!")

    print("\n=== Step 3: Render 12-Seed Diversity Showcase v4 ===")
    # Real gripping fist center in 360x504 card space: x=292/2=146, y=422/2=211
    HAND_L_X, HAND_L_Y = 146.0, 212.0

    # Keep classic Brass & Navy structural palette on all 12 cards so skin/hair/lip/face diversity shines cleanly!
    base_pal_hex = LOWPOLY_STEAMPUNK_PALETTE

    # (face, skin, hair, lip, outfit, headgear, eyewear, prop, prop_scale, prop_rot)
    seeds = [
        (None,         "Pale Porcelain", "Jet Black",      "Classic Crimson", None,             "crown_brass", "eye_spectacles", "prop_scepter",  0.96, -12.0),
        ("face_regal", "Fair Ivory",     "Honey Blond",    "Dusty Rose",      "outfit_admiral", "hat_tophat",  None,             "prop_rose",     0.98, -10.0),
        ("face_warm",  "Warm Peach",     "Dusty Red",      "Warm Terracotta", "outfit_corset",  "crown_brass", "eye_monocle",    "prop_keystaff", 0.94, -14.0),
        ("face_stern", "Golden Olive",   "Espresso Brown", "Dark Wine",       "outfit_admiral", "hat_tophat",  "eye_goggles",    "prop_scepter",  0.98, -11.0),
        ("face_warm",  "Warm Tan",       "Chestnut Brown", "Deep Plum",       None,             "crown_brass", None,             "prop_rose",     0.96, -10.0),
        ("face_regal", "Light Brown",    "Jet Black",      "Dark Wine",       "outfit_corset",  "hat_tophat",  "eye_spectacles", "prop_keystaff", 0.95, -13.0),
        ("face_stern", "Fair Ivory",     "Copper Red",     "Light Coral",     None,             "hat_tophat",  "eye_goggles",    "prop_rose",     0.98, -12.0),
        ("face_regal", "Pale Porcelain", "Silver",         "Deep Plum",       "outfit_admiral", "crown_brass", "eye_monocle",    "prop_scepter",  0.96, -11.0),
        ("face_warm",  "Light Brown",    "Ash Blond",      "Warm Terracotta", "outfit_admiral", "crown_brass", None,             "prop_rose",     0.95, -10.0),
        (None,         "Golden Olive",   "Dusty Red",      "Light Coral",     "outfit_corset",  "hat_tophat",  "eye_goggles",    "prop_keystaff", 0.96, -13.0),
        ("face_stern", "Warm Tan",       "Silver",         "Classic Crimson", None,             "hat_tophat",  "eye_monocle",    "prop_scepter",  0.96, -12.0),
        ("face_warm",  "Warm Peach",     "Espresso Brown", "Dusty Rose",      "outfit_corset",  "crown_brass", "eye_spectacles", "prop_rose",     0.96, -10.0),
    ]

    rank_q = build_chamfered_rank_symbols(pal_idx["#141312"])["Q"]
    pip_sp = build_corner_pip_symbol("spades", pal_idx)

    cw, ch = 360, 504
    pad = 24
    hdr = 42
    cols, rows = 4, 3
    sheet = Image.new("RGB", (pad + cols * (cw + pad), pad + rows * (ch + hdr + pad)), (22, 24, 28))
    sdraw = ImageDraw.Draw(sheet)

    ss = 2.0
    for idx, (fc, sk, hr, lp, outf, hg, ew, pr, p_sc, p_rot) in enumerate(seeds):
        pal_rgb = build_palette_rgb(base_pal_hex, sk, hr, lp)
        card = Image.new("RGB", (int(CARD_W * ss), int(CARD_H * ss)), pal_rgb[0])
        cdraw = ImageDraw.Draw(card)

        for rot180 in (False, True):
            # 1. Base Queen (semantic skin/hair/lips/eye-whites)
            draw_sym(cdraw, base_sym, pal_rgb, 0.0, 0.0, 1.0, 1.0, 0.0, ss, rot180_card=rot180)
            # 2. Optional Diverse Face Overlay
            if fc:
                draw_sym(cdraw, face_syms[fc], pal_rgb, 0.0, 0.0, 1.0, 1.0, 0.0, ss, rot180_card=rot180)
            # 3. Optional Modular Garment Overlay
            if outf:
                draw_sym(cdraw, outfit_syms[outf], pal_rgb, 0.0, 0.0, 1.0, 1.0, 0.0, ss, rot180_card=rot180)
            # 4. In-Context Headgear
            if hg:
                draw_sym(cdraw, ic_syms[hg], pal_rgb, 0.0, 0.0, 1.0, 1.0, 0.0, ss, rot180_card=rot180)
            # 5. In-Context Eyewear
            if ew:
                draw_sym(cdraw, ic_syms[ew], pal_rgb, 0.0, 0.0, 1.0, 1.0, 0.0, ss, rot180_card=rot180)
            # 6. Held Prop placed in her REAL gripping fist
            if pr:
                draw_sym(cdraw, prop_syms[pr], pal_rgb, HAND_L_X, HAND_L_Y, p_sc, p_sc, p_rot, ss, rot180_card=rot180)
            # 7. Real Hand-Front Overlay ON TOP of prop shaft!
            draw_sym(cdraw, hand_front_sym, pal_rgb, 0.0, 0.0, 1.0, 1.0, 0.0, ss, rot180_card=rot180)
            # 8. Corner Q + Spade pip
            draw_sym(cdraw, rank_q, pal_rgb, 26.0, 44.0, 1.24, 1.38, 0.0, ss, rot180_card=rot180)
            draw_sym(cdraw, pip_sp, pal_rgb, 26.0, 92.0, 1.26, 1.26, 0.0, ss, rot180_card=rot180)

        card_sm = card.resize((cw, ch), Image.Resampling.LANCZOS)
        c = idx % cols
        r = idx // cols
        x0 = pad + c * (cw + pad)
        y0 = pad + r * (ch + hdr + pad)
        fc_lbl = fc.replace("face_", "").capitalize() if fc else "Base"
        outf_lbl = (outf or "robe").replace("outfit_", "")
        hg_lbl = (hg or "bare").replace("crown_", "").replace("hat_", "")
        ew_lbl = (ew or "bare").replace("eye_", "")
        sdraw.text((x0 + 4, y0 + 6), f"#{idx+1} {fc_lbl} | {sk} | {hr}", fill=(240, 236, 224))
        sdraw.text((x0 + 4, y0 + 22), f"Lips: {lp} | {outf_lbl} | {hg_lbl} | {ew_lbl}", fill=(175, 182, 192))
        sheet.paste(card_sm, (x0, y0 + hdr))

    out_jpg = out_dir / "modular_queen_seeds_v4.jpg"
    sheet.save(out_jpg, "JPEG", quality=93)
    print(f"\nSaved v4 12-seed diversity showcase: {out_jpg}")


if __name__ == "__main__":
    main()

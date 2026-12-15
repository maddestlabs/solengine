#!/usr/bin/env python3
"""
Full 54-Card Low-Poly Victorian Steampunk Deck Builder (Nano Banana 3 + PyTopo + EMSH v3)
=========================================================================================
Builds `decks/steampunk_lowpoly.eats` (~100 KB, zero Bezier curves, instant GPU upload):
  1. Image-to-image restyle of all 18 hero cards (12 courts, 4 aces, 2 jokers) from the
     existing 2K Victorian Steampunk PNGs via Nano Banana 3 into crisp, outline-free,
     flat-shaded low-poly geometric facets locked to a 10-color high-contrast palette.
  2. Crack-free topological shared-edge planar-graph vectorization (PyTopo) with pinned
     3+ region junctions and single-pass shared-chain RDP simplification:
       - Court cards: full top half (x: 0..100%, y: 0..50%) with only the top-left corner
         index cleared to parchment -> preserves ALL protruding crowns, scepters, roses,
         and flourishes past the inner rectangular frame, then mirrors 180° via EMSH v3!
       - Aces: full card with top-left & bottom-right corner indices cleared -> preserves
         any protruding emblem details while stamping uniform corner indices.
       - Jokers: full card traced directly.
  3. Deterministic zero-Bezier straight-polygon spot cards (2..10), chamfered corner rank
     glyphs (A..K), faceted clockwork suit pips, and Victorian frames — all cross-card
     instanced via EMSH v3 (10-bit quantized SoA delta-varint + zlib-9).
  4. Renders a full 9x6 54-card preview directly from the packed EMSH v3 geometry.
"""

import argparse
import base64
import concurrent.futures
import math
import os
import shutil
import struct
import sys
import time
import zlib
from pathlib import Path
from typing import Dict, List, Tuple

import mapbox_earcut as earcut
import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import deck_pipeline
from build_sol_classic import COLOR_OVERRIDE, Palette, SymMesh, _write_var_u32, _zigzag
from compare_python_lowpoly_tracer import (
    extract_topological_polygons,
    hex_to_rgb,
    quantize_and_despeckle,
)

# Locked 11-color high-contrast Victorian Steampunk palette
LOWPOLY_STEAMPUNK_PALETTE = [
    "#f3ead6",  # 0: Antique cream parchment (card face / background)
    "#fbf6ea",  # 1: Crisp ivory (face / hand highlight)
    "#c9b799",  # 2: Warm parchment shadow (neutral cheek & silver beard shading)
    "#141312",  # 3: Deep charcoal (black suits, eyes, deep shadows)
    "#1f3b4d",  # 4: Deep Victorian slate navy
    "#3a6073",  # 5: Muted steampunk teal (goggle lenses / steel)
    "#d8a84e",  # 6: Burnished gold / bright brass
    "#9e6b27",  # 7: Antique bronze / dark brass midtone
    "#6b3e19",  # 8: Aged leather / deep bronze shadow
    "#c81928",  # 9: Vivid crimson red (Hearts / Diamonds / velvet / lips)
    "#7a111a",  # 10: Deep burgundy / ruby shadow
]

HERO_CARDS = [
    "spades_12_queen",
    "hearts_12_queen",
    "spades_11_jack", "spades_13_king",
    "hearts_11_jack", "hearts_13_king",
    "clubs_11_jack", "clubs_12_queen", "clubs_13_king",
    "diamonds_11_jack", "diamonds_12_queen", "diamonds_13_king",
    "spades_01_ace", "hearts_01_ace", "clubs_01_ace", "diamonds_01_ace",
    "joker_black", "joker_red",
]

CARD_W, CARD_H = 360.0, 504.0

# Standard 5:7 pip positions in 360x504 card space: (x, y, inverted)
PIP_LAYOUTS = {
    2:  [(180, 122, False), (180, 382, True)],
    3:  [(180, 114, False), (180, 252, False), (180, 390, True)],
    4:  [(124, 122, False), (236, 122, False), (124, 382, True), (236, 382, True)],
    5:  [(124, 122, False), (236, 122, False), (180, 252, False), (124, 382, True), (236, 382, True)],
    6:  [(124, 122, False), (236, 122, False), (124, 252, False), (236, 252, False), (124, 382, True), (236, 382, True)],
    7:  [(124, 116, False), (236, 116, False), (180, 184, False), (124, 252, False), (236, 252, False), (124, 388, True), (236, 388, True)],
    8:  [(124, 116, False), (236, 116, False), (180, 184, False), (124, 252, False), (236, 252, False), (180, 320, True), (124, 388, True), (236, 388, True)],
    9:  [(124, 110, False), (236, 110, False), (124, 204, False), (236, 204, False), (180, 252, False), (124, 300, True), (236, 300, True), (124, 394, True), (236, 394, True)],
    10: [(124, 110, False), (236, 110, False), (180, 158, False), (124, 204, False), (236, 204, False), (124, 300, True), (236, 300, True), (180, 346, True), (124, 394, True), (236, 394, True)],
}


# ---------------------------------------------------------------------------
# Stage 1: Nano Banana 3 Outline-Free Low-Poly Restyle
# ---------------------------------------------------------------------------
def build_hero_lowpoly_prompt(card_name: str) -> str:
    parts = card_name.split("_")
    suit = parts[0] if parts[0] in ("spades", "hearts", "clubs", "diamonds") else "joker"
    is_red = suit in ("hearts", "diamonds") or card_name == "joker_red"
    suit_cap = suit.capitalize()

    if is_red:
        color_rule = (
            f"This is a RED suit ({suit_cap}): use vivid crimson red (#c81928) and deep burgundy (#7a111a) "
            f"for the primary suit emblems, corner indices, and royal velvet accents, paired with burnished gold (#d8a84e), "
            f"antique bronze (#9e6b27), dark bronze (#6b3e19), and slate navy (#1f3b4d) shadows."
        )
    else:
        color_rule = (
            f"This is a BLACK suit ({suit_cap}): use deep charcoal (#141312), slate navy (#1f3b4d), and muted teal (#3a6073) "
            f"for the primary suit emblems, corner indices, and cloak, paired with burnished gold (#d8a84e), antique bronze (#9e6b27), "
            f"and crimson (#c81928) accent trim."
        )

    if "ace" in card_name:
        card_kind = (
            f"Reimagine this Victorian Steampunk Ace of {suit_cap} playing card as an ULTRA-MINIMALIST, BOLD, "
            f"OUTLINE-FREE LOW-POLY GEOMETRIC ARTWORK. Keep the iconic large centered faceted {suit_cap} clockwork emblem "
            f"inside a clean straight bronze/gold rectangular inner frame on flat antique cream parchment (#f3ead6)."
        )
        detail_rule = (
            "Build the central Ace emblem strictly from ~60-110 LARGE, BOLD, STRAIGHT-EDGED TRIANGLES and SIMPLE POLYGONS "
            "(chunky 6-8 tooth octagonal brass gear at center, faceted geometric wings/flourishes). Any dynamic parts extending "
            "slightly past the inner frame are welcome — just keep the top-left and bottom-right corner index areas clean!"
        )
    elif "joker" in card_name:
        joker_kind = "Crimson" if is_red else "Charcoal & Brass"
        card_kind = (
            f"Reimagine this Victorian Steampunk {joker_kind} Joker playing card as an ULTRA-MINIMALIST, BOLD, "
            f"OUTLINE-FREE LOW-POLY GEOMETRIC ARTWORK. Keep the theatrical steampunk jester character, goggles, jester hat, "
            f"and brass clockwork scepter inside a clean straight rectangular inner frame on flat antique cream parchment (#f3ead6)."
        )
        detail_rule = (
            "Build the entire Joker illustration strictly from ~100-150 LARGE, BOLD, STRAIGHT-EDGED TRIANGLES and SIMPLE POLYGONS. "
            "Keep any dynamic scepter/hat protrusions past the inner frame crisp and geometric."
        )
    else:
        rank_word = {"jack": "Jack", "queen": "Queen", "king": "King"}.get(parts[-1], "Court")
        card_kind = (
            f"Reimagine this double-headed (mirrored top and bottom) Victorian Steampunk {rank_word} of {suit_cap} playing card "
            f"as an ULTRA-MINIMALIST, BOLD, OUTLINE-FREE LOW-POLY GEOMETRIC ARTWORK (like 'Another World', 'Monument Valley', or bold faceted papercraft)."
        )
        detail_rule = (
            "Build the portrait strictly from ~80-120 LARGE, BOLD, STRAIGHT-EDGED TRIANGLES and SIMPLE POLYGONS per half, "
            "with a clean horizontal waist sash right at the vertical center (50% height) so the top and bottom halves mirror cleanly. "
            "PRESERVE any dynamic protruding crown, headdress, scepter, rose, weapon, or astrolabe extending past the inner rectangular frame "
            "(keep the top-left and bottom-right corner rank/pip areas clear on flat parchment)."
        )

    return (
        f"{card_kind}\n\n"
        f"Image 1 is the EXACT Victorian Steampunk card composition, pose, character, and protruding elements to reimagine.\n"
        f"Image 2 is the LOCKED ultra-minimalist low-poly geometric style anchor — match its exact LARGE flat-shaded triangular facets, "
        f"ZERO black outlines, antique parchment tone, and bold geometric simplicity.\n\n"
        f"CRITICAL MINIMALISM & GEOMETRY RULES (MUST FOLLOW):\n"
        f"1. ZERO BLACK OUTLINES: Do NOT draw black ink linework or dark outlines around shapes! Adjacent flat-shaded colored polygons "
        f"must touch directly edge-to-edge using strong light/dark value contrast instead of ink lines.\n"
        f"2. {detail_rule}\n"
        f"3. ELIMINATE ALL MICRO-DETAILS: Completely REMOVE all filigree swirls, tiny watch gears, rivets, crosshatching, and fine patterns! "
        f"Replace clockwork details with 2-3 chunky geometric octagonal brass medallions or simple 6-8 tooth angular brass cogs, and octagonal teal goggle lenses.\n"
        f"4. STRICTLY FLAT 10-COLOR PALETTE: Use ONLY flat solid color fills (ZERO gradients, ZERO paper texture/grain, ZERO blur, ZERO noise) from: "
        f"antique parchment (#f3ead6), crisp ivory (#fbf6ea), deep charcoal (#141312), slate navy (#1f3b4d), muted teal (#3a6073), "
        f"burnished gold (#d8a84e), antique bronze (#9e6b27), dark bronze (#6b3e19), vivid crimson (#c81928), deep burgundy (#7a111a).\n"
        f"5. {color_rule}\n"
        f"6. Full-bleed 2:3 vertical playing card on flat #f3ead6 parchment, no drop shadow or table background."
    )


def restyle_hero_card(
    card_name: str,
    src_dir: Path,
    out_png_dir: Path,
    black_anchor: Path,
    red_anchor: Path,
    api_key: str,
    force: bool = False,
) -> bool:
    dst = out_png_dir / f"{card_name}.png"
    if dst.exists() and not force:
        print(f"  [skip] {card_name}.png cached")
        return True

    src = src_dir / f"{card_name}.png"
    if not src.exists():
        print(f"  [ERR] Missing source {src}")
        return False

    is_red = card_name.startswith(("hearts_", "diamonds_")) or card_name == "joker_red"
    style_ref = red_anchor if is_red else black_anchor
    prompt = build_hero_lowpoly_prompt(card_name)

    for attempt in range(3):
        try:
            print(f"  [Nano Banana] Restyling {card_name} (attempt {attempt + 1})...")
            img_bytes = deck_pipeline._call_raster_2k_rest(
                api_key=api_key,
                model_name="gemini-nano-banana-3",
                prompt_text=prompt,
                image_paths=[str(src), str(style_ref)],
                aspect_ratio="2:3",
                image_size="2K",
            )
            if img_bytes:
                dst.write_bytes(img_bytes)
                print(f"  -> Saved {dst.name} ({len(img_bytes):,} B)")
                return True
        except Exception as e:
            print(f"  -> Error on {card_name}: {e}")
            time.sleep((attempt + 1) * 4)
    return False


# ---------------------------------------------------------------------------
# Stage 2: Pure Straight-Line Low-Poly Deterministic Symbols (Zero Beziers!)
# ---------------------------------------------------------------------------
def _add_poly_to_sym(sym: SymMesh, rings: List[List[Tuple[float, float]]], cidx: int) -> None:
    """Triangulate a polygon (outer ring + optional holes) via earcut and append to SymMesh."""
    coords: List[float] = []
    hole_offsets: List[int] = []
    v_count = 0
    for ri, rg in enumerate(rings):
        if len(rg) < 3:
            continue
        if ri > 0:
            hole_offsets.append(v_count)
        for px, py in rg:
            coords.append(float(px))
            coords.append(float(py))
            v_count += 1
    if v_count < 3:
        return
    pts_np = np.array(coords, dtype=np.float64).reshape(-1, 2)
    rings_np = np.array(hole_offsets + [v_count], dtype=np.uint32)
    tris = earcut.triangulate_float64(pts_np, rings_np)
    if len(tris) < 3:
        return
    base = len(sym.verts)
    for px, py in pts_np:
        sym.verts.append((float(px), float(py), cidx))
    for t in tris:
        sym.indices.append(base + int(t))


def _regular_poly(cx: float, cy: float, r: float, sides: int, phase_deg: float = 0.0) -> List[Tuple[float, float]]:
    pts = []
    for i in range(sides):
        ang = math.radians(phase_deg + i * (360.0 / sides))
        pts.append((cx + r * math.cos(ang), cy + r * math.sin(ang)))
    return pts


def _make_octagonal_gear(sym: SymMesh, cx: float, cy: float, r_outer: float, r_inner: float,
                         c_gold: int, c_bronze: int, c_hole: int, teeth: int = 8) -> None:
    """Crisp straight-line 8-tooth low-poly brass gear with 2-tone bevel facets."""
    gear_pts: List[Tuple[float, float]] = []
    r_tip = r_outer * 1.24
    step = 360.0 / teeth
    for i in range(teeth):
        a0 = math.radians(i * step - step * 0.30)
        a1 = math.radians(i * step - step * 0.16)
        a2 = math.radians(i * step + step * 0.16)
        a3 = math.radians(i * step + step * 0.30)
        gear_pts.append((cx + r_outer * math.cos(a0), cy + r_outer * math.sin(a0)))
        gear_pts.append((cx + r_tip * math.cos(a1), cy + r_tip * math.sin(a1)))
        gear_pts.append((cx + r_tip * math.cos(a2), cy + r_tip * math.sin(a2)))
        gear_pts.append((cx + r_outer * math.cos(a3), cy + r_outer * math.sin(a3)))
    _add_poly_to_sym(sym, [gear_pts], c_bronze)
    # Bright gold faceted upper-left highlight octagon
    oct_pts = _regular_poly(cx, cy, r_outer * 0.88, 8, 22.5)
    _add_poly_to_sym(sym, [oct_pts], c_gold)
    # Shadowed lower-right half of octagon
    _add_poly_to_sym(sym, [[oct_pts[0], oct_pts[1], oct_pts[2], oct_pts[3], oct_pts[4], (cx, cy)]], c_bronze)
    # Center axle hole + brass pin
    _add_poly_to_sym(sym, [_regular_poly(cx, cy, r_inner, 8, 22.5)], c_hole)
    _add_poly_to_sym(sym, [_regular_poly(cx, cy, r_inner * 0.42, 6, 0.0)], c_gold)


def build_faceted_suit_pip_symbol(suit: str, pal_idx: Dict[str, int]) -> SymMesh:
    """Build a crisp, multi-faceted zero-Bezier low-poly Victorian Steampunk suit pip (centered at 0,0, ~54x62)."""
    sym = SymMesh()
    is_red = suit in ("hearts", "diamonds")
    c_light = pal_idx["#c81928"] if is_red else pal_idx["#3a6073"]
    c_mid = pal_idx["#c81928"] if is_red else pal_idx["#1f3b4d"]
    c_dark = pal_idx["#7a111a"] if is_red else pal_idx["#141312"]
    c_gold = pal_idx["#d8a84e"]
    c_bronze = pal_idx["#9e6b27"]

    if suit == "spades":
        # Multi-facet angular spade matching our low-poly Queen of Spades
        # Left bright facet, right dark facet, lower lobes, tapered stem
        _add_poly_to_sym(sym, [[(0, -30), (-14, -10), (-24, 4), (-19, 17), (-8, 19), (0, 12)]], c_mid)
        _add_poly_to_sym(sym, [[(0, -30), (0, 12), (8, 19), (19, 17), (24, 4), (14, -10)]], c_dark)
        _add_poly_to_sym(sym, [[(0, -30), (-14, -10), (-10, 4), (0, -2)]], c_light)
        # Stem
        _add_poly_to_sym(sym, [[(0, 10), (-4, 22), (-10, 29), (0, 29)]], c_mid)
        _add_poly_to_sym(sym, [[(0, 10), (0, 29), (10, 29), (4, 22)]], c_dark)
        _make_octagonal_gear(sym, 0.0, 2.0, 8.0, 4.2, c_gold, c_bronze, c_dark)

    elif suit == "hearts":
        # Multi-facet ruby heart matching our low-poly Queen of Hearts
        _add_poly_to_sym(sym, [[(0, -14), (-11, -26), (-22, -22), (-26, -8), (-16, 10), (0, 28)]], c_light)
        _add_poly_to_sym(sym, [[(0, -14), (0, 28), (16, 10), (26, -8), (22, -22), (11, -26)]], c_dark)
        # Top-right mid facet + lower-left shadow facet for 3D gem depth
        _add_poly_to_sym(sym, [[(0, -14), (11, -26), (22, -22), (14, -4), (0, 2)]], c_mid)
        _add_poly_to_sym(sym, [[(0, 2), (-16, 10), (0, 28)]], c_dark)
        _make_octagonal_gear(sym, 0.0, -4.0, 8.0, 4.2, c_gold, c_bronze, c_dark)

    elif suit == "diamonds":
        # 4-quadrant faceted ruby crystal diamond
        _add_poly_to_sym(sym, [[(0, -31), (-23, 0), (0, 0)]], c_light)
        _add_poly_to_sym(sym, [[(0, -31), (23, 0), (0, 0)]], c_mid)
        _add_poly_to_sym(sym, [[(-23, 0), (0, 31), (0, 0)]], c_mid)
        _add_poly_to_sym(sym, [[(23, 0), (0, 31), (0, 0)]], c_dark)
        _make_octagonal_gear(sym, 0.0, 0.0, 8.2, 4.2, c_gold, c_bronze, c_dark)

    else:  # clubs
        # 3 octagonal faceted clover lobes + tapered stem
        for lx, ly, col_a, col_b in [
            (0.0, -16.0, c_light, c_dark),
            (-15.0, 4.0, c_mid, c_dark),
            (15.0, 4.0, c_mid, c_dark),
        ]:
            lobe = _regular_poly(lx, ly, 12.5, 8, 22.5)
            _add_poly_to_sym(sym, [lobe], col_a)
            _add_poly_to_sym(sym, [[lobe[0], lobe[1], lobe[2], lobe[3], lobe[4], (lx, ly)]], col_b)
        _add_poly_to_sym(sym, [[(0, 6), (-4, 21), (-10, 29), (0, 29)]], c_mid)
        _add_poly_to_sym(sym, [[(0, 6), (0, 29), (10, 29), (4, 21)]], c_dark)
        _make_octagonal_gear(sym, 0.0, 0.0, 7.6, 3.8, c_gold, c_bronze, c_dark)

    return sym


def build_corner_pip_symbol(suit: str, pal_idx: Dict[str, int]) -> SymMesh:
    """Clean, high-contrast faceted corner suit pip (smaller, zero clutter, instantly readable)."""
    sym = SymMesh()
    is_red = suit in ("hearts", "diamonds")
    c_main = pal_idx["#c81928"] if is_red else pal_idx["#141312"]
    c_hi = pal_idx["#7a111a"] if is_red else pal_idx["#1f3b4d"]
    c_gold = pal_idx["#d8a84e"]

    if suit == "spades":
        _add_poly_to_sym(sym, [[(0, -14), (-11, 2), (-8, 9), (-2, 8), (-5, 14), (5, 14), (2, 8), (8, 9), (11, 2)]], c_main)
        _add_poly_to_sym(sym, [[(0, -14), (-11, 2), (-5, 5), (0, -2)]], c_hi)
        _add_poly_to_sym(sym, [_regular_poly(0, 1, 2.8, 6, 0)], c_gold)
    elif suit == "hearts":
        _add_poly_to_sym(sym, [[(0, -6), (-5, -13), (-11, -10), (-12, -2), (0, 14), (12, -2), (11, -10), (5, -13)]], c_main)
        _add_poly_to_sym(sym, [[(0, -6), (5, -13), (11, -10), (12, -2), (0, 14)]], c_hi)
        _add_poly_to_sym(sym, [_regular_poly(0, -2, 2.6, 6, 0)], c_gold)
    elif suit == "diamonds":
        _add_poly_to_sym(sym, [[(0, -15), (-11, 0), (0, 15), (11, 0)]], c_main)
        _add_poly_to_sym(sym, [[(0, -15), (11, 0), (0, 15)]], c_hi)
        _add_poly_to_sym(sym, [_regular_poly(0, 0, 2.6, 4, 0)], c_gold)
    else:  # clubs
        _add_poly_to_sym(sym, [_regular_poly(0, -7, 6.2, 8, 22.5)], c_main)
        _add_poly_to_sym(sym, [_regular_poly(-7, 2.5, 6.0, 8, 22.5)], c_main)
        _add_poly_to_sym(sym, [_regular_poly(7, 2.5, 6.0, 8, 22.5)], c_main)
        _add_poly_to_sym(sym, [[(-2, 4), (-5, 14), (5, 14), (2, 4)]], c_main)
        _add_poly_to_sym(sym, [_regular_poly(0, 0, 2.4, 6, 0)], c_gold)
    return sym


def build_chamfered_rank_symbols(c_default: int) -> Dict[str, SymMesh]:
    """
    Build crisp, condensed, chamfered geometric straight-line rank glyphs (A..K),
    centered at (0,0) with height ~34px (0 Beziers, instanced with per-instance color override!).
    """
    # Poly-list per rank: list of [outer_ring, optional_hole_ring...]
    # Designed in [-10..10] x [-17..17] (condensed Victorian playing-card proportion!)
    glyph_defs: Dict[str, List[List[List[Tuple[float, float]]]]] = {
        "A": [
            [
                [(-10, 17), (-3, -17), (3, -17), (10, 17), (5.5, 17), (3.8, 8), (-3.8, 8), (-5.5, 17)],
                [(0, -10), (2.7, 3.5), (-2.7, 3.5)],
            ]
        ],
        "2": [
            [[
                (-9, -11), (-4, -17), (5, -17), (9, -12), (9, -4), (5, 1), (-3.5, 12),
                (9, 12), (9, 17), (-9.5, 17), (-9.5, 12), (3.5, -4), (4, -10), (2, -12.5),
                (-2.5, -12.5), (-4.5, -9), (-9, -9),
            ]]
        ],
        "3": [
            [[
                (-8.5, -12), (-4, -17), (5, -17), (9, -12), (9, -4), (5, -1), (9, 3), (9, 12),
                (4.5, 17), (-5, 17), (-9, 12), (-5, 9), (-2.5, 12.5), (2.5, 12.5), (4.2, 10),
                (4.2, 4), (1.5, 1.5), (-3, 1.5), (-3, -3), (1.5, -3), (4.2, -5.5), (4.2, -10),
                (2.2, -12.5), (-2.2, -12.5), (-4.8, -9.5),
            ]]
        ],
        "4": [
            [
                [(1.5, 17), (1.5, 8.5), (-10, 8.5), (-10, 4), (1, -17), (6.5, -17), (6.5, 4), (10, 4), (10, 8.5), (6.5, 8.5), (6.5, 17)],
                [(1.5, 4), (1.5, -8.5), (-5.2, 4)],
            ]
        ],
        "5": [
            [[
                (-8.5, -17), (8.5, -17), (8.5, -12.5), (-4, -12.5), (-4.5, -4), (4, -5), (9, 0),
                (9, 12), (4.5, 17), (-5, 17), (-9, 12), (-5, 9), (-2.5, 12.5), (2.2, 12.5),
                (4.2, 10), (4.2, 2), (2, -0.5), (-4.5, -0.5), (-8.5, -1),
            ]]
        ],
        "6": [
            [
                [
                    (8, -13), (4, -17), (-4.5, -17), (-9, -11), (-9, 11.5), (-4.5, 17), (4.5, 17),
                    (9, 11.5), (9, 1), (4.5, -4), (-4.2, -4), (-4.2, -10), (-2, -12.5), (2.5, -12.5), (4.5, -10),
                ],
                [(-4.2, 0.5), (2.5, 0.5), (4.2, 2.5), (4.2, 10), (2.2, 12.5), (-2.2, 12.5), (-4.2, 10)],
            ]
        ],
        "7": [
            [[(-9, -17), (9, -17), (9, -12.5), (-0.5, 17), (-5.8, 17), (3.5, -12.5), (-9, -12.5)]]
        ],
        "8": [
            [
                [
                    (-4.5, -17), (4.5, -17), (8.8, -12), (8.8, -4), (5.5, -0.5), (9.2, 3),
                    (9.2, 12), (4.5, 17), (-4.5, 17), (-9.2, 12), (-9.2, 3), (-5.5, -0.5),
                    (-8.8, -4), (-8.8, -12),
                ],
                [(-4, -10.5), (-2, -12.5), (2, -12.5), (4, -10.5), (4, -4.5), (2, -2.5), (-2, -2.5), (-4, -4.5)],
                [(-4.2, 3.5), (-2, 1.5), (2, 1.5), (4.2, 3.5), (4.2, 10.5), (2, 12.5), (-2, 12.5), (-4.2, 10.5)],
            ]
        ],
        "9": [
            [
                [
                    (-8, 13), (-4, 17), (4.5, 17), (9, 11), (9, -11.5), (4.5, -17), (-4.5, -17),
                    (-9, -11.5), (-9, -1), (-4.5, 4), (4.2, 4), (4.2, 10), (2, 12.5), (-2.5, 12.5), (-4.5, 10),
                ],
                [(4.2, -0.5), (-2.5, -0.5), (-4.2, -2.5), (-4.2, -10), (-2.2, -12.5), (2.2, -12.5), (4.2, -10)],
            ]
        ],
        "10": [
            [[(-12.5, -11), (-8, -17), (-4.5, -17), (-4.5, 17), (-9, 17), (-9, -10), (-12.5, -6)]],
            [
                [(0, -12), (4, -17), (8.5, -17), (12.5, -12), (12.5, 12), (8.5, 17), (4, 17), (0, 12)],
                [(4.2, -10), (5.5, -12.5), (7, -12.5), (8.3, -10), (8.3, 10), (7, 12.5), (5.5, 12.5), (4.2, 10)],
            ],
        ],
        "J": [
            [[
                (-2, -17), (8.5, -17), (8.5, -12.5), (5.5, -12.5), (5.5, 11), (1, 17),
                (-5.5, 17), (-9.5, 12), (-9.5, 6), (-4.8, 6), (-4.8, 10.5), (-3, 12.5),
                (-0.5, 12.5), (0.8, 10.5), (0.8, -12.5), (-2, -12.5),
            ]]
        ],
        "Q": [
            [
                [
                    (-4.5, -17), (4.5, -17), (9.2, -11.5), (9.2, 11), (6.5, 14.5), (10.5, 18.5),
                    (7, 21), (3, 17), (-4.5, 17), (-9.2, 11.5), (-9.2, -11.5),
                ],
                [(-4.2, -10), (-2, -12.5), (2, -12.5), (4.2, -10), (4.2, 10), (2, 12.5), (-2, 12.5), (-4.2, 10)],
            ]
        ],
        "K": [
            [[
                (-9, -17), (-4.2, -17), (-4.2, -2.5), (4.5, -17), (9.8, -17), (1.2, -1.5),
                (10.2, 17), (4.8, 17), (-2, 2.5), (-4.2, 6), (-4.2, 17), (-9, 17),
            ]]
        ],
    }

    out: Dict[str, SymMesh] = {}
    for rank, shape_list in glyph_defs.items():
        sym = SymMesh()
        for rings in shape_list:
            _add_poly_to_sym(sym, rings, c_default)
        out[rank] = sym
    return out


def build_spot_frame_symbol(pal_idx: Dict[str, int]) -> SymMesh:
    """Deterministic straight-line Victorian Steampunk brass & bronze inner frame for spot cards 2..10."""
    sym = SymMesh()
    c_bronze = pal_idx["#9e6b27"]
    c_gold = pal_idx["#d8a84e"]
    c_dark = pal_idx["#6b3e19"]

    def rect_ring(x0, y0, x1, y1, t, col):
        outer = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
        inner = [(x0 + t, y0 + t), (x1 - t, y0 + t), (x1 - t, y1 - t), (x0 + t, y1 - t)]
        _add_poly_to_sym(sym, [outer, inner], col)

    # Outer bronze frame + inner gold accent rail (matches our low-poly Queen cards!)
    rect_ring(52, 46, 308, 458, 4.0, c_bronze)
    rect_ring(59, 53, 301, 451, 1.8, c_gold)

    # Corner octagonal brass rivets
    for rx, ry in [(64, 58), (296, 58), (64, 446), (296, 446)]:
        _add_poly_to_sym(sym, [_regular_poly(rx, ry, 4.5, 8, 22.5)], c_dark)
        _add_poly_to_sym(sym, [_regular_poly(rx, ry, 2.6, 8, 22.5)], c_gold)

    return sym


# ---------------------------------------------------------------------------
# Stage 3: PyTopo Hero Vectorization (preserving ALL protrusions past frame!)
# ---------------------------------------------------------------------------
# Court cards with a diagonal waist sash whose hand crosses y=50% (trace full card instead of 50% horizontal mirror)
FULL_CARD_COURTS = {"clubs_12_queen"}

def vectorize_hero_card_pytopo(
    png_path: Path,
    card_name: str,
    pal_idx: Dict[str, int],
    rdp_eps: float = 1.65,
    work_width: int = 720,
) -> SymMesh:
    """
    Vectorize a Nano Banana low-poly hero PNG with PyTopo:
      - Mirrored Court cards (J/Q/K not in FULL_CARD_COURTS): keeps FULL top half (x: 0..100%, y: 0..50%)
        with ONLY the top-left corner index box cleared to parchment -> preserves ALL protruding crowns,
        scepters, roses, weapons, and flourishes! Returned in card coords [0..360] x [0..252].
      - Full-card Courts & Aces: keeps FULL card (x: 0..100%, y: 0..100%) with top-left & bottom-right
        corner index boxes cleared to parchment -> returned in [0..360] x [0..504].
      - Jokers: keeps FULL card with zero clearing -> returned in [0..360] x [0..504].
    """
    is_court = any(k in card_name for k in ("_jack", "_queen", "_king"))
    is_mirrored_court = is_court and (card_name not in FULL_CARD_COURTS)
    is_ace = "_ace" in card_name

    im = Image.open(png_path).convert("RGB")
    tw = work_width
    th = int(round(tw * (CARD_H / CARD_W)))  # Exact 5:7 aspect (720x1008)
    im = im.resize((tw, th), Image.Resampling.LANCZOS)

    parchment_rgb = hex_to_rgb(LOWPOLY_STEAMPUNK_PALETTE[0])
    draw = ImageDraw.Draw(im)

    if is_court or is_ace:
        # Clear ONLY the top-left corner index area (x < 14.5%, y < 34%) so protruding
        # crowns (top), scepters/roses (right), and lower-left flourishes stay 100% intact!
        draw.rectangle([0, 0, int(tw * 0.145), int(th * 0.34)], fill=parchment_rgb)
    if is_ace or (is_court and not is_mirrored_court):
        # Also clear bottom-right corner index area on full-card Aces & full-card Courts
        draw.rectangle([int(tw * 0.855), int(th * 0.66), tw, th], fill=parchment_rgb)

    if is_mirrored_court:
        # Keep FULL width, top half (0..50% height) for 180-deg EMSH mirroring
        im = im.crop((0, 0, tw, th // 2))
        target_w, target_h = CARD_W, CARD_H * 0.5
    else:
        target_w, target_h = CARD_W, CARD_H

    arr = np.asarray(im)
    prot_indices = (
        LOWPOLY_STEAMPUNK_PALETTE.index("#141312"),
        LOWPOLY_STEAMPUNK_PALETTE.index("#c81928"),
    )
    reg_id, reg_col = quantize_and_despeckle(
        arr,
        LOWPOLY_STEAMPUNK_PALETTE,
        min_area_px=20,
        sliver_max_area=130,
        sliver_max_thickness=1.35,
        protected_colors=prot_indices,
        protected_min_area_px=5,
        bilateral_d=3,
        bilateral_sigma_color=18.0,
    )
    regions = extract_topological_polygons(reg_id, reg_col, rdp_eps=rdp_eps)

    sx = target_w / float(im.width)
    sy = target_h / float(im.height)

    sym = SymMesh()
    for cidx_raw, loops in regions:
        if cidx_raw == 0:  # Skip parchment background (handled by instanced card plate!)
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


# ---------------------------------------------------------------------------
# Stage 4: Pack Full 54-Card EMSH v3 & Render 9x6 Preview from Packed Geometry
# ---------------------------------------------------------------------------
def pack_emsh_v3(
    pal: Palette,
    symbols: List[SymMesh],
    cell_instances: List[List[Tuple[int, int, int, float, float, float, float, float]]],
    q_max: int = 1023,
) -> Tuple[bytes, dict, List[Tuple[List[Tuple[float, float, int]], List[int]]]]:
    """Pack into SolEngine EMSH v3 binary and return (raw_bytes, stats, decoded_symbols_for_preview)."""
    out = bytearray()
    out.extend(struct.pack("<4sHHffI", b"EMSH", 3, 0, CARD_W, CARD_H, len(cell_instances)))
    out.extend(struct.pack("<H", len(pal.colors)))
    for col in pal.colors:
        out.extend(struct.pack("<I", col & 0xFFFFFFFF))

    total_verts = 0
    total_tris = 0
    decoded_syms = []

    out.extend(struct.pack("<H", len(symbols)))
    for sym in symbols:
        xs = [v[0] for v in sym.verts]
        ys = [v[1] for v in sym.verts]
        min_x, max_x = min(xs), max(xs)
        min_y, max_y = min(ys), max(ys)
        span_x = max(max_x - min_x, 1e-4)
        span_y = max(max_y - min_y, 1e-4)

        dedup_verts: List[Tuple[int, int, int]] = []
        v_map: Dict[Tuple[int, int, int], int] = {}
        remap: List[int] = [0] * len(sym.verts)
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

        dedup_indices: List[int] = []
        for k in range(0, len(sym.indices), 3):
            a, b, c = remap[sym.indices[k]], remap[sym.indices[k + 1]], remap[sym.indices[k + 2]]
            if a != b and b != c and a != c:
                dedup_indices.extend((a, b, c))

        total_verts += len(dedup_verts)
        total_tris += len(dedup_indices) // 3

        # Reconstruct exact dequantized vertices for 100% faithful preview rendering
        deq_verts = [
            (min_x + (qx / float(q_max)) * span_x, min_y + (qy / float(q_max)) * span_y, cidx)
            for qx, qy, cidx in dedup_verts
        ]
        decoded_syms.append((deq_verts, dedup_indices))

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

    for insts in cell_instances:
        out.extend(struct.pack("<ffffH", 0.0, 0.0, CARD_W, CARD_H, len(insts)))
        for sym_idx, col_ov, flags, tx, ty, sx, sy, rot in insts:
            out.extend(struct.pack("<HBBfffff", sym_idx, col_ov & 0xFF, flags & 0xFF, tx, ty, sx, sy, rot))

    stats = {
        "palette_colors": len(pal.colors),
        "total_symbols": len(symbols),
        "stored_verts": total_verts,
        "stored_tris": total_tris,
    }
    return bytes(out), stats, decoded_syms


def render_54_card_preview(
    pal: Palette,
    decoded_syms: List[Tuple[List[Tuple[float, float, int]], List[int]]],
    cell_instances: List[List[Tuple[int, int, int, float, float, float, float, float]]],
    out_jpg: Path,
    card_px_w: int = 240,
    card_px_h: int = 336,
) -> None:
    """Render all 54 cards (9x6 grid) directly from the dequantized EMSH v3 geometry."""
    cols, rows = 9, 6
    pad = 8
    sheet_w = pad + cols * (card_px_w + pad)
    sheet_h = pad + rows * (card_px_h + pad)
    sheet = Image.new("RGB", (sheet_w, sheet_h), (24, 28, 34))

    pal_rgb = [((c & 0xFF), (c >> 8) & 0xFF, (c >> 16) & 0xFF) for c in pal.colors]
    ss = 2
    cw_ss, ch_ss = card_px_w * ss, card_px_h * ss
    scale_x = cw_ss / CARD_W
    scale_y = ch_ss / CARD_H

    for cidx, insts in enumerate(cell_instances):
        card_im = Image.new("RGB", (cw_ss, ch_ss), (243, 234, 214))
        draw = ImageDraw.Draw(card_im)
        for sym_idx, col_ov, flags, tx, ty, sx, sy, rot in insts:
            verts, indices = decoded_syms[sym_idx]
            rot180 = (flags & 4) != 0
            # Transform vertices
            t_pts = []
            t_cols = []
            for vx, vy, vc in verts:
                x = vx * sx
                y = vy * sy
                if rot180:
                    x, y = -x, -y
                x = (x + tx) * scale_x
                y = (y + ty) * scale_y
                t_pts.append((x, y))
                t_cols.append(pal_rgb[col_ov if col_ov != COLOR_OVERRIDE else vc])
            for k in range(0, len(indices), 3):
                i0, i1, i2 = indices[k], indices[k + 1], indices[k + 2]
                draw.polygon([t_pts[i0], t_pts[i1], t_pts[i2]], fill=t_cols[i0])

        card_small = card_im.resize((card_px_w, card_px_h), Image.Resampling.LANCZOS)
        col = cidx % cols
        row = cidx // cols
        sheet.paste(card_small, (pad + col * (card_px_w + pad), pad + row * (card_px_h + pad)))

    out_jpg.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(out_jpg, "JPEG", quality=92)
    print(f"[Steampunk Low-Poly] Saved 54-card preview: {out_jpg} ({out_jpg.stat().st_size:,} B)")


def main():
    ap = argparse.ArgumentParser(description="Build 54-card Low-Poly Victorian Steampunk EMSH v3 deck.")
    ap.add_argument("--stage", choices=["heroes", "compile", "all"], default="all")
    ap.add_argument("--workers", type=int, default=3)
    ap.add_argument("--eps", type=float, default=1.65, help="PyTopo RDP simplification epsilon (px at 720px width)")
    ap.add_argument("--q-max", type=int, default=1023, help="EMSH v3 quantization range (1023=10-bit, 2047=11-bit)")
    ap.add_argument("--force", action="store_true", help="Regenerate hero PNGs even if cached")
    ap.add_argument("-o", "--out", default="decks/steampunk_lowpoly.eats", help="Output .eats path")
    args = ap.parse_args()

    src_dir = Path("assets/deck_cards/steampunk_vector/png")
    out_dir = Path("assets/deck_cards/steampunk_lowpoly")
    png_dir = out_dir / "png"
    png_dir.mkdir(parents=True, exist_ok=True)

    # Seed the two verified v2 Queen anchors directly from our pilot!
    pilot_dir = Path("assets/deck_cards/steampunk_lowpoly_pilot_v2")
    for anchor_name in ("spades_12_queen", "hearts_12_queen"):
        dst = png_dir / f"{anchor_name}.png"
        src_pilot = pilot_dir / f"{anchor_name}_lowpoly_v2.png"
        if not dst.exists() and src_pilot.exists():
            shutil.copy2(src_pilot, dst)
            print(f"  [seed] Copied verified anchor {dst.name}")

    black_anchor = png_dir / "spades_12_queen.png"
    red_anchor = png_dir / "hearts_12_queen.png"

    if args.stage in ("heroes", "all"):
        api_key = deck_pipeline._load_gemini_api_key()
        if not api_key:
            print("Error: GEMINI_API_KEY not found.")
            sys.exit(1)

        remaining = [c for c in HERO_CARDS if not (png_dir / f"{c}.png").exists() or args.force]
        if remaining:
            print(f"[Steampunk Low-Poly] Restyling {len(remaining)} hero cards via Nano Banana 3 (workers={args.workers})...")
            with concurrent.futures.ThreadPoolExecutor(max_workers=args.workers) as ex:
                futs = {
                    ex.submit(restyle_hero_card, c, src_dir, png_dir, black_anchor, red_anchor, api_key, args.force): c
                    for c in remaining
                }
                failed = []
                for f in concurrent.futures.as_completed(futs):
                    cname = futs[f]
                    try:
                        if not f.result():
                            failed.append(cname)
                    except Exception as e:
                        print(f"  [EXC] {cname}: {e}")
                        failed.append(cname)
                if failed:
                    print(f"[ERR] Failed hero cards: {failed}")
                    sys.exit(1)
        else:
            print("[Steampunk Low-Poly] All 18 hero PNGs already cached.")

    if args.stage in ("compile", "all"):
        print(f"\n[Steampunk Low-Poly] Vectorizing 18 hero cards with PyTopo (eps={args.eps}px) & assembling 54-card EMSH v3...")
        pal = Palette()
        pal_idx: Dict[str, int] = {}
        for hx in LOWPOLY_STEAMPUNK_PALETTE:
            r, g, b = hex_to_rgb(hx)
            abgr = (0xFF << 24) | (b << 16) | (g << 8) | r
            pal_idx[hx] = pal.idx(abgr)

        symbols: List[SymMesh] = []

        # 0: Card plate (full-bleed parchment rectangle)
        plate_sym = SymMesh()
        _add_poly_to_sym(plate_sym, [[(0, 0), (CARD_W, 0), (CARD_W, CARD_H), (0, CARD_H)]], pal_idx["#f3ead6"])
        sym_plate = len(symbols)
        symbols.append(plate_sym)

        # 1: Spot card Victorian brass frame
        sym_spot_frame = len(symbols)
        symbols.append(build_spot_frame_symbol(pal_idx))

        # 2..5: Faceted field suit pips
        sym_field_pip: Dict[str, int] = {}
        for suit in ("spades", "hearts", "clubs", "diamonds"):
            sym_field_pip[suit] = len(symbols)
            symbols.append(build_faceted_suit_pip_symbol(suit, pal_idx))

        # 6..9: Faceted corner suit pips
        sym_corner_pip: Dict[str, int] = {}
        for suit in ("spades", "hearts", "clubs", "diamonds"):
            sym_corner_pip[suit] = len(symbols)
            symbols.append(build_corner_pip_symbol(suit, pal_idx))

        # 10..22: Chamfered rank glyphs A..K
        rank_syms = build_chamfered_rank_symbols(pal_idx["#141312"])
        sym_rank: Dict[str, int] = {}
        for rk, rsym in rank_syms.items():
            sym_rank[rk] = len(symbols)
            symbols.append(rsym)

        # Hero card meshes via PyTopo
        hero_sym_map: Dict[str, int] = {}
        t_all = time.perf_counter()
        for cname in HERO_CARDS:
            p = png_dir / f"{cname}.png"
            t0 = time.perf_counter()
            hsym = vectorize_hero_card_pytopo(p, cname, pal_idx, rdp_eps=args.eps)
            dt = (time.perf_counter() - t0) * 1000.0
            hero_sym_map[cname] = len(symbols)
            symbols.append(hsym)
            print(f"  [PyTopo] {cname:<18s} -> {len(hsym.indices)//3:4d} tris, {len(hsym.verts):4d} verts ({dt:.0f} ms)")
        print(f"  Vectorized all 18 heroes in {time.perf_counter() - t_all:.2f}s")

        # Assemble 54 card cells in deck_pipeline.CARD_NAMES order
        cell_instances: List[List[Tuple[int, int, int, float, float, float, float, float]]] = [[] for _ in range(54)]
        rank_name_map = {"ace": "A", "jack": "J", "queen": "Q", "king": "K"}

        for cidx, cname in enumerate(deck_pipeline.CARD_NAMES):
            insts = cell_instances[cidx]
            # Every card starts with the shared parchment card plate
            insts.append((sym_plate, COLOR_OVERRIDE, 0, 0.0, 0.0, 1.0, 1.0, 0.0))

            if cname.startswith("joker"):
                insts.append((hero_sym_map[cname], COLOR_OVERRIDE, 0, 0.0, 0.0, 1.0, 1.0, 0.0))
                continue

            parts = cname.split("_")
            suit = parts[0]
            is_red = suit in ("hearts", "diamonds")
            idx_col = pal_idx["#c81928"] if is_red else pal_idx["#141312"]

            if cname in hero_sym_map:
                is_mirrored_court = any(k in cname for k in ("_jack", "_queen", "_king")) and (cname not in FULL_CARD_COURTS)
                rank_str = rank_name_map[parts[-1]]
                hsym_id = hero_sym_map[cname]
                if is_mirrored_court:
                    # Top half upright + bottom half 180-deg mirrored around (180, 252)!
                    insts.append((hsym_id, COLOR_OVERRIDE, 0, 0.0, 0.0, 1.0, 1.0, 0.0))
                    insts.append((hsym_id, COLOR_OVERRIDE, 4, CARD_W, CARD_H, 1.0, 1.0, 0.0))
                else:
                    # Full Ace or full-card Court
                    insts.append((hsym_id, COLOR_OVERRIDE, 0, 0.0, 0.0, 1.0, 1.0, 0.0))
            else:
                rank_num = int(parts[1])
                rank_str = str(rank_num)
                # Shared Victorian frame + instanced low-poly steampunk pips
                insts.append((sym_spot_frame, COLOR_OVERRIDE, 0, 0.0, 0.0, 1.0, 1.0, 0.0))
                pip_scale = 1.32 if rank_num <= 6 else 1.15
                fpip_id = sym_field_pip[suit]
                for px, py, inv in PIP_LAYOUTS[rank_num]:
                    insts.append((fpip_id, COLOR_OVERRIDE, 4 if inv else 0, float(px), float(py), pip_scale, pip_scale, 0.0))

            # Uniform deterministic corner rank + suit pip (top-left & 180-deg bottom-right)
            rk_id = sym_rank[rank_str]
            cpip_id = sym_corner_pip[suit]
            rk_sx = 1.04 if rank_str == "10" else 1.24
            rk_sy = 1.38
            # Top-left
            insts.append((rk_id, idx_col, 0, 26.0, 44.0, rk_sx, rk_sy, 0.0))
            insts.append((cpip_id, COLOR_OVERRIDE, 0, 26.0, 92.0, 1.26, 1.26, 0.0))
            # Bottom-right (180° rotated)
            insts.append((rk_id, idx_col, 4, CARD_W - 26.0, CARD_H - 44.0, rk_sx, rk_sy, 0.0))
            insts.append((cpip_id, COLOR_OVERRIDE, 4, CARD_W - 26.0, CARD_H - 92.0, 1.26, 1.26, 0.0))

        raw_emsh, stats, decoded_syms = pack_emsh_v3(pal, symbols, cell_instances, q_max=args.q_max)
        comp = zlib.compress(raw_emsh, level=9)
        b64 = base64.b64encode(comp).decode("ascii")

        eats_content = f'''# SolEngine Deck Recipe — Victorian Steampunk (Low-Poly EMSH v3)
# Outline-free low-poly Victorian Steampunk artwork (Nano Banana 3 + PyTopo
# topological shared-edge vectorization) compiled into compact GPU-ready EMSH v3:
# zero Bezier curves, 180-degree court mirroring with protruding elements preserved,
# cross-card symbol instancing, and quantized SoA delta-varint meshes.

sol.define_deck({{
    id: "steampunk_lowpoly",
    name: "Victorian Steampunk (Low-Poly)",
    author: "SolEngine / Nano Banana 3 + PyTopo",
    description: "Ultra-compact zero-Bezier low-poly Victorian Steampunk deck (EMSH v3 instanced mesh).",
    version: 1
}})

deck_blob = """{b64}"""

sol.set_deck(deck_blob, {{
    format: "emshz",
    card_w: 360,
    card_h: 504,
    theme_id: "steampunk_lowpoly"
}})
'''
        out_path = Path(args.out)
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_text(eats_content, encoding="utf-8")

        print(f"\n[Steampunk Low-Poly] Wrote {out_path}:")
        print(f"  Stats       : {stats}")
        print(f"  Raw EMSH v3 : {len(raw_emsh):,} bytes ({len(raw_emsh)/1024:.1f} KB)")
        print(f"  EMSHZ (zlib): {len(comp):,} bytes ({len(comp)/1024:.1f} KB)")
        print(f"  .eats total : {len(eats_content):,} bytes ({len(eats_content)/1024:.1f} KB)")

        # Render full 54-card preview directly from the dequantized EMSH v3 geometry!
        render_54_card_preview(pal, decoded_syms, cell_instances, out_dir / "full_54_preview.jpg")


if __name__ == "__main__":
    main()

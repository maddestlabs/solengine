#!/usr/bin/env python3
"""
Full 54-Card Seeded Modular Victorian Steampunk Deck Builder (EMSH v3 + PyTopo)
===============================================================================
Builds `decks/steampunk_modular.eats` (~85-110 KB, seeded: true, zero Beziers):
  - Reuses verified Queen modular assets + 4 Hero Aces + 2 Hero Jokers.
  - Generates suit-agnostic King & Jack inward-hand mannequins + in-context
    diverse faces, garments, headgear, eyewear, beards/mustaches, and 2 extra
    chroma-keyed held props (sword, astrolabe).
  - Extracts all symbols with PyTopo + Oklab perceptual dE + 19-slot semantic
    palette promotion (protected EYE_WHITE, 3-tone SKIN, 3-tone HAIR/BEARD/BROWS,
    2-tone LIPS) + real hand-front gripping finger overlays.
  - Compiles a single EMSH v3 symbol library (cellCount=0) and writes
    `decks/steampunk_modular.eats` calling `sol.set_emsh_deck(symbol_blob, cells, opts)`.
  - Renders full 54-card and multi-seed J/Q/K visual audit sheets.
"""

import argparse
import base64
import concurrent.futures
import math
import os
import sys
import time
import zlib
from pathlib import Path
from typing import Dict, List, Optional, Tuple

import cv2
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import deck_pipeline
from build_sol_classic import COLOR_OVERRIDE, Palette, SymMesh
from build_steampunk_lowpoly_deck import (
    CARD_H,
    CARD_W,
    LOWPOLY_STEAMPUNK_PALETTE,
    PIP_LAYOUTS,
    _add_poly_to_sym,
    build_chamfered_rank_symbols,
    build_corner_pip_symbol,
    build_faceted_suit_pip_symbol,
    build_spot_frame_symbol,
    pack_emsh_v3,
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
from pilot_modular_lowpoly_queen_v2 import (
    IN_CONTEXT_OUTFITS as QUEEN_OUTFITS,
    IN_CONTEXT_PARTS as QUEEN_PARTS,
    generate_in_context_part,
)
from pilot_modular_lowpoly_queen_v3 import (
    HAIR_RAMPS,
    LIP_RAMPS,
    SEMANTIC_PALETTE_DEFAULT,
    SKIN_RAMPS,
    _relabel_map,
    _regions_to_sym,
    extract_in_context_part_oklab,
    rgb_to_oklab,
)

# Softer, sculptural skin ramps (reduced shadow harshness so cheeks/chin never look like stubble)
SKIN_RAMPS_SMOOTH = {
    "Pale Porcelain": ("#fdf7f2", "#f4e5db", "#dcc4b6"),
    "Fair Ivory":     ("#fbf1e6", "#efd6c2", "#d2b29b"),
    "Warm Peach":     ("#f7e3ce", "#e5c3a5", "#c49b7c"),
    "Golden Olive":   ("#ebd1b4", "#d4ae87", "#ae8762"),
    "Warm Tan":       ("#dfb992", "#c4966a", "#9c704a"),
    "Light Brown":    ("#c9996f", "#aa774f", "#845738"),
}

# Skin-matched subtle natural masculine lip tones for King & Jack (NEVER pure/dark red!)
LIP_RAMPS_MASC_BY_SKIN = [
    ("#d9b4a6", "#bd9587"),  # Pale Porcelain
    ("#cfa492", "#b08472"),  # Fair Ivory
    ("#c4937e", "#a1725e"),  # Warm Peach
    ("#b38368", "#8f6249"),  # Golden Olive
    ("#a17054", "#7d5139"),  # Warm Tan
    ("#8a5b40", "#69412b"),  # Light Brown
]

# Youthful hair pool for Jack (NO silver/white, NO ash/honey blond)
HAIR_RAMPS_JACK_KEYS = [
    "Jet Black",
    "Espresso Brown",
    "Chestnut Brown",
    "Dusty Red",
    "Copper Red",
]

# Smooth, youthful, low-polygon-count Queen face variants (only 5-7 large clean planes!)
QUEEN_FACES_SMOOTH = {
    "queen_face_grace": (
        (0.51, 0.21, 0.76, 0.58),
        "Edit ONLY the Queen's inner face to give her a YOUTHFUL, SMOOTH, ULTRA-CLEAN aristocratic low-poly face with large simple planes: "
        "use ONLY 5-7 LARGE, SMOOTH, FLAT GEOMETRIC PLANES across her entire forehead, cheeks, nose, and chin — ZERO small cheek/jawline shadow fragments, "
        "ZERO wrinkles, ZERO nasolabial lines, ZERO dark chin shadows! Graceful gently arched brows, clean expressive eyes, smooth unlined cheeks, and poised crimson lips (#c81928). "
        "CRITICAL LOCK: Keep exact eye-center positions, outer hair silhouette, neck collar, robes, hands, and golden frame 100% PIXEL-LOCKED to Image 1!",
    ),
    "queen_face_serene": (
        (0.51, 0.21, 0.76, 0.58),
        "Edit ONLY the Queen's inner face to give her a YOUTHFUL, SMOOTH, gentle-smiling serene low-poly face with large simple planes: "
        "use ONLY 5-7 LARGE, SMOOTH, FLAT GEOMETRIC PLANES across her entire forehead, cheeks, nose, and chin — ZERO small cheek/jawline shadow fragments, "
        "ZERO wrinkles, ZERO nasolabial lines, ZERO dark chin shadows! Soft rounded youthful cheeks, smaller delicate nose, warm eyes, and softly upturned crimson lips (#c81928). "
        "CRITICAL LOCK: Keep exact eye-center positions, outer hair silhouette, neck collar, robes, hands, and golden frame 100% PIXEL-LOCKED to Image 1!",
    ),
    "queen_face_radiant": (
        (0.51, 0.21, 0.76, 0.58),
        "Edit ONLY the Queen's inner face to give her a YOUTHFUL, SMOOTH, confident radiant sovereign low-poly face with large simple planes: "
        "use ONLY 5-7 LARGE, SMOOTH, FLAT GEOMETRIC PLANES across her entire forehead, cheeks, nose, and chin — ZERO small cheek/jawline shadow fragments, "
        "ZERO wrinkles, ZERO nasolabial lines, ZERO dark chin shadows! Crisp youthful brow arch, bright eyes, clean sculpted nose, smooth luminous chin, and classic crimson lips (#c81928). "
        "CRITICAL LOCK: Keep exact eye-center positions, outer hair silhouette, neck collar, robes, hands, and golden frame 100% PIXEL-LOCKED to Image 1!",
    ),
}

# ---------------------------------------------------------------------------
# Prompts for Suit-Agnostic King & Jack Mannequins + Modular Parts + Props
# ---------------------------------------------------------------------------

KING_BASE_PROMPT = (
    "Create an outline-free, flat-shaded LOW-POLY Victorian Steampunk KING playing card in the EXACT geometric art style, "
    "framing, and proportions of Image 1 (the Queen), but depicting a regal, clean-shaven, bare-headed Victorian Steampunk KING "
    "(3/4 portrait facing right, strong noble jawline, NO crown, NO hat, NO eyewear, NO beard/mustache, NO held weapon/prop).\n"
    "CRITICAL LAYOUT & MODULARITY RULES:\n"
    "1. EXACT 180-DEGREE MIRRORED COURT CARD inside the same crisp rectangular burnished-gold inner frame on flat antique cream parchment (#f3ead6). "
    "Leave the upper-left interior corner inside the golden frame (where Image 1 has a spade) COMPLETELY BLANK antique parchment (#f3ead6) — NO suit emblem at all!\n"
    "2. INWARD GRIPPING HAND: Place his left ivory hand cleanly inward on the left-center of his torso (exact same position as Image 1's closed fist, around x=38%..45%, y=38%..46%) in a neat closed-grip fist ready to hold a vertical staff/sword shaft.\n"
    "3. 3-TONE FACETED HAIR: Give him neat Victorian swept-back hair shaded in 3 distinct low-poly tones (#3a6073 teal highlight, #1f3b4d slate navy midtone, #141312 charcoal shadow).\n"
    "4. CRISP FACE & CHEEK EDGES: Shade his face and hand in #fbf6ea (ivory highlight) and #c9b799 (warm shadow) — keep the outer right edge of his cheek/jaw clearly defined in #fbf6ea or #c9b799 (never #f3ead6 on the outer cheek border) so his face separates cleanly from the #f3ead6 background.\n"
    "5. ROBES: Broad-shouldered Victorian royal slate navy (#1f3b4d), crimson (#c81928), and burnished brass (#d8a84e/#9e6b27) sovereign robes with a clean horizontal waist sash.\n"
    "6. STRICT STYLE: Outline-free straight-edged geometric polygons ONLY. ZERO black ink outlines, ZERO gradients, ZERO blur. LOCKED 11-COLOR PALETTE: #f3ead6, #fbf6ea, #c9b799, #141312, #1f3b4d, #3a6073, #d8a84e, #9e6b27, #6b3e19, #c81928, #7a111a."
)

JACK_BASE_PROMPT = (
    "Create an outline-free, flat-shaded LOW-POLY Victorian Steampunk JACK (Knave / Airship Lieutenant) playing card in the EXACT geometric art style, "
    "framing, and proportions of Image 1 (the Queen), depicting a youthful, dashing, clean-shaven, bare-headed Victorian Steampunk JACK "
    "(3/4 portrait facing right, lean youthful jawline, NO hat, NO crown, NO eyewear, NO facial hair, NO held prop).\n"
    "CRITICAL LAYOUT & MODULARITY RULES:\n"
    "1. EXACT 180-DEGREE MIRRORED COURT CARD inside the same crisp rectangular burnished-gold inner frame on flat antique cream parchment (#f3ead6). "
    "Leave the upper-left interior corner inside the golden frame (where Image 1 has a spade) COMPLETELY BLANK antique parchment (#f3ead6) — NO suit emblem at all!\n"
    "2. INWARD GRIPPING HAND: Place his left ivory hand cleanly inward on the left-center of his torso (exact same position as Image 1's closed fist, around x=38%..45%, y=38%..46%) in a neat closed-grip fist ready to hold a vertical prop shaft.\n"
    "3. 3-TONE FACETED HAIR: Give him stylish Victorian tousled short hair shaded in 3 distinct low-poly tones (#3a6073 teal highlight, #1f3b4d slate navy midtone, #141312 charcoal shadow).\n"
    "4. CRISP FACE & CHEEK EDGES: Shade his face and hand in #fbf6ea (ivory highlight) and #c9b799 (warm shadow) — keep the outer right edge of his cheek/jaw clearly defined in #fbf6ea or #c9b799 (never #f3ead6 on the outer cheek border) so his face separates cleanly from the #f3ead6 background.\n"
    "5. TUNIC: Sharp Victorian steampunk lieutenant tunic in slate navy (#1f3b4d), crimson (#c81928) sash, and burnished brass (#d8a84e/#9e6b27) collar/cuffs with a clean horizontal waist belt.\n"
    "6. STRICT STYLE: Outline-free straight-edged geometric polygons ONLY. ZERO black ink outlines, ZERO gradients, ZERO blur. LOCKED 11-COLOR PALETTE: #f3ead6, #fbf6ea, #c9b799, #141312, #1f3b4d, #3a6073, #d8a84e, #9e6b27, #6b3e19, #c81928, #7a111a."
)

KING_FACES = {
    "king_face_noble": (
        (0.46, 0.16, 0.80, 0.58),
        "Edit ONLY the King's inner facial features (brows, eyes, nose, cheekbones, jawline, lips) to give him a wise, aristocratic, sharp-featured sovereign face with slightly arched brows and an aquiline nose. "
        "CRITICAL LOCK: Keep exact eye-center positions, outer hair silhouette, collar, robes, hand, and golden frame 100% PIXEL-LOCKED to Image 1!",
    ),
    "king_face_weathered": (
        (0.46, 0.16, 0.80, 0.58),
        "Edit ONLY the King's inner facial features (brows, eyes, nose, cheekbones, jawline, lips) to give him a rugged, battle-tested, commanding airship-captain face with thick stern brows, broader nose bridge, and angular cheekbones. "
        "CRITICAL LOCK: Keep exact eye-center positions, outer hair silhouette, collar, robes, hand, and golden frame 100% PIXEL-LOCKED to Image 1!",
    ),
}

KING_BEARDS = {
    "king_beard_royal": (
        (0.46, 0.34, 0.80, 0.62),
        "Add ONLY a neatly trimmed low-poly royal Victorian full beard and mustache covering his chin and upper lip (matching his exact 3/4 perspective), shaded in the EXACT 3-tone hair colors (#3a6073 highlight, #1f3b4d midtone, #141312 shadow). "
        "Keep his eyes, nose, forehead, hair, robes, hand, and everything else 100% IDENTICAL to Image 1!",
    ),
    "king_beard_imperial": (
        (0.46, 0.34, 0.80, 0.62),
        "Add ONLY a distinguished Victorian pointed goatee beard and sculpted curled handlebar mustache (matching his exact 3/4 perspective), shaded in the EXACT 3-tone hair colors (#3a6073 highlight, #1f3b4d midtone, #141312 shadow). "
        "Keep his eyes, nose, forehead, hair, robes, hand, and everything else 100% IDENTICAL to Image 1!",
    ),
}

KING_PARTS = {
    "king_crown_clockwork": (
        "headgear",
        (0.36, 0.00, 0.88, 0.34),
        "Add ONLY a grand imperial Victorian brass clockwork crown with bold geometric spikes, a faceted crimson center ruby, and small octagonal brass gear accents resting naturally and level on top of his head (matching his 3/4 angle). Keep his face, eyes, hair below the crown, robes, and everything else 100% IDENTICAL to Image 1!",
    ),
    "king_hat_bowler": (
        "headgear",
        (0.36, 0.00, 0.90, 0.36),
        "Add ONLY a stately Victorian steampunk tall top hat in deep slate navy (#1f3b4d) with a burnished brass hatband (#d8a84e), brass gear emblem, and crimson ribbon accent resting naturally on top of his head. Keep his face, eyes, hair below the brim, robes, and everything else 100% IDENTICAL to Image 1!",
    ),
    "king_eye_goggles": (
        "eyewear",
        (0.44, 0.08, 0.84, 0.36),
        "Add ONLY chunky hexagonal brass steampunk goggles with faceted muted-teal lenses (#3a6073) resting snugly across his forehead right above his eyebrows (matching his 3/4 angle). Keep his eyes, nose, hair, robes, and everything else 100% IDENTICAL to Image 1!",
    ),
    "king_eye_monocle": (
        "eyewear",
        (0.44, 0.14, 0.86, 0.50),
        "Add ONLY a SMALL, crisp single octagonal brass steampunk monocle fitted over ONLY his left eye (viewer's right eye) with a short thin geometric brass chain draping down his cheek. Keep his other eye, nose, robes, and everything else 100% IDENTICAL to Image 1!",
    ),
}

KING_OUTFITS = {
    "king_outfit_greatcoat": (
        (0.14, 0.44, 0.88, 1.00),
        "Redesign ONLY his royal torso garment below his chin into a grand Victorian Airship Sovereign double-breasted greatcoat with wide burnished-gold shoulder epaulets, crimson velvet lapels, and bold brass gear buttons. Keep his head, face, hair, left fist hand position, and golden frame 100% IDENTICAL to Image 1!",
    ),
    "king_outfit_cuirass": (
        (0.14, 0.44, 0.88, 1.00),
        "Redesign ONLY his royal torso garment below his chin into an ornate Steampunk brass-and-bronze armored clockwork cuirass breastplate with an octagonal brass gear medallion at chest center, layered bronze pauldrons, and crimson cape panels. Keep his head, face, hair, left fist hand position, and golden frame 100% IDENTICAL to Image 1!",
    ),
}

JACK_FACES = {
    "jack_face_dashing": (
        (0.46, 0.16, 0.80, 0.58),
        "Edit ONLY the Jack's inner facial features (brows, eyes, nose, cheeks, jawline, lips) to give him a charismatic, confident, roguish-smiling face with lively arched brows and a subtle confident smirk. "
        "CRITICAL LOCK: Keep exact eye-center positions, outer hair silhouette, collar, tunic, hand, and golden frame 100% PIXEL-LOCKED to Image 1!",
    ),
    "jack_face_keen": (
        (0.46, 0.16, 0.80, 0.58),
        "Edit ONLY the Jack's inner facial features (brows, eyes, nose, cheeks, jawline, lips) to give him a sharp, focused, keen-eyed inventor/scout face with crisp straight brows, defined cheekbones, and a determined expression. "
        "CRITICAL LOCK: Keep exact eye-center positions, outer hair silhouette, collar, tunic, hand, and golden frame 100% PIXEL-LOCKED to Image 1!",
    ),
}

JACK_BEARDS = {
    "jack_mustache": (
        (0.46, 0.34, 0.80, 0.58),
        "Add ONLY a crisp, dashing Victorian curled handlebar mustache above his upper lip (matching his exact 3/4 perspective), shaded in the EXACT 3-tone hair colors (#3a6073 highlight, #1f3b4d midtone, #141312 shadow). "
        "Keep his eyes, nose, chin, hair, tunic, hand, and everything else 100% IDENTICAL to Image 1!",
    ),
}

JACK_PARTS = {
    "jack_hat_cap": (
        "headgear",
        (0.36, 0.00, 0.90, 0.36),
        "Add ONLY a stylish Victorian airship-officer peaked naval cap in deep slate navy (#1f3b4d) with a burnished brass visor trim and small octagonal brass gear badge resting naturally on top of his head. Keep his face, eyes, hair below the cap, tunic, and everything else 100% IDENTICAL to Image 1!",
    ),
    "jack_hat_tricorn": (
        "headgear",
        (0.36, 0.00, 0.90, 0.36),
        "Add ONLY a jaunty Victorian steampunk bicorn/tricorn adventurer hat in dark bronze leather (#6b3e19/#9e6b27) with a brass buckle and small crimson feather plume resting naturally on top of his head. Keep his face, eyes, hair below the brim, tunic, and everything else 100% IDENTICAL to Image 1!",
    ),
    "jack_eye_goggles": (
        "eyewear",
        (0.44, 0.08, 0.84, 0.36),
        "Add ONLY chunky hexagonal brass aviator goggles with faceted muted-teal glass lenses (#3a6073) resting snugly across his forehead right above his eyebrows. Keep his eyes, nose, hair, tunic, and everything else 100% IDENTICAL to Image 1!",
    ),
    "jack_eye_spectacles": (
        "eyewear",
        (0.44, 0.14, 0.84, 0.44),
        "Add ONLY crisp octagonal Victorian brass spectacles with thin straight brass frames and pale-teal lenses sitting naturally across the bridge of his nose over both eyes. Keep his eyes visible, hair, tunic, and everything else 100% IDENTICAL to Image 1!",
    ),
}

JACK_OUTFITS = {
    "jack_outfit_aviator": (
        (0.14, 0.44, 0.88, 1.00),
        "Redesign ONLY his torso garment below his chin into a bold Steampunk airship-aviator leather-and-brass flight jacket (#6b3e19/#9e6b27) with diagonal brass buckle straps, slate-navy collar, and crimson scarf trim. Keep his head, face, hair, left fist hand position, and golden frame 100% IDENTICAL to Image 1!",
    ),
    "jack_outfit_vest": (
        (0.14, 0.44, 0.88, 1.00),
        "Redesign ONLY his torso garment below his chin into a sharp Victorian crimson-velvet waistcoat (#c81928/#7a111a) with a burnished brass pocket-watch chain, clockwork gear lapel pin, and slate-navy coat sleeves. Keep his head, face, hair, left fist hand position, and golden frame 100% IDENTICAL to Image 1!",
    ),
}

EXTRA_PROPS = {
    "prop_sword": (
        "Generate a single isolated vertical outline-free LOW-POLY Victorian Steampunk clockwork broadsword / royal saber "
        "on a SOLID PURE CHROMA MAGENTA (#ff00ff) background. "
        "Faceted steel-teal (#3a6073/#fbf6ea) straight geometric blade pointing upward, ornate burnished-brass (#d8a84e/#9e6b27) "
        "crossguard with a small octagonal gear and faceted crimson (#c81928) pommel gem, dark bronze grip at bottom-center. "
        "ZERO black outlines, ZERO shadows on the magenta background, ONLY flat straight-edged geometric polygons from the 11-color steampunk palette."
    ),
    "prop_astrolabe": (
        "Generate a single isolated vertical outline-free LOW-POLY Victorian Steampunk celestial brass astrolabe staff "
        "on a SOLID PURE CHROMA MAGENTA (#ff00ff) background. "
        "Straight bronze/brass shaft at bottom-center topped with a bold geometric octagonal brass astrolabe ring (#d8a84e/#9e6b27), "
        "sharp golden compass rays, and a central faceted muted-teal (#3a6073) & crimson (#c81928) crystal core. "
        "ZERO black outlines, ZERO shadows on the magenta background, ONLY flat straight-edged geometric polygons from the 11-color steampunk palette."
    ),
}


def generate_mannequin(name: str, ref_png: Path, out_png: Path, prompt: str, api_key: str, force: bool = False) -> bool:
    if out_png.exists() and not force:
        print(f"  [skip] {out_png.name} cached")
        return True
    out_png.parent.mkdir(parents=True, exist_ok=True)
    for attempt in range(3):
        try:
            print(f"  [Nano Banana Mannequin] Generating {name} (attempt {attempt + 1})...")
            img_bytes = deck_pipeline._call_raster_2k_rest(
                api_key=api_key,
                model_name="gemini-nano-banana-3",
                prompt_text=prompt,
                image_paths=[str(ref_png)],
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


def generate_chroma_prop(name: str, out_png: Path, prompt: str, api_key: str, force: bool = False) -> bool:
    if out_png.exists() and not force:
        print(f"  [skip] {out_png.name} cached")
        return True
    out_png.parent.mkdir(parents=True, exist_ok=True)
    for attempt in range(3):
        try:
            print(f"  [Nano Banana Prop] Generating {name} (attempt {attempt + 1})...")
            img_bytes = deck_pipeline._call_raster_2k_rest(
                api_key=api_key,
                model_name="gemini-nano-banana-3",
                prompt_text=prompt,
                image_paths=None,
                aspect_ratio="1:1",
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


# ---------------------------------------------------------------------------
# Adaptive Semantic Tagging & Extraction for Any Court Mannequin (J / Q / K)
# ---------------------------------------------------------------------------

def detect_mannequin_rois(col_map: np.ndarray) -> dict:
    """
    Auto-detects face, eye, lip, hair, and gripping-hand ROIs on a 720x504
    top-half quantized court mannequin so semantic tagging works cleanly on
    Queen, King, and Jack without hand-tuning fragile constants.
    """
    h, w = col_map.shape
    yy, xx = np.ogrid[:h, :w]

    # Face ivory cluster in upper-right head zone (x: 340..570, y: 80..310)
    head_zone = (xx >= 340) & (xx <= 575) & (yy >= 80) & (yy <= 315)
    face_iv = head_zone & (col_map == 1)
    ys, xs = np.where(face_iv)
    if len(xs) > 50:
        fx0, fx1 = int(xs.min()) - 28, int(xs.max()) + 34
        fy0, fy1 = int(ys.min()) - 14, int(ys.max()) + 20
    else:
        fx0, fx1, fy0, fy1 = 368, 538, 108, 296

    # Eye band: dark (3) components in middle-upper face
    eye_y0 = fy0 + int((fy1 - fy0) * 0.28)
    eye_y1 = fy0 + int((fy1 - fy0) * 0.50)
    eye_x0 = fx0 + int((fx1 - fx0) * 0.24)
    eye_x1 = fx1 - int((fx1 - fx0) * 0.08)

    # Lips: crimson/burgundy (9, 10) OR masculine bronze (7) inside lower face
    lip_zone = (xx >= fx0 + 35) & (xx <= fx1 - 5) & (yy >= fy0 + int((fy1 - fy0) * 0.62)) & (yy <= fy0 + int((fy1 - fy0) * 0.88))
    lip_px = lip_zone & np.isin(col_map, [9, 10])
    lys, lxs = np.where(lip_px)
    if len(lxs) > 10:
        lip_box = (int(lxs.min()) - 10, int(lys.min()) - 8, int(lxs.max()) + 10, int(lys.max()) + 8)
    else:
        lip_box = (fx0 + 45, fy0 + int((fy1 - fy0) * 0.62), fx1 - 12, fy0 + int((fy1 - fy0) * 0.86))

    # Hand ivory cluster in torso left-center (x: 190..375, y: 345..485)
    hand_zone = (xx >= 190) & (xx <= 375) & (yy >= 345) & (yy <= 485)
    hand_iv = hand_zone & (col_map == 1)
    hys, hxs = np.where(hand_iv)
    if len(hxs) > 40:
        hx0, hx1 = int(hxs.min()) - 45, int(hxs.max()) + 12
        hy0, hy1 = int(hys.min()) - 12, int(hys.max()) + 14
        grip_x = (hxs.min() + hxs.max()) * 0.5 / 2.0  # card coords (360px)
        grip_y = (hys.min() + hys.max()) * 0.5 / 2.0
    else:
        hx0, hx1, hy0, hy1 = 224, 326, 384, 466
        grip_x, grip_y = 146.0, 212.0

    return {
        "face_neck": (fx0, fy0, fx1, fy1),
        "inner_face": (fx0 + 25, fy0 + 10, fx1 - 12, fy1 - 18),
        "eye_band": (eye_x0, eye_y0, eye_x1, eye_y1),
        "lip_box": lip_box,
        "hair_box": (max(290, fx0 - 70), max(75, fy0 - 25), min(585, fx1 + 20), min(325, fy1 + 20)),
        "hand_box": (hx0, hy0, hx1, hy1),
        "fist_box": (max(hx0 + 25, int(grip_x * 2) - 30), hy0, hx1, hy1),
        "grip_card_xy": (float(grip_x), float(grip_y)),
    }


def promote_semantic_adaptive(
    col_map: np.ndarray,
    rois: dict,
    is_face_overlay: bool = False,
    is_beard_overlay: bool = False,
    smooth_queen_lower_face: bool = False,
) -> np.ndarray:
    h, w = col_map.shape
    out = col_map.copy()
    yy, xx = np.ogrid[:h, :w]

    if is_beard_overlay:
        # Map all beard tones (5, 4, 3) to HAIR_HIGHLIGHT (14), HAIR_MID (15), HAIR_SHADOW (16),
        # AND promote any lip pixels inside the beard opening (9, 10) to LIP_LIGHT (17), LIP_DARK (18)
        # so Kings/Jacks NEVER get stuck with bright crimson accent-red lips!
        out[col_map == 5] = 14
        out[col_map == 4] = 15
        out[col_map == 3] = 16
        out[col_map == 9] = 17
        out[col_map == 10] = 18
        return out

    parch = (col_map == 0)
    lbl_p, _ = ndimage.label(parch)
    border_labels = (
        set(np.unique(lbl_p[0, :]))
        | set(np.unique(lbl_p[-1, :]))
        | set(np.unique(lbl_p[:, 0]))
        | set(np.unique(lbl_p[:, -1]))
    )
    for sx, sy in [(180, 110), (585, 110), (140, 260), (580, 260)]:
        if parch[sy, sx]:
            border_labels.add(int(lbl_p[sy, sx]))
    ext_parch = np.isin(lbl_p, list(border_labels))
    int_parch = parch & ~ext_parch

    fx0, fy0, fx1, fy1 = rois["face_neck"]
    # Scanline-interior face mask: for every row inside face_neck, any parchment pixel
    # strictly between the leftmost and rightmost non-parchment head pixels is interior SKIN_MID!
    for row_y in range(max(0, fy0), min(h, fy1 + 1)):
        nz = np.where((col_map[row_y, max(0, fx0 - 60) : min(w, fx1 + 10)] != 0))[0]
        if len(nz) >= 2:
            xl = max(0, fx0 - 60) + int(nz[0])
            xr = max(0, fx0 - 60) + int(nz[-1])
            int_parch[row_y, xl : xr + 1] |= parch[row_y, xl : xr + 1]
    ifx0, ify0, ifx1, ify1 = rois["inner_face"]
    ex0, ey0, ex1, ey1 = rois["eye_band"]
    lx0, ly0, lx1, ly1 = rois["lip_box"]
    hrx0, hry0, hrx1, hry1 = rois["hair_box"]
    hx0, hy0, hx1, hy1 = rois["hand_box"]

    face_neck_roi = (xx >= fx0) & (xx <= fx1) & (yy >= fy0) & (yy <= fy1)
    inner_face_roi = (xx >= ifx0) & (xx <= ifx1) & (yy >= ify0) & (yy <= ify1)
    hand_roi = (xx >= hx0) & (xx <= hx1) & (yy >= hy0) & (yy <= hy1)
    lip_roi = (xx >= lx0) & (xx <= lx1) & (yy >= ly0) & (yy <= ly1)

    # Protect ONLY eye sclera directly adjacent (<= 3px) to dark eye components inside eye_band
    eye_band_mask = (xx >= ex0) & (xx <= ex1) & (yy >= ey0) & (yy <= ey1)
    # Exclude eyebrows (upper 30% of eye_band) so brows follow HAIR_SHADOW (16)!
    brow_split_y = ey0 + int((ey1 - ey0) * 0.34)
    eye_only_mask = eye_band_mask & (yy >= brow_split_y)
    dark_eyes = eye_only_mask & (col_map == 3)
    eye_sclera_zone = eye_only_mask & ndimage.binary_dilation(dark_eyes, iterations=3)

    hair_roi = (xx >= hrx0) & (xx <= hrx1) & (yy >= hry0) & (yy <= hry1) & ~eye_only_mask

    skin_roi = face_neck_roi if is_face_overlay else (face_neck_roi | hand_roi)
    skin_non_eye = skin_roi & ~eye_sclera_zone
    out[skin_non_eye & (col_map == 1)] = 11
    if is_face_overlay:
        out[skin_non_eye & (col_map == 0)] = 12
    else:
        out[skin_non_eye & int_parch] = 12
    out[skin_non_eye & (col_map == 2)] = 13
    out[inner_face_roi & ~eye_sclera_zone & (col_map == 6)] = 13

    out[eye_sclera_zone & (col_map == 0 if is_face_overlay else int_parch)] = 12
    out[eye_sclera_zone & (col_map == 2)] = 13

    out[lip_roi & (col_map == 9)] = 17
    out[lip_roi & (col_map == 10)] = 18
    # On masculine faces (Jack/King), lips are drawn in warm bronze/gold (7 / 6) inside lip_roi -> promote to LIP_DARK/LIP_LIGHT!
    out[lip_roi & (col_map == 7)] = 18
    out[lip_roi & (col_map == 6)] = 17

    if not is_face_overlay:
        out[hair_roi & (col_map == 5)] = 14
        out[hair_roi & (col_map == 4)] = 15
        out[hair_roi & (col_map == 3)] = 16
    else:
        brow_roi = eye_band_mask & (yy < brow_split_y)
        out[brow_roi & (col_map == 3)] = 16

    if smooth_queen_lower_face:
        # Silhouette-preserving Queen lower-face smoothing:
        # 1. Keep crisp nose bridge & tip underside shadow (y: 175..234), then brighten the
        #    philtrum (y: 235..251) to SKIN_HIGHLIGHT (11) so nose & upper lip separate cleanly.
        nose_keep = (xx >= 450) & (xx <= 486) & (yy >= 175) & (yy <= 234)
        philtrum = (xx >= 452) & (xx <= 488) & (yy >= 235) & (yy <= 251)
        out[philtrum & np.isin(out, [12, 13])] = 11

        # 2. Single unbroken diagonal jawline on her right cheek (viewer-left), sloping
        #    straight from chin base (454, 283) up-left to her ear (394, 224) — zero horizontal step!
        diag_jaw_x = 454.0 - (283.0 - yy) * 1.02
        above_jaw = (xx >= diag_jaw_x) & (xx <= 462) & (yy >= 198) & (yy <= 284) & ~nose_keep
        below_jaw_neck = (xx < diag_jaw_x) & (xx >= 376) & (yy >= 198) & (yy <= 284)
        out[above_jaw & (out == 13)] = 11
        out[above_jaw & (out == 12)] = 11
        out[below_jaw_neck & np.isin(out, [11, 12])] = 13

        # 3. Clean under-lip chin all the way to chin base (y=284)
        under_lip = (xx >= 450) & (xx <= 496) & (yy >= 256) & (yy <= 284)
        out[under_lip & np.isin(out, [12, 13])] = 11

        # 4. Clean scattered darker polygons on viewer-right cheek (strictly right of nose, x >= 485)
        right_cheek = (xx >= 485) & (xx <= 522) & (yy >= 194) & (yy <= 268) & ~nose_keep
        out[right_cheek & np.isin(out, [13, 6, 7])] = 12
        # Close tiny 3px parchment notch at right cheek hairline (501..508, 249..253)
        out[(xx >= 501) & (xx <= 508) & (yy >= 249) & (yy <= 253) & (out == 0)] = 12

    return out


def vectorize_mannequin_semantic(
    base_png: Path,
    clear_spade_box: bool = False,
    smooth_queen_lower_face: bool = False,
    rdp_eps: float = 1.65,
    work_w: int = 720,
) -> Tuple[SymMesh, SymMesh, dict]:
    work_h_full = int(round(work_w * (CARD_H / CARD_W)))  # 1008
    half_h = work_h_full // 2  # 504
    im = Image.open(base_png).convert("RGB").resize((work_w, work_h_full), Image.Resampling.LANCZOS).crop((0, 0, work_w, half_h))
    arr = np.asarray(im).copy()
    parch_rgb = hex_to_rgb("#f3ead6")

    # Clear top-left corner index box (rank + corner pip)
    arr[0 : int(half_h * 0.68), 0 : int(work_w * 0.145)] = parch_rgb
    # If converting base_queen_hands_in.png to suit-agnostic, erase the baked Spade emblem inside the frame!
    if clear_spade_box:
        arr[108:300, 118:272] = parch_rgb

    reg_id, reg_col = quantize_and_despeckle(
        arr,
        LOWPOLY_STEAMPUNK_PALETTE,
        min_area_px=12,
        sliver_max_area=85,
        sliver_max_thickness=1.35,
        protected_colors=(3, 7, 9),
        protected_min_area_px=5,
        bilateral_d=3,
    )
    col_map = reg_col[reg_id]
    rois = detect_mannequin_rois(col_map)
    sem_map = promote_semantic_adaptive(
        col_map,
        rois,
        is_face_overlay=False,
        smooth_queen_lower_face=smooth_queen_lower_face,
    )

    reg_id_s, reg_col_s = _relabel_map(sem_map)
    regions = extract_topological_polygons(reg_id_s, reg_col_s, rdp_eps=rdp_eps)
    base_sym = _regions_to_sym(regions, skip_colors={0}, work_w=work_w, half_h=half_h)

    # Extract REAL hand-front gripping fingers overlay
    yy, xx = np.ogrid[:half_h, :work_w]
    fx0, fy0, fx1, fy1 = rois["fist_box"]
    fist_roi = (xx >= fx0) & (xx <= fx1) & (yy >= fy0) & (yy <= fy1)
    hand_sem = np.full_like(sem_map, 255)
    is_fist_skin = fist_roi & np.isin(sem_map, [11, 12, 13])
    hand_sem[is_fist_skin] = sem_map[is_fist_skin]
    reg_id_h, reg_col_h = _relabel_map(hand_sem)
    hand_regions = extract_topological_polygons(reg_id_h, reg_col_h, rdp_eps=1.25)
    hand_sym = _regions_to_sym(hand_regions, skip_colors={255}, work_w=work_w, half_h=half_h)

    return base_sym, hand_sym, rois


def extract_part_semantic(
    base_png: Path,
    part_png: Path,
    roi_norm: Tuple[float, float, float, float],
    rois: dict,
    exclude_rois_norm: Optional[List[Tuple[float, float, float, float]]] = None,
    is_face: bool = False,
    is_beard: bool = False,
    smooth_queen_lower_face: bool = False,
    oklab_thresh: float = 0.075,
    min_comp_px: int = 35,
    rdp_eps: float = 1.50,
    work_w: int = 720,
) -> SymMesh:
    work_h_full = int(round(work_w * (CARD_H / CARD_W)))
    half_h = work_h_full // 2

    base_im = Image.open(base_png).convert("RGB").resize((work_w, work_h_full), Image.Resampling.LANCZOS).crop((0, 0, work_w, half_h))
    part_im = Image.open(part_png).convert("RGB").resize((work_w, work_h_full), Image.Resampling.LANCZOS).crop((0, 0, work_w, half_h))

    base_arr = np.asarray(base_im)
    part_arr = np.asarray(part_im)

    base_lab = rgb_to_oklab(base_arr.astype(np.float32) / 255.0)
    part_lab = rgb_to_oklab(part_arr.astype(np.float32) / 255.0)
    de_oklab = np.sqrt(np.sum((part_lab - base_lab) ** 2, axis=-1))

    pal_rgb = np.array([hex_to_rgb(h) for h in LOWPOLY_STEAMPUNK_PALETTE], dtype=np.float32) / 255.0
    pal_lab = rgb_to_oklab(pal_rgb)
    base_q = np.argmin(np.sum((base_lab[:, :, None, :] - pal_lab[None, None, :, :]) ** 2, axis=-1), axis=-1)
    part_q = np.argmin(np.sum((part_lab[:, :, None, :] - pal_lab[None, None, :, :]) ** 2, axis=-1), axis=-1)

    rx0, ry0, rx1, ry1 = roi_norm
    roi_mask = np.zeros((half_h, work_w), dtype=bool)
    roi_mask[int(half_h * ry0) : int(half_h * ry1), int(work_w * rx0) : int(work_w * rx1)] = True
    if exclude_rois_norm:
        for ex0, ey0, ex1, ey1 in exclude_rois_norm:
            roi_mask[int(half_h * ey0) : int(half_h * ey1), int(work_w * ex0) : int(work_w * ex1)] = False

    if is_face:
        # Restrict face extraction strictly to the detected face_neck box so it never grabs frame background
        fx0, fy0, fx1, fy1 = rois["face_neck"]
        face_box = np.zeros((half_h, work_w), dtype=bool)
        face_box[max(0, fy0) : min(half_h, fy1), max(0, fx0) : min(work_w, fx1)] = True
        roi_mask = roi_mask & face_box

        parch = (part_q == 0)
        lbl_p, _ = ndimage.label(parch)
        b_lbls = set(np.unique(lbl_p[0, :])) | set(np.unique(lbl_p[-1, :])) | set(np.unique(lbl_p[:, 0])) | set(np.unique(lbl_p[:, -1]))
        for sx, sy in [(180, 110), (585, 110), (140, 260), (580, 260)]:
            if parch[sy, sx]:
                b_lbls.add(int(lbl_p[sy, sx]))
        ext_parch = np.isin(lbl_p, list(b_lbls))
        fg = roi_mask & ~ext_parch & np.isin(part_q, [0, 1, 2, 3, 6, 7, 9, 10])
        dark_hair = (part_q == 3) & roi_mask
        lbl_d, _ = ndimage.label(dark_hair)
        if lbl_d.max() > 0:
            areas_d = np.bincount(lbl_d.ravel())
            big_hair = (areas_d >= 450)[lbl_d] & (lbl_d > 0)
            fg &= ~big_hair
        lbl_f, n_f = ndimage.label(fg)
        if n_f > 0:
            areas_f = np.bincount(lbl_f.ravel())
            areas_f[0] = 0
            fg = (lbl_f == int(np.argmax(areas_f)))
        fg = ndimage.binary_fill_holes(fg)
    else:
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
        CHROMA_PALETTE.index("#9e6b27"),  # Protect thin masculine bronze lips from sliver culling!
    )
    reg_id, reg_col = quantize_and_despeckle(
        masked,
        CHROMA_PALETTE,
        min_area_px=34 if is_face else (10 if is_beard else 12),
        sliver_max_area=110 if is_face else 70,
        sliver_max_thickness=1.55 if is_face else 1.25,
        protected_colors=prot_indices,
        protected_min_area_px=4,
        bilateral_d=0,
    )
    chroma_idx = len(LOWPOLY_STEAMPUNK_PALETTE)
    col_map = reg_col[reg_id]

    if is_face or is_beard:
        non_chroma = (col_map != chroma_idx)
        tmp = np.where(non_chroma, col_map, 0)
        promoted = promote_semantic_adaptive(
            tmp,
            rois,
            is_face_overlay=is_face,
            is_beard_overlay=is_beard,
            smooth_queen_lower_face=smooth_queen_lower_face,
        )
        sem_map = np.where(non_chroma, promoted, 255)
        reg_id_s, reg_col_s = _relabel_map(sem_map)
        regions = extract_topological_polygons(reg_id_s, reg_col_s, rdp_eps=rdp_eps)
        return _regions_to_sym(regions, skip_colors={255}, work_w=work_w, half_h=half_h)
    else:
        regions = extract_topological_polygons(reg_id, reg_col, rdp_eps=rdp_eps)
        return _regions_to_sym(regions, skip_colors={chroma_idx}, work_w=work_w, half_h=half_h)


def build_double_spot_frame_symbol(pal_idx: Dict[str, int]) -> SymMesh:
    """Alternate seeded spot-card frame: chamfered double brass/bronze border."""
    sym = SymMesh()
    c_gold = pal_idx["#d8a84e"]
    c_bronze = pal_idx["#9e6b27"]
    # Outer thin border
    x0, y0, x1, y1 = 52.0, 44.0, CARD_W - 52.0, CARD_H - 44.0
    t = 4.0
    _add_poly_to_sym(sym, [[(x0, y0), (x1, y0), (x1, y0 + t), (x0, y0 + t)]], c_gold)
    _add_poly_to_sym(sym, [[(x0, y1 - t), (x1, y1 - t), (x1, y1), (x0, y1)]], c_gold)
    _add_poly_to_sym(sym, [[(x0, y0), (x0 + t, y0), (x0 + t, y1), (x0, y1)]], c_gold)
    _add_poly_to_sym(sym, [[(x1 - t, y0), (x1, y0), (x1, y1), (x1 - t, y1)]], c_gold)
    # Inner accent hairline + corner diamonds
    ix0, iy0, ix1, iy1 = x0 + 8.0, y0 + 8.0, x1 - 8.0, y1 - 8.0
    it = 2.2
    _add_poly_to_sym(sym, [[(ix0, iy0), (ix1, iy0), (ix1, iy0 + it), (ix0, iy0 + it)]], c_bronze)
    _add_poly_to_sym(sym, [[(ix0, iy1 - it), (ix1, iy1 - it), (ix1, iy1), (ix0, iy1)]], c_bronze)
    _add_poly_to_sym(sym, [[(ix0, iy0), (ix0 + it, iy0), (ix0 + it, iy1), (ix0, iy1)]], c_bronze)
    _add_poly_to_sym(sym, [[(ix1 - it, iy0), (ix1, iy0), (ix1, iy1), (ix1 - it, iy1)]], c_bronze)
    for cx, cy in [(x0 + 4, y0 + 4), (x1 - 4, y0 + 4), (x0 + 4, y1 - 4), (x1 - 4, y1 - 4)]:
        _add_poly_to_sym(sym, [[(cx, cy - 8), (cx + 8, cy), (cx, cy + 8), (cx - 8, cy)]], c_gold)
    return sym


# ---------------------------------------------------------------------------
# EatScript Generator for decks/steampunk_modular.eats
# ---------------------------------------------------------------------------

def generate_eats_script(b64_lib: str, sym_ids: Dict[str, int], grips: Dict[str, Tuple[float, float]]) -> str:
    # Build deterministic constant declarations for all symbol IDs
    const_lines = "\n".join(f"SYM_{k.upper()} = {v}" for k, v in sorted(sym_ids.items()))
    qx, qy = grips["queen"]
    kx, ky = grips["king"]
    jx, jy = grips["jack"]

    # Serialize realistic skin, hair, lip ramps for EatScript
    skin_list = ",\n    ".join(f'["{a}", "{b}", "{c}"]' for a, b, c in SKIN_RAMPS_SMOOTH.values())
    hair_list = ",\n    ".join(f'["{a}", "{b}", "{c}"]' for a, b, c in HAIR_RAMPS.values())
    hair_jack_list = ",\n    ".join(f'["{a}", "{b}", "{c}"]' for k in HAIR_RAMPS_JACK_KEYS for a, b, c in [HAIR_RAMPS[k]])
    lip_list = ",\n    ".join(f'["{a}", "{b}"]' for a, b in LIP_RAMPS.values())
    lip_masc_list = ",\n    ".join(f'["{a}", "{b}"]' for a, b in LIP_RAMPS_MASC_BY_SKIN)

    return f'''# SolEngine Seeded Modular Deck — Victorian Steampunk (Modular EMSH v3)
# Ultra-compact zero-Bezier modular low-poly deck with per-seed structural,
# facial, garment, headgear, eyewear, beard, held-prop, and semantic
# skin/hair/lip diversity assembled dynamically in C++ via sol.set_emsh_deck.

sol.define_deck({{
    id: "steampunk_modular",
    name: "Victorian Steampunk (Modular)",
    author: "SolEngine / Nano Banana 3 + PyTopo",
    description: "Seed-randomized modular low-poly Victorian Steampunk deck with diverse faces, garments, headgear, eyewear, props, and realistic skin/hair/lip tones.",
    seeded: true,
    version: 1
}})

symbol_blob = """{b64_lib}"""

# Symbol IDs inside EMSH v3 symbol library
{const_lines}

# Realistic semantic diversity ramps (0 KB geometry — pure palette slot overrides)
SKIN_RAMPS = [
    {skin_list}
]

HAIR_RAMPS = [
    {hair_list}
]

HAIR_RAMPS_JACK = [
    {hair_jack_list}
]

LIP_RAMPS_QUEEN = [
    {lip_list}
]

# Skin-matched subtle natural masculine lip tones (indexed by skin tone 0..5)
LIP_RAMPS_MASC = [
    {lip_masc_list}
]

# Deterministic top-level EatScript PRNG helper
def pick(s, salt, n):
    v = math.floor(abs(sin(s * 12.9898 + salt * 78.233)) * 43758.5453)
    return v % n

def make_court_pal(sk, hr, lp, is_red, suit_accent_mode):
    g_dark = "#1f3b4d"
    g_acc = "#3a6073"
    if is_red and suit_accent_mode == 1:
        g_dark = "#3b1d2e"
        g_acc = "#61364d"
    return [
        "", "", "", "", g_dark, g_acc, "", "", "", "", "",
        sk[0], sk[1], sk[2],
        hr[0], hr[1], hr[2],
        lp[0], lp[1]
    ]

def make_court_cell(pal, base_sym, face_sym, outfit_sym, hg_sym, ew_sym, beard_sym, prop_sym, hand_sym, suit_pip, rk_sym, rk_col, cpip_sym, hx, hy, psc, prot):
    return {{
        palette: pal,
        instances: [
            [SYM_PLATE, 0, 0, 1, 1, 0, 0, 255],
            # Top half
            [base_sym, 0, 0, 1, 1, 0, 0, 255],
            [face_sym, 0, 0, 1, 1, 0, 0, 255],
            [outfit_sym, 0, 0, 1, 1, 0, 0, 255],
            [beard_sym, 0, 0, 1, 1, 0, 0, 255],
            [hg_sym, 0, 0, 1, 1, 0, 0, 255],
            [ew_sym, 0, 0, 1, 1, 0, 0, 255],
            [prop_sym, hx, hy, psc, psc, prot, 0, 255],
            [hand_sym, 0, 0, 1, 1, 0, 0, 255],
            [suit_pip, 96, 106, 1.75, 1.75, 0, 0, 255],
            # Bottom half (180-deg mirrored around 180, 252)
            [base_sym, 360, 504, 1, 1, 0, 4, 255],
            [face_sym, 360, 504, 1, 1, 0, 4, 255],
            [outfit_sym, 360, 504, 1, 1, 0, 4, 255],
            [beard_sym, 360, 504, 1, 1, 0, 4, 255],
            [hg_sym, 360, 504, 1, 1, 0, 4, 255],
            [ew_sym, 360, 504, 1, 1, 0, 4, 255],
            [prop_sym, 360 - hx, 504 - hy, psc, psc, prot, 4, 255],
            [hand_sym, 360, 504, 1, 1, 0, 4, 255],
            [suit_pip, 360 - 96, 504 - 106, 1.75, 1.75, 0, 4, 255],
            # Uniform corner indices
            [rk_sym, 26, 44, 1.24, 1.38, 0, 0, rk_col],
            [cpip_sym, 26, 92, 1.26, 1.26, 0, 0, 255],
            [rk_sym, 334, 460, 1.24, 1.38, 0, 4, rk_col],
            [cpip_sym, 334, 412, 1.26, 1.26, 0, 4, 255]
        ]
    }}

def make_ace_cell(ace_sym, rk_col, cpip_sym):
    return [
        [SYM_PLATE, 0, 0, 1, 1, 0, 0, 255],
        [ace_sym, 0, 0, 1, 1, 0, 0, 255],
        [SYM_RANK_A, 26, 44, 1.24, 1.38, 0, 0, rk_col],
        [cpip_sym, 26, 92, 1.26, 1.26, 0, 0, 255],
        [SYM_RANK_A, 334, 460, 1.24, 1.38, 0, 4, rk_col],
        [cpip_sym, 334, 412, 1.26, 1.26, 0, 4, 255]
    ]

def make_spot_cell(frame_sym, fpip, cpip, rk_sym, rk_col, rk_sx, pip_sc, p0, p1, p2, p3, p4, p5, p6, p7, p8, p9):
    return [
        [SYM_PLATE, 0, 0, 1, 1, 0, 0, 255],
        [frame_sym, 0, 0, 1, 1, 0, 0, 255],
        p0, p1, p2, p3, p4, p5, p6, p7, p8, p9,
        [rk_sym, 26, 44, rk_sx, 1.38, 0, 0, rk_col],
        [cpip, 26, 92, 1.26, 1.26, 0, 0, 255],
        [rk_sym, 334, 460, rk_sx, 1.38, 0, 4, rk_col],
        [cpip, 334, 412, 1.26, 1.26, 0, 4, 255]
    ]

def build_queen(s, salt, suit_pip, cpip, rk_col, is_red):
    q_faces = [-1, SYM_QUEEN_FACE_GRACE, SYM_QUEEN_FACE_SERENE, SYM_QUEEN_FACE_RADIANT]
    q_outfits = [-1, SYM_OUTFIT_ADMIRAL, SYM_OUTFIT_CORSET]
    q_hgs = [SYM_CROWN_BRASS, SYM_HAT_TOPHAT]
    q_props = [SYM_PROP_SCEPTER, SYM_PROP_ROSE, SYM_PROP_KEYSTAFF, SYM_PROP_ASTROLABE]
    fc = q_faces[pick(s, salt + 1, 4)]
    outf = q_outfits[pick(s, salt + 2, 3)]
    hg_i = pick(s, salt + 3, 2)
    hg = q_hgs[hg_i]
    # Compatibility: forehead goggles only with top hat, never crown
    if hg_i == 0:
        ew_pool = [-1, SYM_EYE_SPECTACLES, SYM_EYE_MONOCLE]
        ew = ew_pool[pick(s, salt + 4, 3)]
    else:
        ew_pool = [-1, SYM_EYE_GOGGLES, SYM_EYE_SPECTACLES, SYM_EYE_MONOCLE]
        ew = ew_pool[pick(s, salt + 4, 4)]
    pr = q_props[pick(s, salt + 5, 4)]
    sk = SKIN_RAMPS[pick(s, salt + 6, 6)]
    hr = HAIR_RAMPS[pick(s, salt + 7, 8)]
    lp = LIP_RAMPS_QUEEN[pick(s, salt + 8, 6)]
    pal = make_court_pal(sk, hr, lp, is_red, pick(s, salt + 9, 2))
    prot = -14.0 + pick(s, salt + 10, 5) * 1.5
    return make_court_cell(pal, SYM_BASE_QUEEN, fc, outf, hg, ew, -1, pr, SYM_HAND_QUEEN, suit_pip, SYM_RANK_Q, rk_col, cpip, {qx:.1f}, {qy:.1f}, 0.96, prot)

def build_king(s, salt, suit_pip, cpip, rk_col, is_red):
    k_faces = [-1, SYM_KING_FACE_NOBLE, SYM_KING_FACE_WEATHERED]
    k_outfits = [-1, SYM_KING_OUTFIT_GREATCOAT, SYM_KING_OUTFIT_CUIRASS]
    k_hgs = [SYM_KING_CROWN_CLOCKWORK, SYM_KING_HAT_BOWLER]
    k_beards = [-1, SYM_KING_BEARD_ROYAL, SYM_KING_BEARD_IMPERIAL]
    k_props = [SYM_PROP_SWORD, SYM_PROP_SCEPTER, SYM_PROP_ASTROLABE, SYM_PROP_KEYSTAFF]
    fc = k_faces[pick(s, salt + 1, 3)]
    outf = k_outfits[pick(s, salt + 2, 3)]
    hg_i = pick(s, salt + 3, 2)
    hg = k_hgs[hg_i]
    if hg_i == 0:
        ew_pool = [-1, SYM_KING_EYE_MONOCLE]
        ew = ew_pool[pick(s, salt + 4, 2)]
    else:
        ew_pool = [-1, SYM_KING_EYE_GOGGLES, SYM_KING_EYE_MONOCLE]
        ew = ew_pool[pick(s, salt + 4, 3)]
    bd = k_beards[pick(s, salt + 5, 3)]
    pr = k_props[pick(s, salt + 6, 4)]
    sk_i = pick(s, salt + 7, 6)
    sk = SKIN_RAMPS[sk_i]
    hr = HAIR_RAMPS[pick(s, salt + 8, 8)]
    lp = LIP_RAMPS_MASC[sk_i]
    pal = make_court_pal(sk, hr, lp, is_red, pick(s, salt + 10, 2))
    prot = -14.0 + pick(s, salt + 11, 5) * 1.5
    return make_court_cell(pal, SYM_BASE_KING, fc, outf, hg, ew, bd, pr, SYM_HAND_KING, suit_pip, SYM_RANK_K, rk_col, cpip, {kx:.1f}, {ky:.1f}, 0.96, prot)

def build_jack(s, salt, suit_pip, cpip, rk_col, is_red):
    j_faces = [-1, SYM_JACK_FACE_DASHING, SYM_JACK_FACE_KEEN]
    j_outfits = [-1, SYM_JACK_OUTFIT_AVIATOR, SYM_JACK_OUTFIT_VEST]
    j_hgs = [-1, SYM_JACK_HAT_CAP, SYM_JACK_HAT_TRICORN]
    j_beards = [-1, SYM_JACK_MUSTACHE]
    j_props = [SYM_PROP_SWORD, SYM_PROP_KEYSTAFF, SYM_PROP_ASTROLABE, SYM_PROP_ROSE]
    fc = j_faces[pick(s, salt + 1, 3)]
    outf = j_outfits[pick(s, salt + 2, 3)]
    hg = j_hgs[pick(s, salt + 3, 3)]
    ew_pool = [-1, SYM_JACK_EYE_GOGGLES, SYM_JACK_EYE_SPECTACLES]
    ew = ew_pool[pick(s, salt + 4, 3)]
    bd = j_beards[pick(s, salt + 5, 2)]
    pr = j_props[pick(s, salt + 6, 4)]
    sk_i = pick(s, salt + 7, 6)
    sk = SKIN_RAMPS[sk_i]
    hr = HAIR_RAMPS_JACK[pick(s, salt + 8, 5)]
    lp = LIP_RAMPS_MASC[sk_i]
    pal = make_court_pal(sk, hr, lp, is_red, pick(s, salt + 10, 2))
    prot = -14.0 + pick(s, salt + 11, 5) * 1.5
    return make_court_cell(pal, SYM_BASE_JACK, fc, outf, hg, ew, bd, pr, SYM_HAND_JACK, suit_pip, SYM_RANK_J, rk_col, cpip, {jx:.1f}, {jy:.1f}, 0.96, prot)

# Build spot cards helper for a suit
def build_suit_cells(s, suit_idx, ace_sym, fpip, cpip, rk_col, is_red, frame_sym):
    NO = [-1]
    sc6 = 1.32
    sc7 = 1.15
    c1 = make_ace_cell(ace_sym, rk_col, cpip)
    c2 = make_spot_cell(frame_sym, fpip, cpip, SYM_RANK_2, rk_col, 1.24, sc6,
        [fpip, 180, 122, sc6, sc6, 0, 0, 255], [fpip, 180, 382, sc6, sc6, 0, 4, 255],
        NO, NO, NO, NO, NO, NO, NO, NO)
    c3 = make_spot_cell(frame_sym, fpip, cpip, SYM_RANK_3, rk_col, 1.24, sc6,
        [fpip, 180, 114, sc6, sc6, 0, 0, 255], [fpip, 180, 252, sc6, sc6, 0, 0, 255],
        [fpip, 180, 390, sc6, sc6, 0, 4, 255], NO, NO, NO, NO, NO, NO, NO)
    c4 = make_spot_cell(frame_sym, fpip, cpip, SYM_RANK_4, rk_col, 1.24, sc6,
        [fpip, 124, 122, sc6, sc6, 0, 0, 255], [fpip, 236, 122, sc6, sc6, 0, 0, 255],
        [fpip, 124, 382, sc6, sc6, 0, 4, 255], [fpip, 236, 382, sc6, sc6, 0, 4, 255],
        NO, NO, NO, NO, NO, NO)
    c5 = make_spot_cell(frame_sym, fpip, cpip, SYM_RANK_5, rk_col, 1.24, sc6,
        [fpip, 124, 122, sc6, sc6, 0, 0, 255], [fpip, 236, 122, sc6, sc6, 0, 0, 255],
        [fpip, 180, 252, sc6, sc6, 0, 0, 255], [fpip, 124, 382, sc6, sc6, 0, 4, 255],
        [fpip, 236, 382, sc6, sc6, 0, 4, 255], NO, NO, NO, NO, NO)
    c6 = make_spot_cell(frame_sym, fpip, cpip, SYM_RANK_6, rk_col, 1.24, sc6,
        [fpip, 124, 122, sc6, sc6, 0, 0, 255], [fpip, 236, 122, sc6, sc6, 0, 0, 255],
        [fpip, 124, 252, sc6, sc6, 0, 0, 255], [fpip, 236, 252, sc6, sc6, 0, 0, 255],
        [fpip, 124, 382, sc6, sc6, 0, 4, 255], [fpip, 236, 382, sc6, sc6, 0, 4, 255],
        NO, NO, NO, NO)
    c7 = make_spot_cell(frame_sym, fpip, cpip, SYM_RANK_7, rk_col, 1.24, sc7,
        [fpip, 124, 116, sc7, sc7, 0, 0, 255], [fpip, 236, 116, sc7, sc7, 0, 0, 255],
        [fpip, 180, 184, sc7, sc7, 0, 0, 255], [fpip, 124, 252, sc7, sc7, 0, 0, 255],
        [fpip, 236, 252, sc7, sc7, 0, 0, 255], [fpip, 124, 388, sc7, sc7, 0, 4, 255],
        [fpip, 236, 388, sc7, sc7, 0, 4, 255], NO, NO, NO)
    c8 = make_spot_cell(frame_sym, fpip, cpip, SYM_RANK_8, rk_col, 1.24, sc7,
        [fpip, 124, 116, sc7, sc7, 0, 0, 255], [fpip, 236, 116, sc7, sc7, 0, 0, 255],
        [fpip, 180, 184, sc7, sc7, 0, 0, 255], [fpip, 124, 252, sc7, sc7, 0, 0, 255],
        [fpip, 236, 252, sc7, sc7, 0, 0, 255], [fpip, 180, 320, sc7, sc7, 0, 4, 255],
        [fpip, 124, 388, sc7, sc7, 0, 4, 255], [fpip, 236, 388, sc7, sc7, 0, 4, 255], NO, NO)
    c9 = make_spot_cell(frame_sym, fpip, cpip, SYM_RANK_9, rk_col, 1.24, sc7,
        [fpip, 124, 110, sc7, sc7, 0, 0, 255], [fpip, 236, 110, sc7, sc7, 0, 0, 255],
        [fpip, 124, 204, sc7, sc7, 0, 0, 255], [fpip, 236, 204, sc7, sc7, 0, 0, 255],
        [fpip, 180, 252, sc7, sc7, 0, 0, 255], [fpip, 124, 300, sc7, sc7, 0, 4, 255],
        [fpip, 236, 300, sc7, sc7, 0, 4, 255], [fpip, 124, 394, sc7, sc7, 0, 4, 255],
        [fpip, 236, 394, sc7, sc7, 0, 4, 255], NO)
    c10 = make_spot_cell(frame_sym, fpip, cpip, SYM_RANK_10, rk_col, 1.04, sc7,
        [fpip, 124, 110, sc7, sc7, 0, 0, 255], [fpip, 236, 110, sc7, sc7, 0, 0, 255],
        [fpip, 180, 158, sc7, sc7, 0, 0, 255], [fpip, 124, 204, sc7, sc7, 0, 0, 255],
        [fpip, 236, 204, sc7, sc7, 0, 0, 255], [fpip, 124, 300, sc7, sc7, 0, 4, 255],
        [fpip, 236, 300, sc7, sc7, 0, 4, 255], [fpip, 180, 346, sc7, sc7, 0, 4, 255],
        [fpip, 124, 394, sc7, sc7, 0, 4, 255], [fpip, 236, 394, sc7, sc7, 0, 4, 255])
    cJ = build_jack(s, suit_idx * 100 + 11, fpip, cpip, rk_col, is_red)
    cQ = build_queen(s, suit_idx * 100 + 23, fpip, cpip, rk_col, is_red)
    cK = build_king(s, suit_idx * 100 + 37, fpip, cpip, rk_col, is_red)
    return [c1, c2, c3, c4, c5, c6, c7, c8, c9, c10, cJ, cQ, cK]

# Assemble 54 cells in svgCellIndexForCard / deck_pipeline.CARD_NAMES order:
# 0..12 Spades, 13..25 Hearts, 26..38 Clubs, 39..51 Diamonds, 52 Black Joker, 53 Red Joker
frame_choices = [SYM_SPOT_FRAME, SYM_SPOT_FRAME_DOUBLE]
active_frame = frame_choices[pick(seed, 7, 2)]

s_spades = build_suit_cells(seed, 0, SYM_ACE_SPADES, SYM_FPIP_SPADES, SYM_CPIP_SPADES, 3, false, active_frame)
s_hearts = build_suit_cells(seed, 1, SYM_ACE_HEARTS, SYM_FPIP_HEARTS, SYM_CPIP_HEARTS, 9, true, active_frame)
s_clubs  = build_suit_cells(seed, 2, SYM_ACE_CLUBS, SYM_FPIP_CLUBS, SYM_CPIP_CLUBS, 3, false, active_frame)
s_diams  = build_suit_cells(seed, 3, SYM_ACE_DIAMONDS, SYM_FPIP_DIAMONDS, SYM_CPIP_DIAMONDS, 9, true, active_frame)

joker_b = [[SYM_PLATE, 0, 0, 1, 1, 0, 0, 255], [SYM_JOKER_BLACK, 0, 0, 1, 1, 0, 0, 255]]
joker_r = [[SYM_PLATE, 0, 0, 1, 1, 0, 0, 255], [SYM_JOKER_RED, 0, 0, 1, 1, 0, 0, 255]]

cells = [
    s_spades[0], s_spades[1], s_spades[2], s_spades[3], s_spades[4], s_spades[5], s_spades[6], s_spades[7], s_spades[8], s_spades[9], s_spades[10], s_spades[11], s_spades[12],
    s_hearts[0], s_hearts[1], s_hearts[2], s_hearts[3], s_hearts[4], s_hearts[5], s_hearts[6], s_hearts[7], s_hearts[8], s_hearts[9], s_hearts[10], s_hearts[11], s_hearts[12],
    s_clubs[0], s_clubs[1], s_clubs[2], s_clubs[3], s_clubs[4], s_clubs[5], s_clubs[6], s_clubs[7], s_clubs[8], s_clubs[9], s_clubs[10], s_clubs[11], s_clubs[12],
    s_diams[0], s_diams[1], s_diams[2], s_diams[3], s_diams[4], s_diams[5], s_diams[6], s_diams[7], s_diams[8], s_diams[9], s_diams[10], s_diams[11], s_diams[12],
    joker_b, joker_r
]

sol.set_emsh_deck(symbol_blob, cells, {{
    format: "emshz",
    card_w: 360,
    card_h: 504
}})
'''


def main():
    ap = argparse.ArgumentParser(description="Build 54-card Seeded Modular Victorian Steampunk Deck (EMSH v3).")
    ap.add_argument("--stage", choices=["assets", "compile", "all"], default="all")
    ap.add_argument("--workers", type=int, default=4)
    ap.add_argument("--q-max", type=int, default=1023)
    ap.add_argument("--force", action="store_true")
    ap.add_argument("-o", "--out", default="decks/steampunk_modular.eats")
    args = ap.parse_args()

    mod_dir = Path("assets/deck_cards/steampunk_modular")
    mod_png = mod_dir / "png"
    mod_png.mkdir(parents=True, exist_ok=True)

    q_pilot_dir = Path("assets/deck_cards/modular_queen_pilot")
    q_png_dir = q_pilot_dir / "png"
    q_ic_dir = q_pilot_dir / "png_in_context"
    lp_png_dir = Path("assets/deck_cards/steampunk_lowpoly/png")

    base_queen_orig = q_png_dir / "base_queen.png"
    base_queen_v2 = q_ic_dir / "base_queen_hands_in.png"
    base_king = mod_png / "base_king.png"
    base_jack = mod_png / "base_jack.png"

    if args.stage in ("assets", "all"):
        api_key = deck_pipeline._load_gemini_api_key()
        if not api_key:
            print("Error: GEMINI_API_KEY not found.")
            sys.exit(1)

        print("=== Stage 1A: Generate Suit-Agnostic Base King, Base Jack & 2 Extra Props ===")
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.workers) as ex:
            futs = {
                ex.submit(generate_mannequin, "base_king", base_queen_v2, base_king, KING_BASE_PROMPT, api_key, args.force): "base_king",
                ex.submit(generate_mannequin, "base_jack", base_queen_v2, base_jack, JACK_BASE_PROMPT, api_key, args.force): "base_jack",
            }
            for pname, pprompt in EXTRA_PROPS.items():
                futs[ex.submit(generate_chroma_prop, pname, mod_png / f"{pname}.png", pprompt, api_key, args.force)] = pname
            for f in concurrent.futures.as_completed(futs):
                if not f.result():
                    print(f"[ERR] Failed generating {futs[f]}")
                    sys.exit(1)

        print("\n=== Stage 1B: Generate Smooth Queen Faces + In-Context King & Jack Modular Parts ===")
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.workers) as ex:
            futs = {}
            for name, (_roi, inst) in QUEEN_FACES_SMOOTH.items():
                futs[ex.submit(generate_in_context_part, name, base_queen_v2, mod_png / f"{name}_ic.png", inst, api_key, args.force)] = name
            for name, (_roi, inst) in KING_FACES.items():
                futs[ex.submit(generate_in_context_part, name, base_king, mod_png / f"{name}_ic.png", inst, api_key, args.force)] = name
            for name, (_roi, inst) in KING_BEARDS.items():
                futs[ex.submit(generate_in_context_part, name, base_king, mod_png / f"{name}_ic.png", inst, api_key, args.force)] = name
            for name, (_cat, _roi, inst) in KING_PARTS.items():
                futs[ex.submit(generate_in_context_part, name, base_king, mod_png / f"{name}_ic.png", inst, api_key, args.force)] = name
            for name, (_roi, inst) in KING_OUTFITS.items():
                futs[ex.submit(generate_in_context_part, name, base_king, mod_png / f"{name}_ic.png", inst, api_key, args.force)] = name
            for name, (_roi, inst) in JACK_FACES.items():
                futs[ex.submit(generate_in_context_part, name, base_jack, mod_png / f"{name}_ic.png", inst, api_key, args.force)] = name
            for name, (_roi, inst) in JACK_BEARDS.items():
                futs[ex.submit(generate_in_context_part, name, base_jack, mod_png / f"{name}_ic.png", inst, api_key, args.force)] = name
            for name, (_cat, _roi, inst) in JACK_PARTS.items():
                futs[ex.submit(generate_in_context_part, name, base_jack, mod_png / f"{name}_ic.png", inst, api_key, args.force)] = name
            for name, (_roi, inst) in JACK_OUTFITS.items():
                futs[ex.submit(generate_in_context_part, name, base_jack, mod_png / f"{name}_ic.png", inst, api_key, args.force)] = name

            failed = []
            for f in concurrent.futures.as_completed(futs):
                if not f.result():
                    failed.append(futs[f])
            if failed:
                print(f"[ERR] Failed modular parts: {failed}")
                sys.exit(1)

    if args.stage in ("compile", "all"):
        print("\n=== Stage 2: Extract All Modular Symbols with PyTopo + Semantic Tagging ===")
        pal = Palette()
        pal_idx: Dict[str, int] = {}
        for i, hx in enumerate(SEMANTIC_PALETTE_DEFAULT):
            r, g, b = hex_to_rgb(hx)
            abgr = (0xFF << 24) | (b << 16) | (g << 8) | r
            # Ensure all 19 semantic slots exist at exact indices 0..18!
            pal.colors.append(abgr)
            if i < len(LOWPOLY_STEAMPUNK_PALETTE):
                pal_idx[hx] = i

        symbols: List[SymMesh] = []
        sym_ids: Dict[str, int] = {}

        def add_sym(name: str, sym: SymMesh) -> int:
            idx = len(symbols)
            symbols.append(sym)
            sym_ids[name] = idx
            kb, v, t = measure_sym_emshz(sym)
            print(f"  [{idx:2d}] {name:<24s} -> {kb/1024:5.2f} KB ({t:4d} tris)")
            return idx

        # Core structural symbols
        plate_sym = SymMesh()
        _add_poly_to_sym(plate_sym, [[(0, 0), (CARD_W, 0), (CARD_W, CARD_H), (0, CARD_H)]], 0)
        add_sym("plate", plate_sym)
        add_sym("spot_frame", build_spot_frame_symbol(pal_idx))
        add_sym("spot_frame_double", build_double_spot_frame_symbol(pal_idx))

        for suit in ("spades", "hearts", "clubs", "diamonds"):
            add_sym(f"fpip_{suit}", build_faceted_suit_pip_symbol(suit, pal_idx))
        for suit in ("spades", "hearts", "clubs", "diamonds"):
            add_sym(f"cpip_{suit}", build_corner_pip_symbol(suit, pal_idx))

        rank_syms = build_chamfered_rank_symbols(pal_idx["#141312"])
        for rk, rsym in rank_syms.items():
            add_sym(f"rank_{rk.lower()}", rsym)

        # 4 Hero Aces & 2 Hero Jokers (reused from steampunk_lowpoly!)
        for suit in ("clubs", "diamonds", "hearts", "spades"):
            cname = f"{suit}_01_ace"
            add_sym(f"ace_{suit}", vectorize_hero_card_pytopo(lp_png_dir / f"{cname}.png", cname, pal_idx, rdp_eps=1.65))
        for jname in ("joker_black", "joker_red"):
            add_sym(jname, vectorize_hero_card_pytopo(lp_png_dir / f"{jname}.png", jname, pal_idx, rdp_eps=1.65))

        frame_excl = [(0.0, 0.0, 0.148, 1.0), (0.852, 0.0, 1.0, 1.0)]
        grips: Dict[str, Tuple[float, float]] = {}

        # Queen modular set (suit-agnostic by clearing baked Spade + smooth youthful lower-face planes!)
        q_base, q_hand, q_rois = vectorize_mannequin_semantic(
            base_queen_v2, clear_spade_box=True, smooth_queen_lower_face=True
        )
        grips["queen"] = q_rois["grip_card_xy"]
        add_sym("base_queen", q_base)
        add_sym("hand_queen", q_hand)
        for fname, (roi, _inst) in QUEEN_FACES_SMOOTH.items():
            add_sym(
                fname,
                extract_part_semantic(
                    base_queen_v2,
                    mod_png / f"{fname}_ic.png",
                    roi,
                    q_rois,
                    is_face=True,
                    smooth_queen_lower_face=True,
                    rdp_eps=2.05,
                ),
            )
        for oname, (roi, _inst) in QUEEN_OUTFITS.items():
            add_sym(oname, extract_part_semantic(base_queen_v2, q_ic_dir / f"{oname}_ic.png", roi, q_rois, exclude_rois_norm=frame_excl, min_comp_px=40))
        q_eye_excl = [(0.58, 0.34, 0.72, 0.40)]
        for pname, (_cat, roi, _inst) in QUEEN_PARTS.items():
            if pname == "tiara_astrolabe":
                continue
            excl = q_eye_excl if pname == "eye_goggles" else None
            add_sym(pname, extract_part_semantic(base_queen_orig, q_ic_dir / f"{pname}_ic.png", roi, q_rois, exclude_rois_norm=excl, oklab_thresh=0.08 if pname == "eye_goggles" else 0.065, min_comp_px=30))

        # King modular set
        k_base, k_hand, k_rois = vectorize_mannequin_semantic(base_king, clear_spade_box=False)
        grips["king"] = k_rois["grip_card_xy"]
        add_sym("base_king", k_base)
        add_sym("hand_king", k_hand)
        for fname, (roi, _inst) in KING_FACES.items():
            add_sym(fname, extract_part_semantic(base_king, mod_png / f"{fname}_ic.png", roi, k_rois, is_face=True, rdp_eps=1.35))
        for bname, (roi, _inst) in KING_BEARDS.items():
            add_sym(bname, extract_part_semantic(base_king, mod_png / f"{bname}_ic.png", roi, k_rois, is_beard=True, oklab_thresh=0.065, min_comp_px=25, rdp_eps=1.35))
        for oname, (roi, _inst) in KING_OUTFITS.items():
            add_sym(oname, extract_part_semantic(base_king, mod_png / f"{oname}_ic.png", roi, k_rois, exclude_rois_norm=frame_excl, min_comp_px=40))
        for pname, (_cat, roi, _inst) in KING_PARTS.items():
            add_sym(pname, extract_part_semantic(base_king, mod_png / f"{pname}_ic.png", roi, k_rois, oklab_thresh=0.075, min_comp_px=30))

        # Jack modular set
        j_base, j_hand, j_rois = vectorize_mannequin_semantic(base_jack, clear_spade_box=False)
        grips["jack"] = j_rois["grip_card_xy"]
        add_sym("base_jack", j_base)
        add_sym("hand_jack", j_hand)
        for fname, (roi, _inst) in JACK_FACES.items():
            add_sym(fname, extract_part_semantic(base_jack, mod_png / f"{fname}_ic.png", roi, j_rois, is_face=True, rdp_eps=1.35))
        for bname, (roi, _inst) in JACK_BEARDS.items():
            add_sym(bname, extract_part_semantic(base_jack, mod_png / f"{bname}_ic.png", roi, j_rois, is_beard=True, oklab_thresh=0.065, min_comp_px=20, rdp_eps=1.30))
        for oname, (roi, _inst) in JACK_OUTFITS.items():
            add_sym(oname, extract_part_semantic(base_jack, mod_png / f"{oname}_ic.png", roi, j_rois, exclude_rois_norm=frame_excl, min_comp_px=40))
        for pname, (_cat, roi, _inst) in JACK_PARTS.items():
            add_sym(pname, extract_part_semantic(base_jack, mod_png / f"{pname}_ic.png", roi, j_rois, oklab_thresh=0.075, min_comp_px=30))

        # 5 Shared Chroma-Key Held Props
        for pname, ppath in [
            ("prop_scepter", q_png_dir / "prop_scepter.png"),
            ("prop_rose", q_png_dir / "prop_rose.png"),
            ("prop_keystaff", q_png_dir / "prop_keystaff.png"),
            ("prop_sword", mod_png / "prop_sword.png"),
            ("prop_astrolabe", mod_png / "prop_astrolabe.png"),
        ]:
            psym, _, _ = vectorize_chroma_part_pytopo(ppath, pal_idx, anchor_mode="grip", target_w=58.0)
            add_sym(pname, psym)

        # Pack pure EMSH v3 symbol library (cellCount = 0!)
        raw_emsh, stats, decoded_syms = pack_emsh_v3(pal, symbols, [], q_max=args.q_max)
        comp = zlib.compress(raw_emsh, level=9)
        b64 = base64.b64encode(comp).decode("ascii")

        eats_src = generate_eats_script(b64, sym_ids, grips)
        out_path = Path(args.out)
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_text(eats_src, encoding="utf-8")

        print(f"\n[Steampunk Modular] Wrote {out_path}:")
        print(f"  Symbols     : {len(symbols)}")
        print(f"  Grips (J/Q/K): J={grips['jack']} Q={grips['queen']} K={grips['king']}")
        print(f"  Raw EMSH v3 : {len(raw_emsh):,} B ({len(raw_emsh)/1024:.1f} KB)")
        print(f"  EMSHZ (zlib): {len(comp):,} B ({len(comp)/1024:.1f} KB)")
        print(f"  .eats total : {len(eats_src):,} B ({len(eats_src)/1024:.1f} KB)")

        # Render multi-seed J/Q/K court diversity audit sheet (4 seeds x 3 ranks = 12 cards)
        render_multi_seed_courts(symbols, sym_ids, grips, mod_dir / "courts_multi_seed.jpg")


def _eat_pick(s: int, salt: int, n: int) -> int:
    v = math.floor(abs(math.sin(s * 12.9898 + salt * 78.233)) * 43758.5453)
    return int(v % n)


def render_multi_seed_courts(decoded_syms: List[SymMesh], sym_ids: Dict[str, int], grips: Dict[str, Tuple[float, float]], out_jpg: Path):
    skin_vals = list(SKIN_RAMPS_SMOOTH.values())
    hair_vals = list(HAIR_RAMPS.values())
    hair_jack_vals = [HAIR_RAMPS[k] for k in HAIR_RAMPS_JACK_KEYS]
    lip_q_vals = list(LIP_RAMPS.values())
    lip_masc_vals = LIP_RAMPS_MASC_BY_SKIN

    seeds_to_show = [15, 42, 77, 108]
    suits_row = [("spades", False, 3), ("hearts", True, 9), ("diamonds", True, 9), ("clubs", False, 3)]
    cw, ch = 360, 504
    pad, hdr = 22, 34
    cols, rows = 4, 3  # 4 seeds across; rows = Jack, Queen, King
    sheet = Image.new("RGB", (pad + cols * (cw + pad), pad + rows * (ch + hdr + pad)), (22, 24, 28))
    sdraw = ImageDraw.Draw(sheet)
    ss = 2.0

    for col_i, s in enumerate(seeds_to_show):
        suit, is_red, rk_col = suits_row[col_i]
        suit_pip = sym_ids[f"fpip_{suit}"]
        cpip = sym_ids[f"cpip_{suit}"]
        for row_i, rank_kind in enumerate(["jack", "queen", "king"]):
            salt = col_i * 100 + (11 if rank_kind == "jack" else (23 if rank_kind == "queen" else 37))
            if rank_kind == "queen":
                fc = [None, "queen_face_grace", "queen_face_serene", "queen_face_radiant"][_eat_pick(s, salt + 1, 4)]
                outf = [None, "outfit_admiral", "outfit_corset"][_eat_pick(s, salt + 2, 3)]
                hg_i = _eat_pick(s, salt + 3, 2)
                hg = ["crown_brass", "hat_tophat"][hg_i]
                ew = ([None, "eye_spectacles", "eye_monocle"][_eat_pick(s, salt + 4, 3)] if hg_i == 0
                      else [None, "eye_goggles", "eye_spectacles", "eye_monocle"][_eat_pick(s, salt + 4, 4)])
                bd = None
                pr = ["prop_scepter", "prop_rose", "prop_keystaff", "prop_astrolabe"][_eat_pick(s, salt + 5, 4)]
                sk = skin_vals[_eat_pick(s, salt + 6, 6)]
                hr = hair_vals[_eat_pick(s, salt + 7, 8)]
                lp = lip_q_vals[_eat_pick(s, salt + 8, 6)]
                smode = _eat_pick(s, salt + 9, 2)
                prot = -14.0 + _eat_pick(s, salt + 10, 5) * 1.5
                rk_sym = sym_ids["rank_q"]
            elif rank_kind == "king":
                fc = [None, "king_face_noble", "king_face_weathered"][_eat_pick(s, salt + 1, 3)]
                outf = [None, "king_outfit_greatcoat", "king_outfit_cuirass"][_eat_pick(s, salt + 2, 3)]
                hg_i = _eat_pick(s, salt + 3, 2)
                hg = ["king_crown_clockwork", "king_hat_bowler"][hg_i]
                ew = ([None, "king_eye_monocle"][_eat_pick(s, salt + 4, 2)] if hg_i == 0
                      else [None, "king_eye_goggles", "king_eye_monocle"][_eat_pick(s, salt + 4, 3)])
                bd = [None, "king_beard_royal", "king_beard_imperial"][_eat_pick(s, salt + 5, 3)]
                pr = ["prop_sword", "prop_scepter", "prop_astrolabe", "prop_keystaff"][_eat_pick(s, salt + 6, 4)]
                sk_i = _eat_pick(s, salt + 7, 6)
                sk = skin_vals[sk_i]
                hr = hair_vals[_eat_pick(s, salt + 8, 8)]
                lp = lip_masc_vals[sk_i]
                smode = _eat_pick(s, salt + 10, 2)
                prot = -14.0 + _eat_pick(s, salt + 11, 5) * 1.5
                rk_sym = sym_ids["rank_k"]
            else:
                fc = [None, "jack_face_dashing", "jack_face_keen"][_eat_pick(s, salt + 1, 3)]
                outf = [None, "jack_outfit_aviator", "jack_outfit_vest"][_eat_pick(s, salt + 2, 3)]
                hg = [None, "jack_hat_cap", "jack_hat_tricorn"][_eat_pick(s, salt + 3, 3)]
                ew = [None, "jack_eye_goggles", "jack_eye_spectacles"][_eat_pick(s, salt + 4, 3)]
                bd = [None, "jack_mustache"][_eat_pick(s, salt + 5, 2)]
                pr = ["prop_sword", "prop_keystaff", "prop_astrolabe", "prop_rose"][_eat_pick(s, salt + 6, 4)]
                sk_i = _eat_pick(s, salt + 7, 6)
                sk = skin_vals[sk_i]
                hr = hair_jack_vals[_eat_pick(s, salt + 8, 5)]
                lp = lip_masc_vals[sk_i]
                smode = _eat_pick(s, salt + 10, 2)
                prot = -14.0 + _eat_pick(s, salt + 11, 5) * 1.5
                rk_sym = sym_ids["rank_j"]

            pal_hex = list(SEMANTIC_PALETTE_DEFAULT)
            if is_red and smode == 1:
                pal_hex[4], pal_hex[5] = "#3b1d2e", "#61364d"
            pal_hex[11], pal_hex[12], pal_hex[13] = sk
            pal_hex[14], pal_hex[15], pal_hex[16] = hr
            pal_hex[17], pal_hex[18] = lp
            pal_rgb = [hex_to_rgb(h) for h in pal_hex]

            card = Image.new("RGB", (int(CARD_W * ss), int(CARD_H * ss)), pal_rgb[0])
            cdraw = ImageDraw.Draw(card)
            hx, hy = grips[rank_kind]
            for rot180 in (False, True):
                draw_sym(cdraw, decoded_syms[sym_ids[f"base_{rank_kind}"]], pal_rgb, 0, 0, 1, 1, 0, ss, rot180_card=rot180)
                if fc:
                    draw_sym(cdraw, decoded_syms[sym_ids[fc]], pal_rgb, 0, 0, 1, 1, 0, ss, rot180_card=rot180)
                if outf:
                    draw_sym(cdraw, decoded_syms[sym_ids[outf]], pal_rgb, 0, 0, 1, 1, 0, ss, rot180_card=rot180)
                if bd:
                    draw_sym(cdraw, decoded_syms[sym_ids[bd]], pal_rgb, 0, 0, 1, 1, 0, ss, rot180_card=rot180)
                if hg:
                    draw_sym(cdraw, decoded_syms[sym_ids[hg]], pal_rgb, 0, 0, 1, 1, 0, ss, rot180_card=rot180)
                if ew:
                    draw_sym(cdraw, decoded_syms[sym_ids[ew]], pal_rgb, 0, 0, 1, 1, 0, ss, rot180_card=rot180)
                if pr:
                    draw_sym(cdraw, decoded_syms[sym_ids[pr]], pal_rgb, hx, hy, 0.96, 0.96, prot, ss, rot180_card=rot180)
                draw_sym(cdraw, decoded_syms[sym_ids[f"hand_{rank_kind}"]], pal_rgb, 0, 0, 1, 1, 0, ss, rot180_card=rot180)
                draw_sym(cdraw, decoded_syms[suit_pip], pal_rgb, 96, 106, 1.75, 1.75, 0, ss, rot180_card=rot180)
                # Rank + corner pip (override rank color for red suits)
                rk_pal = list(pal_rgb)
                rk_pal[3] = pal_rgb[rk_col]
                draw_sym(cdraw, decoded_syms[rk_sym], rk_pal, 26, 44, 1.24, 1.38, 0, ss, rot180_card=rot180)
                draw_sym(cdraw, decoded_syms[cpip], pal_rgb, 26, 92, 1.26, 1.26, 0, ss, rot180_card=rot180)

            card_sm = card.resize((cw, ch), Image.Resampling.LANCZOS)
            x0 = pad + col_i * (cw + pad)
            y0 = pad + row_i * (ch + hdr + pad)
            sdraw.text((x0 + 4, y0 + 8), f"Seed #{s} | {rank_kind.upper()} of {suit.capitalize()}", fill=(240, 236, 224))
            sheet.paste(card_sm, (x0, y0 + hdr))

    sheet.save(out_jpg, "JPEG", quality=92)
    print(f"Saved multi-seed J/Q/K audit sheet: {out_jpg}")


if __name__ == "__main__":
    main()

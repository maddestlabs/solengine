#!/usr/bin/env python3
"""
Consistency-Locked Classic Victorian Steampunk Vector Deck Builder
==================================================================
Solves AI deck drift by combining:
  1. Two-anchor multi-image conditioning (Black anchor: Queen of Spades; Red anchor: Queen of Hearts)
     with Nano Banana 3 (2K flat-vector screenprint raster mode).
  2. Locked 14-color Oklab palette in EatsTrace (`eatstrace-cli --palette ...`) so every card
     shares the exact same hex colors.
  3. Deterministic SVG generation for all 36 spot cards (2-10) using matching Victorian frames,
     path-outlined corner ranks (from classic_svg.svg), and traced steampunk suit pips.
  4. Final compilation to SolEngine native EMSHZ / EVECZ inside decks/steampunk_vector.eats.
"""

import argparse
import base64
import concurrent.futures
import json
import os
import re
import shutil
import subprocess
import sys
import time
import urllib.error
import urllib.request
import xml.etree.ElementTree as ET
import zlib
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import deck_pipeline
import svg_to_evec

# Locked 14-color Classic Victorian Steampunk palette (shared across all 54 cards!)
STEAMPUNK_PALETTE = ",".join([
    "#f3ead6",  # Antique parchment card face
    "#fbf6ea",  # Light ivory / face highlight
    "#dfd1b4",  # Parchment shadow / warm tan
    "#141312",  # Deep charcoal ink (outlines & black suits)
    "#2c2a29",  # Dark pewter / iron
    "#1f3b4d",  # Deep Victorian slate navy
    "#3a6073",  # Muted steampunk teal
    "#d8a84e",  # Burnished gold / brass highlight
    "#b07c30",  # Antique brass midtone
    "#73491c",  # Dark bronze / aged leather
    "#a85832",  # Warm copper
    "#c81928",  # Vivid crimson red (Hearts & Diamonds primary!)
    "#82141e",  # Deep burgundy / ruby shadow
    "#e8c9a8",  # Warm peach / skin shading
])

HERO_CARDS = [
    # Anchors first
    "spades_12_queen",
    "hearts_12_queen",
    # Remaining Court Cards
    "spades_11_jack", "spades_13_king",
    "hearts_11_jack", "hearts_13_king",
    "clubs_11_jack", "clubs_12_queen", "clubs_13_king",
    "diamonds_11_jack", "diamonds_12_queen", "diamonds_13_king",
    # 4 Ornate Aces
    "spades_01_ace", "hearts_01_ace", "clubs_01_ace", "diamonds_01_ace",
    # 2 Jokers
    "joker_black", "joker_red",
]

# Standard 5:7 pip positions in 750x1050 coordinates: (x, y, inverted)
PIP_LAYOUTS = {
    2:  [(375, 250, False), (375, 800, True)],
    3:  [(375, 235, False), (375, 525, False), (375, 815, True)],
    4:  [(255, 250, False), (495, 250, False), (255, 800, True), (495, 800, True)],
    5:  [(255, 250, False), (495, 250, False), (375, 525, False), (255, 800, True), (495, 800, True)],
    6:  [(255, 250, False), (495, 250, False), (255, 525, False), (495, 525, False), (255, 800, True), (495, 800, True)],
    7:  [(255, 240, False), (495, 240, False), (375, 380, False), (255, 525, False), (495, 525, False), (255, 810, True), (495, 810, True)],
    8:  [(255, 240, False), (495, 240, False), (375, 380, False), (255, 525, False), (495, 525, False), (375, 670, True), (255, 810, True), (495, 810, True)],
    9:  [(255, 225, False), (495, 225, False), (255, 425, False), (495, 425, False), (375, 525, False), (255, 625, True), (495, 625, True), (255, 825, True), (495, 825, True)],
    10: [(255, 225, False), (495, 225, False), (375, 330, False), (255, 425, False), (495, 425, False), (255, 625, True), (495, 625, True), (375, 720, True), (255, 825, True), (495, 825, True)],
}

# Clean geometric vector <path> glyphs for ranks 2..10 (centered around 0,0, height ~84px)
RANK_PATHS = {
    "2": "M -24 -22 C -24 -38 -10 -44 2 -44 C 16 -44 26 -35 26 -21 C 26 -6 14 4 -8 24 L 26 24 L 26 38 L -28 38 L -28 26 C 2 -2 12 -10 12 -20 C 12 -28 7 -32 0 -32 C -8 -32 -12 -27 -13 -19 Z",
    "3": "M -22 -30 C -16 -39 -6 -44 4 -44 C 18 -44 27 -35 27 -23 C 27 -13 21 -6 12 -3 C 22 0 29 8 29 19 C 29 33 17 42 2 42 C -11 42 -21 37 -27 28 L -17 20 C -13 26 -6 30 2 30 C 10 30 15 25 15 18 C 15 10 9 5 -2 5 L -8 5 L -8 -7 L -2 -7 C 8 -7 13 -12 13 -20 C 13 -27 8 -32 1 -32 C -5 -32 -10 -29 -13 -23 Z",
    "4": "M 8 40 L 8 20 L -30 20 L -30 9 L 6 -42 L 21 -42 L 21 8 L 31 8 L 31 20 L 21 20 L 21 40 Z M 8 8 L 8 -24 L -15 8 Z",
    "5": "M -22 -42 L 24 -42 L 24 -30 L -10 -30 L -12 -10 C -7 -13 -1 -15 5 -15 C 19 -15 29 -5 29 12 C 29 30 17 42 0 42 C -12 42 -22 36 -28 27 L -17 19 C -13 26 -7 30 0 30 C 10 30 15 23 15 13 C 15 3 9 -3 0 -3 C -6 -3 -11 0 -14 4 L -25 2 Z",
    "6": "M 22 -32 L 12 -24 C 9 -29 5 -32 0 -32 C -10 -32 -16 -22 -16 -5 C -11 -11 -4 -14 4 -14 C 19 -14 29 -3 29 13 C 29 30 18 42 2 42 C -16 42 -29 28 -29 2 C -29 -28 -15 -44 2 -44 C 11 -44 18 -39 22 -32 Z M 2 30 C 10 30 15 23 15 14 C 15 4 10 -2 1 -2 C -7 -2 -14 4 -14 14 C -14 24 -8 30 2 30 Z",
    "7": "M -26 -42 L 28 -42 L 28 -32 L -4 40 L -19 40 L 12 -30 L -26 -30 Z",
    "8": "M 0 -44 C 16 -44 26 -35 26 -23 C 26 -14 21 -8 13 -4 C 23 0 29 8 29 18 C 29 33 17 42 0 42 C -17 42 -29 33 -29 18 C -29 8 -23 0 -13 -4 C -21 -8 -26 -14 -26 -23 C -26 -35 -16 -44 0 -44 Z M 0 -32 C -7 -32 -12 -28 -12 -21 C -12 -14 -7 -10 0 -10 C 7 -10 12 -14 12 -21 C 12 -28 7 -32 0 -32 Z M 0 2 C -9 2 -15 8 -15 17 C -15 25 -9 30 0 30 C 9 30 15 25 15 17 C 15 8 9 2 0 2 Z",
    "9": "M -22 32 L -12 24 C -9 29 -5 32 0 32 C 10 32 16 22 16 5 C 11 11 4 14 -4 14 C -19 14 -29 3 -29 -13 C -29 -30 -18 -42 -2 -42 C 16 -42 29 -28 29 -2 C 29 28 15 44 -2 44 C -11 44 -18 39 -22 32 Z M -2 -30 C -10 -30 -15 -23 -15 -14 C -15 -4 -10 2 -1 2 C 7 2 14 -4 14 -14 C 14 -24 8 -30 -2 -30 Z",
    "10": "M -32 -26 L -18 -42 L -6 -42 L -6 40 L -20 40 L -20 -24 L -32 -14 Z M 16 -44 C 31 -44 38 -28 38 -1 C 38 26 31 42 16 42 C 1 42 -6 26 -6 -1 C -6 -28 1 -44 16 -44 Z M 16 -32 C 9 -32 6 -21 6 -1 C 6 19 9 30 16 30 C 23 30 26 19 26 -1 C 26 -21 23 -32 16 -32 Z",
}


def get_consistent_hero_prompt(card_name: str, has_red_anchor: bool) -> str:
    parts = card_name.split("_")
    suit = parts[0] if parts[0] in ("spades", "hearts", "clubs", "diamonds") else "joker"
    is_red = suit in ("hearts", "diamonds") or card_name == "joker_red"

    rank_map = {"jack": "J", "queen": "Q", "king": "K", "ace": "A"}
    rank_label = "JOKER"
    for k, v in rank_map.items():
        if k in card_name:
            rank_label = v
            break

    suit_sym = {"spades": "♠", "hearts": "♥", "clubs": "♣", "diamonds": "♦"}.get(suit, "★")

    if is_red:
        color_spec = (
            f"STRICT VIVID RED SUIT REQUIREMENT (CRITICAL FOR SOLITAIRE): This is a RED suit ({suit.capitalize()}). "
            f"Both the top-left and inverted bottom-right corner '{rank_label}' letters MUST be SOLID VIVID CRIMSON RED (#c81928) — NOT black! "
            f"The corner {suit_sym} pips and large {suit} emblems MUST also be vivid crimson ruby red (#c81928) accented with antique brass (#d8a84e) gears. "
            f"Keep the exact same antique cream parchment card face (#f3ead6) and double-line black rectangular inner frame with corner brackets."
        )
    else:
        color_spec = (
            f"STRICT BLACK SUIT REQUIREMENT: This is a BLACK suit ({suit.capitalize()}). "
            f"Both corner '{rank_label}' letters, corner {suit_sym} pips, and main {suit} emblems MUST be deep solid charcoal-black (#141312) "
            f"accented with burnished brass (#d8a84e) and warm copper (#a85832) clockwork gear details. "
            f"Keep the exact same antique cream parchment card face (#f3ead6) and double-line black rectangular inner frame with corner brackets."
        )

    suit_flavor = {
        "spades": "airship commander with steel-blue cloak, brass goggles, and clockwork scepter",
        "hearts": "royal clockmaker holding a mechanical brass rose and ornate crimson velvet cape with filigree crown",
        "clubs": "master steam-engineer wearing brass-rimmed spectacles, copper pauldrons, and holding a clockwork key-staff",
        "diamonds": "celestial navigator holding a brass astrolabe and faceted ruby crystal prism with ornate brass collar",
    }.get(suit, "Victorian steampunk aristocrat")

    if "king" in card_name:
        subject = (
            f"Double-headed (mirrored top and bottom) Classic Victorian Steampunk King of {suit.capitalize()} playing card. "
            f"Distinguished bearded Victorian monarch ({suit_flavor}), wearing an ornate brass clockwork crown. "
            f"Draw a distinct new character pose and face (do NOT copy the exact face from the reference). "
            f"Large ornate clockwork {suit} emblem in the upper-left and lower-right inside the rectangular court frame."
        )
    elif "queen" in card_name:
        subject = (
            f"Double-headed (mirrored top and bottom) Classic Victorian Steampunk Queen of {suit.capitalize()} playing card. "
            f"Regal Victorian queen ({suit_flavor}), wearing an ornate Victorian headdress. "
            f"Draw a distinct new character pose, headdress, and expression (do NOT copy the exact face/pose from the reference). "
            f"Large ornate clockwork {suit} emblem in the upper-left and lower-right inside the rectangular court frame."
        )
    elif "jack" in card_name:
        subject = (
            f"Double-headed (mirrored top and bottom) Classic Victorian Steampunk Jack of {suit.capitalize()} playing card. "
            f"Youthful Victorian aviator-knight ({suit_flavor}), wearing a plumed steampunk cap with goggles. "
            f"Draw a distinct new character pose and face (do NOT copy the exact face from the reference). "
            f"Large ornate clockwork {suit} emblem in the upper-left and lower-right inside the rectangular court frame."
        )
    elif "ace" in card_name:
        subject = (
            f"Monumental symmetrical Ace of {suit.capitalize()} playing card. "
            f"One giant, intricately detailed clockwork {suit} centerpiece in the center of the card made of interlocking brass gears, filigree, and {('vivid crimson ruby (#c81928) enamel' if is_red else 'solid charcoal-black (#141312) ironwork')}, "
            f"framed inside the exact same double-line black rectangular border with ornate corner brackets."
        )
    else:
        joker_color = "vivid crimson red (#c81928) and burnished brass" if is_red else "deep slate navy (#1f3b4d), charcoal-black (#141312), and burnished brass"
        subject = (
            f"Classic Victorian Steampunk {'Red' if is_red else 'Black'} Joker playing card. "
            f"Full-figure Victorian clockwork jester in {joker_color} motley attire with brass goggles, juggling brass gears and pocket watches, "
            f"framed inside the exact same double-line black rectangular border on antique cream parchment (#f3ead6), with bold vertical JOKER corner indices."
        )

    ref_note = (
        "STYLE LOCK (CRITICAL): Match the EXACT line weight, flat graphic screenprint / vector illustration style, "
        "parchment background (#f3ead6), double-line rectangular inner frame, corner rank font, and Victorian steampunk aesthetic of the reference image(s). "
    )
    if has_red_anchor and is_red:
        ref_note += "Match the exact vivid crimson red suit color and style of the second reference image. "

    return (
        f"{ref_note}"
        f"{subject} "
        f"{color_spec} "
        f"CRITICAL VECTOR-ILLUSTRATION STYLE FOR CLEAN TRACING: Crisp flat-color graphic illustration with bold clean charcoal-black ink outlines (#141312) "
        f"and smooth flat color blocks ONLY — NO noisy paper texture, NO speckle grain, NO photorealistic blur, NO soft airbrush gradients, "
        f"NO external drop shadows, NO outer margins, NO tabletop. Full-bleed edge-to-edge 5:7 playing card face."
    )


def generate_hero_card(card_name: str, api_key: str, out_dir: Path,
                       black_anchor: Path, red_anchor: Path, force: bool = False) -> bool:
    raw_dir = out_dir / "png"
    svg_dir = out_dir / "svg"
    raw_dir.mkdir(parents=True, exist_ok=True)
    svg_dir.mkdir(parents=True, exist_ok=True)

    png_out = raw_dir / f"{card_name}.png"
    svg_out = svg_dir / f"{card_name}.svg"

    if svg_out.exists() and png_out.exists() and not force:
        print(f"  [skip] {card_name} already exists")
        return True

    is_red = card_name.startswith(("hearts_", "diamonds_")) or card_name == "joker_red"
    img_paths = [str(black_anchor)]
    has_red = is_red and red_anchor.exists() and card_name != "hearts_12_queen"
    if has_red:
        img_paths.append(str(red_anchor))

    prompt = get_consistent_hero_prompt(card_name, has_red)

    if not png_out.exists() or force:
        for attempt in range(3):
            try:
                print(f"  [gen] {card_name} (attempt {attempt + 1})...")
                img_bytes = deck_pipeline._call_raster_2k_rest(
                    api_key=api_key,
                    model_name="gemini-nano-banana-3",
                    prompt_text=prompt,
                    image_paths=img_paths,
                    aspect_ratio="2:3",
                    image_size="2K",
                )
                if img_bytes:
                    png_out.write_bytes(img_bytes)
                    print(f"  -> Saved {png_out.name} ({len(img_bytes):,} B)")
                    break
            except Exception as e:
                print(f"  -> Error on {card_name}: {e}")
                time.sleep((attempt + 1) * 4)
        if not png_out.exists():
            return False

    # Trace with EatsTrace using the LOCKED 14-color palette!
    exe = deck_pipeline._find_eatstrace_cli()
    if not exe:
        print("Error: eatstrace-cli.exe not found!")
        return False

    cmd = [
        exe, str(png_out), "-o", str(svg_out),
        "--preset", "flat_vector",
        "--palette", STEAMPUNK_PALETTE,
        "--max-dim", "1200",
        "--no-bg-remove",
    ]
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        print(f"  -> EatsTrace failed for {card_name}: {res.stderr or res.stdout}")
        return False
    if res.stdout.strip():
        print(f"  -> {res.stdout.strip()}")
    return svg_out.exists()


def _make_steampunk_pip_group(suit: str, size: float = 1.0) -> str:
    """Clean, high-detail Victorian steampunk suit pip in pure vector paths (centered at 0,0, ~100x110px)."""
    is_red = suit in ("hearts", "diamonds")
    primary = "#c81928" if is_red else "#141312"
    shadow = "#82141e" if is_red else "#2c2a29"
    brass = "#d8a84e"
    bronze = "#b07c30"
    ink = "#141312"

    # Central miniature clockwork gear (shared across all 4 suits for deck cohesion!)
    gear = (
        f'<g transform="scale(0.85)">'
        f'<circle cx="0" cy="0" r="17" fill="{brass}" stroke="{ink}" stroke-width="2.2"/>'
        f'<path d="M -4 -22 L 4 -22 L 5 -16 L -5 -16 Z M -4 22 L 4 22 L 5 16 L -5 16 Z '
        f'M -22 -4 L -22 4 L -16 5 L -16 -5 Z M 22 -4 L 22 4 L 16 5 L 16 -5 Z" fill="{brass}" stroke="{ink}" stroke-width="1.6"/>'
        f'<path d="M -4 -22 L 4 -22 L 5 -16 L -5 -16 Z M -4 22 L 4 22 L 5 16 L -5 16 Z '
        f'M -22 -4 L -22 4 L -16 5 L -16 -5 Z M 22 -4 L 22 4 L 16 5 L 16 -5 Z" transform="rotate(45)" fill="{brass}" stroke="{ink}" stroke-width="1.6"/>'
        f'<circle cx="0" cy="0" r="9" fill="{primary}" stroke="{ink}" stroke-width="1.8"/>'
        f'<circle cx="0" cy="0" r="3.5" fill="{brass}"/>'
        f'</g>'
    )

    if suit == "spades":
        body = (
            f'<path d="M 0 -54 C 14 -32 46 -8 46 16 C 46 34 32 42 18 42 C 10 42 5 38 2 34 '
            f'L 14 54 L -14 54 L -2 34 C -5 38 -10 42 -18 42 C -32 42 -46 34 -46 16 '
            f'C -46 -8 -14 -32 0 -54 Z" fill="{primary}" stroke="{ink}" stroke-width="3.2" stroke-linejoin="round"/>'
            f'<path d="M 0 -46 C 11 -27 38 -6 38 15 C 38 28 28 34 17 34 C 10 34 4 30 0 24 '
            f'C -4 30 -10 34 -17 34 C -28 34 -38 28 -38 15 C -38 -6 -11 -27 0 -46 Z" '
            f'fill="none" stroke="{brass}" stroke-width="2.2"/>'
            f'<g transform="translate(0, 6)">{gear}</g>'
        )
    elif suit == "hearts":
        body = (
            f'<path d="M 0 52 C -12 36 -48 12 -48 -14 C -48 -34 -34 -46 -18 -46 '
            f'C -8 -46 -2 -40 0 -33 C 2 -40 8 -46 18 -46 C 34 -46 48 -34 48 -14 '
            f'C 48 12 12 36 0 52 Z" fill="{primary}" stroke="{ink}" stroke-width="3.2" stroke-linejoin="round"/>'
            f'<path d="M 0 42 C -10 29 -40 8 -40 -13 C -40 -28 -29 -38 -17 -38 '
            f'C -8 -38 -3 -33 0 -25 C 3 -33 8 -38 17 -38 C 29 -38 40 -28 40 -13 '
            f'C 40 8 10 29 0 42 Z" fill="none" stroke="{brass}" stroke-width="2.2"/>'
            f'<g transform="translate(0, -6)">{gear}</g>'
        )
    elif suit == "diamonds":
        body = (
            f'<path d="M 0 -56 L 44 0 L 0 56 L -44 0 Z" fill="{primary}" stroke="{ink}" stroke-width="3.2" stroke-linejoin="round"/>'
            f'<path d="M 0 -46 L 35 0 L 0 46 L -35 0 Z" fill="none" stroke="{brass}" stroke-width="2.2"/>'
            f'<g transform="translate(0, 0)">{gear}</g>'
        )
    else:  # clubs
        body = (
            f'<path d="M 0 -52 C 14 -52 24 -41 24 -27 C 24 -20 21 -14 16 -10 '
            f'C 21 -12 27 -13 33 -11 C 44 -7 49 6 45 18 C 41 30 28 36 16 32 '
            f'C 10 30 6 26 3 22 L 15 54 L -15 54 L -3 22 C -6 26 -10 30 -16 32 '
            f'C -28 36 -41 30 -45 18 C -49 6 -44 -7 -33 -11 C -27 -13 -21 -12 -16 -10 '
            f'C -21 -14 -24 -20 -24 -27 C -24 -41 -14 -52 0 -52 Z" '
            f'fill="{primary}" stroke="{ink}" stroke-width="3.2" stroke-linejoin="round"/>'
            f'<circle cx="0" cy="-27" r="14" fill="none" stroke="{brass}" stroke-width="2"/>'
            f'<circle cx="-25" cy="9" r="14" fill="none" stroke="{brass}" stroke-width="2"/>'
            f'<circle cx="25" cy="9" r="14" fill="none" stroke="{brass}" stroke-width="2"/>'
            f'<g transform="translate(0, 2) scale(0.9)">{gear}</g>'
        )

    return f'<g transform="scale({size:.3f})">{body}</g>'


def generate_spot_card_svg(suit: str, rank_num: int) -> str:
    """Deterministically generate a 100% consistent Victorian Steampunk spot card (2..10)."""
    is_red = suit in ("hearts", "diamonds")
    idx_color = "#c81928" if is_red else "#141312"
    brass = "#d8a84e"
    ink = "#141312"
    parchment = "#f3ead6"

    rank_str = str(rank_num)
    rank_d = RANK_PATHS[rank_str]
    corner_pip = _make_steampunk_pip_group(suit, 0.52)
    field_pip = _make_steampunk_pip_group(suit, 1.02 if rank_num <= 6 else 0.90)

    # Matching Victorian double-line rectangular frame with notched corner brackets (matches Queen of Spades!)
    frame = f'''
  <rect x="0" y="0" width="750" height="1050" fill="{parchment}"/>
  <g fill="none" stroke="{ink}" stroke-linejoin="miter">
    <rect x="108" y="96" width="534" height="858" stroke-width="4.5"/>
    <rect x="118" y="106" width="514" height="838" stroke-width="2.2"/>
    <rect x="122" y="110" width="506" height="830" stroke="{brass}" stroke-width="1.6"/>
  </g>
  <g fill="none" stroke="{ink}" stroke-width="2.8">
    <path d="M 108 136 L 148 136 L 148 96 M 642 136 L 602 136 L 602 96 M 108 914 L 148 914 L 148 954 M 642 914 L 602 914 L 602 954"/>
  </g>
  <g fill="{brass}" stroke="{ink}" stroke-width="1.6">
    <circle cx="128" cy="116" r="5"/>
    <circle cx="622" cy="116" r="5"/>
    <circle cx="128" cy="934" r="5"/>
    <circle cx="622" cy="934" r="5"/>
  </g>'''

    # Top-left & bottom-right mirrored corner indices (100% vector paths, zero <text>!)
    rank_scale = 0.78 if rank_num == 10 else 0.92
    corner_tl = (
        f'<g transform="translate(56, 86)">'
        f'<path d="{rank_d}" transform="scale({rank_scale})" fill="{idx_color}"/>'
        f'<g transform="translate(0, 74)">{corner_pip}</g>'
        f'</g>'
    )
    corner_br = (
        f'<g transform="translate(694, 964) rotate(180)">'
        f'<path d="{rank_d}" transform="scale({rank_scale})" fill="{idx_color}"/>'
        f'<g transform="translate(0, 74)">{corner_pip}</g>'
        f'</g>'
    )

    pips_svg = []
    for px, py, inv in PIP_LAYOUTS[rank_num]:
        rot = " rotate(180)" if inv else ""
        pips_svg.append(f'  <g transform="translate({px}, {py}){rot}">{field_pip}</g>')

    return (
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        '<svg xmlns="http://www.w3.org/2000/svg" width="750" height="1050" viewBox="0 0 750 1050">\n'
        f'{frame}\n'
        f'  {corner_tl}\n'
        f'  {corner_br}\n'
        + "\n".join(pips_svg)
        + "\n</svg>\n"
    )


def assemble_master_9x6_svg(svg_dir: Path, out_svg: Path) -> None:
    """Assemble all 54 standalone card SVGs into a clean 9x6 master SVG (viewBox 0 0 6750 6300)."""
    card_w, card_h = 750.0, 1050.0
    cols, rows = 9, 6
    total_w = int(card_w * cols)
    total_h = int(card_h * rows)

    cells_out = []
    for idx, card_name in enumerate(deck_pipeline.CARD_NAMES):
        col = idx % cols
        row = idx // cols
        tx = col * card_w
        ty = row * card_h
        card_path = svg_dir / f"{card_name}.svg"
        if not card_path.exists():
            print(f"  [WARN] Missing {card_path}, leaving cell blank")
            continue
        raw = card_path.read_text(encoding="utf-8")
        # Extract viewBox to normalize scale into 750x1050 cell
        vb_m = re.search(r'viewBox\s*=\s*"([^"]+)"', raw)
        sw, sh = card_w, card_h
        vx, vy = 0.0, 0.0
        if vb_m:
            nums = [float(x) for x in re.findall(r"[-+]?(?:\d*\.\d+|\d+)", vb_m.group(1))]
            if len(nums) >= 4 and nums[2] > 0 and nums[3] > 0:
                vx, vy, sw, sh = nums[0], nums[1], nums[2], nums[3]
        sx = card_w / sw
        sy = card_h / sh

        # Strip outer <svg ...> and </svg>
        inner = re.sub(r'^[\s\S]*?<svg[^>]*>', '', raw, count=1)
        inner = re.sub(r'</svg>\s*$', '', inner, count=1)
        # Prefix local IDs to avoid collisions across cards
        inner = re.sub(r'\bid="([^"]+)"', lambda m: f'id="c{idx}_{m.group(1)}"', inner)
        inner = re.sub(r'url\(#([^)]+)\)', lambda m: f'url(#c{idx}_{m.group(1)})', inner)

        t_str = f"translate({tx:.2f},{ty:.2f}) scale({sx:.6f},{sy:.6f})"
        if vx != 0.0 or vy != 0.0:
            t_str += f" translate({-vx:.2f},{-vy:.2f})"
        cells_out.append(f'  <g id="card_{card_name}" transform="{t_str}">\n{inner}\n  </g>')

    master = (
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{total_w}" height="{total_h}" viewBox="0 0 {total_w} {total_h}">\n'
        + "\n".join(cells_out)
        + "\n</svg>\n"
    )
    out_svg.parent.mkdir(parents=True, exist_ok=True)
    out_svg.write_text(master, encoding="utf-8")
    print(f"[Steampunk Vector] Assembled 9x6 master SVG: {out_svg} ({out_svg.stat().st_size:,} B)")


def main():
    ap = argparse.ArgumentParser(description="Build consistency-locked Classic Victorian Steampunk vector deck.")
    ap.add_argument("--stage", choices=["red-anchor", "heroes", "spots", "compile", "all"], default="all")
    ap.add_argument("--workers", type=int, default=3)
    ap.add_argument("--format", choices=["emshz", "evecz"], default="evecz")
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args()

    out_dir = Path("assets/deck_cards/steampunk_vector")
    out_dir.mkdir(parents=True, exist_ok=True)
    (out_dir / "png").mkdir(exist_ok=True)
    (out_dir / "svg").mkdir(exist_ok=True)

    # Seed black anchor from our already-verified 2K Queen of Spades
    black_anchor = out_dir / "png" / "spades_12_queen.png"
    seed_queen = Path("assets/deck_cards/classic_victorian_steampunk_eatstrace/spades_12_queen_raw.png")
    if not black_anchor.exists() and seed_queen.exists():
        shutil.copy2(seed_queen, black_anchor)

    red_anchor = out_dir / "png" / "hearts_12_queen.png"
    api_key = deck_pipeline._load_gemini_api_key()

    if args.stage in ("red-anchor", "heroes", "all"):
        if not api_key:
            print("Error: GEMINI_API_KEY not found.")
            sys.exit(1)
        # Ensure black anchor is traced with the locked palette
        generate_hero_card("spades_12_queen", api_key, out_dir, black_anchor, red_anchor, force=args.force)
        # Generate Red Suit Anchor (Queen of Hearts) first so all red cards lock to it
        generate_hero_card("hearts_12_queen", api_key, out_dir, black_anchor, red_anchor, force=args.force)

    if args.stage in ("heroes", "all"):
        remaining = [c for c in HERO_CARDS if c not in ("spades_12_queen", "hearts_12_queen")]
        print(f"[Steampunk Vector] Generating & tracing {len(remaining)} remaining hero cards (workers={args.workers})...")
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.workers) as ex:
            futs = {
                ex.submit(generate_hero_card, c, api_key, out_dir, black_anchor, red_anchor, args.force): c
                for c in remaining
            }
            for f in concurrent.futures.as_completed(futs):
                name = futs[f]
                try:
                    ok = f.result()
                    if not ok:
                        print(f"  [FAIL] {name}")
                except Exception as e:
                    print(f"  [EXC] {name}: {e}")

    if args.stage in ("spots", "all"):
        print("[Steampunk Vector] Generating 36 deterministic Victorian Steampunk spot cards (2-10)...")
        for suit in ("spades", "hearts", "clubs", "diamonds"):
            for num in range(2, 11):
                card_name = f"{suit}_{num:02d}"
                svg_text = generate_spot_card_svg(suit, num)
                (out_dir / "svg" / f"{card_name}.svg").write_text(svg_text, encoding="utf-8")
        print("  -> Wrote 36 spot card SVGs.")

    if args.stage in ("compile", "all"):
        master_svg = Path("decks/steampunk_vector_svg.svg")
        assemble_master_9x6_svg(out_dir / "svg", master_svg)
        eats_out = Path("decks/steampunk_vector.eats")

        svg_text = master_svg.read_text(encoding="utf-8")
        rep = svg_to_evec.lint_svg(svg_text)
        c = rep["counts"]
        print(f"[Steampunk Vector] Master SVG lint: shapes={c['shapes']}, text={c['text']}, image={c['image']}")
        if args.format == "emshz":
            raw_bin = svg_to_evec.svg_to_emsh_bytes(svg_text, cols=9, rows=6)
            desc = "Classic Victorian Steampunk pre-tessellated GPU vector deck (EMSHZ)."
        else:
            raw_bin = svg_to_evec.svg_to_evec_bytes(svg_text)
            desc = "Classic Victorian Steampunk native binary vector deck (EVECZ)."
        comp = zlib.compress(raw_bin, level=9)
        b64 = base64.b64encode(comp).decode("ascii")
        eats_content = f'''# SolEngine Deck Recipe — Classic Victorian Steampunk (Vector)

sol.define_deck({{
    id: "steampunk_vector",
    name: "Victorian Steampunk (Vector)",
    author: "SolEngine / Nano Banana 3 + EatsTrace",
    description: "{desc}",
    version: 1
}})

deck_blob = """{b64}"""

sol.set_deck(deck_blob, {{
    format: "{args.format}",
    card_w: 360,
    card_h: 504,
    theme_id: "steampunk_vector"
}})
'''
        eats_out.write_text(eats_content, encoding="utf-8")
        print(f"[Steampunk Vector] Compiled {eats_out} ({args.format.upper()}: raw={len(raw_bin):,} B, compressed={len(comp):,} B)")


if __name__ == "__main__":
    main()

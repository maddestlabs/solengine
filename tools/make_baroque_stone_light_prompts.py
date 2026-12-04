#!/usr/bin/env python3
"""
tools/make_baroque_stone_light_prompts.py
=========================================
Generates comprehensive Gemini multimodal image-to-image prompts for all 54 cards
in the 'Baroque Stone Light' deck (monolithic zero-elevation pale limestone slab
with 3D protruding stone bas-relief, charcoal-obsidian Spades/Clubs, and deep
garnet-crimson Hearts/Diamonds).

Anchors each card 1:1 to:
1. Layout Anchor: assets/deck_cards/baroque_dark_ref/png/{card}.png (exact 5:7 geometry)
2. Style Anchor: Category-matched hero card in assets/deck_cards/baroque_stone_light/png/
   - Black Aces / Pips:  spades_01_ace.png
   - Black Courts:       spades_13_king.png
   - Red Courts:         hearts_12_queen.png
   - Red Pips / Aces:    diamonds_05.png
"""

import json
import os
import sys

sys.path.insert(0, 'tools')
from deck_pipeline import CARD_NAMES, RANK_LABELS, SUIT_SYMBOLS

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..')).replace('\\', '/')
DARK_REF_DIR = f"{ROOT}/assets/deck_cards/baroque_dark_ref/png"
STYLE_DIR = f"{ROOT}/assets/deck_cards/baroque_stone_light/png"

STYLE_ANCHORS = {
    'black_pip': f"{STYLE_DIR}/spades_01_ace.png",
    'black_court': f"{STYLE_DIR}/spades_13_king.png",
    'red_pip': f"{STYLE_DIR}/diamonds_05.png",
    'red_court': f"{STYLE_DIR}/hearts_12_queen.png",
}

prompts = []

for idx, name in enumerate(CARD_NAMES):
    parts = name.split('_')
    suit = parts[0]
    rank_key = '_'.join(parts[1:]) if len(parts) > 1 else parts[0]
    rank_label = RANK_LABELS.get(rank_key, rank_key.upper())
    suit_sym = SUIT_SYMBOLS.get(suit, suit)

    layout_ref = f"{DARK_REF_DIR}/{name}.png"
    is_red = suit in ('hearts', 'diamonds') or name == 'joker_red'
    is_court = any(k in name for k in ('jack', 'queen', 'king'))
    is_ace = '01_ace' in name
    is_joker = name.startswith('joker')

    if is_red and (is_court or is_joker):
        style_anchor = STYLE_ANCHORS['red_court']
    elif is_red:
        style_anchor = STYLE_ANCHORS['red_pip']
    elif is_court or is_joker:
        style_anchor = STYLE_ANCHORS['black_court']
    else:
        style_anchor = STYLE_ANCHORS['black_pip']

    material_block = (
        "MATERIAL & ELEVATION: The entire card surface is a single continuous slab of honed, pale cool-gray "
        "architectural limestone (#D2D6DC to #DCE0E5 with delicate fine mineral stone grain) at ZERO elevation. "
        "All baroque acanthus scrollwork, volutes, gothic spires, pip bezels, and sculpted figures protrude outward "
        "in crisp 3D bas-relief directly out of the zero-elevation stone slab, as if masterfully chiseled from one "
        "solid block of light gray stone. Raking top-left directional studio lighting casts realistic soft shadows "
        "and deep cool-gray ambient occlusion crevices (#656C75 to #8A929C) onto the flat zero-elevation stone face, "
        "with bright pale stone highlights (#EAEDF1 to #F6F8FA) on the raised ridges. "
        "STRICT MONOCHROME STONE DISCIPLINE: Use ONLY varying shades of cool/neutral gray stone for the card slab, "
        "filigree, and sculpted court figures. ZERO gold, ZERO brass, ZERO bronze, ZERO beige, ZERO warm sepia, ZERO skin tones."
    )

    if is_red:
        if suit == 'diamonds':
            pip_finish = "faceted deep-crimson garnet stone inlays (#6E0B17 to #A31526) set into crisp protruding gray stone bezels"
        elif suit == 'hearts':
            pip_finish = "sculpted deep blood-garnet / crimson stone inlays (#6E0B17 to #A31526) with subtle domed specular highlights"
        else:
            pip_finish = "deep blood-garnet crimson stone inlay accents (#6E0B17 to #A31526)"

        suit_rules = (
            f"DEEP CRIMSON RED SUIT REQUIREMENT (SOLITAIRE PLAYABILITY): This is a RED card ({rank_label} of {suit.capitalize()}). "
            f"All suit symbols use {pip_finish}. "
            f"The corner rank '{rank_label}' and corner {suit_sym} pip (top-left and inverted bottom-right) MUST be cleanly "
            f"incised into the zero-elevation stone slab in unmistakable deep crimson red (#7A0E1B to #9E1424)."
        )
        if is_court:
            suit_rules += (
                " The recessed oval cameo backing behind the pale gray sculpted stone court bust is a deep matte "
                "blood-crimson stone inlay (#6E0B17) with small crimson crown and bodice accents."
            )
    else:
        suit_rules = (
            f"CARVED BASALT BLACK SUIT REQUIREMENT (SOLITAIRE PLAYABILITY): This is a BLACK card ({rank_label} of {suit.capitalize()}). "
            f"All primary {suit.capitalize()} pips and emblems are sculpted in very dark matte basalt / carved obsidian "
            f"(#121417 to #22262C) with fine dark-on-dark internal relief framed by raised pale gray stone bevels. "
            f"The corner rank '{rank_label}' and corner {suit_sym} pip (top-left and inverted bottom-right) MUST be cleanly "
            f"incised into the zero-elevation stone slab in solid very dark charcoal-black (#121417)."
        )
        if is_court:
            suit_rules += (
                " The recessed oval cameo backing behind the pale gray sculpted stone court bust is a deep matte "
                "charcoal-basalt stone inlay (#16191E) with small dark basalt crown and armor accents."
            )

    if is_ace:
        composition = (
            f"Full-bleed 5:7 playing card face texture for the Ace of {suit.capitalize()} in Baroque Stone Light style. "
            f"Translate the exact symmetrical baroque acanthus cartouche, filigree layout, and grand central {suit.capitalize()} "
            f"emblem of the first reference image ({layout_ref}) into monolithic light gray carved stone 3D bas-relief."
        )
    elif is_court:
        figure = rank_key.replace('_', ' ').split()[-1].capitalize()
        composition = (
            f"Full-bleed 5:7 playing card face texture for the {figure} of {suit.capitalize()} in Baroque Stone Light style. "
            f"Translate the exact double-headed symmetrical Baroque sculpted {figure} portrait, oval acanthus cartouche, "
            f"crown, regalia, and layout of the first reference image ({layout_ref}) into monolithic light gray carved stone 3D bas-relief."
        )
    elif is_joker:
        accent = "deep garnet-crimson" if is_red else "very dark basalt-obsidian"
        composition = (
            f"Full-bleed 5:7 playing card face texture for the {rank_label} in Baroque Stone Light style. "
            f"Translate the exact carved Venetian Baroque jester mask, jester collar, and oval filigree crest of the first "
            f"reference image ({layout_ref}) into monolithic light gray carved stone 3D bas-relief with {accent} accents "
            f"and cleanly incised vertical 'JOKER' corner lettering."
        )
    else:
        composition = (
            f"Full-bleed 5:7 playing card face texture for the {rank_label} of {suit.capitalize()} in Baroque Stone Light style. "
            f"Translate the exact pip count ({rank_label}), exact pip arrangement, baroque/gothic filigree lattice, and corner "
            f"index placement of the first reference image ({layout_ref}) into monolithic light gray carved stone 3D bas-relief."
        )

    prompt = (
        f"{composition} "
        f"STYLE REFERENCE CONDITIONING: Match the exact stone material, zero-elevation pale limestone slab, 3D bas-relief "
        f"depth, top-left raking studio lighting, and cool gray + deep suit color palette of the second reference image ({style_anchor}). "
        f"{material_block} "
        f"{suit_rules} "
        f"DIMENSIONS, CENTERING & FULL BLEED: Flat 2D orthographic top-down digital playing card face graphic texture blitted edge-to-edge "
        f"on a 5:7 portrait canvas. The 4 outer pixel borders of the image ARE the physical perimeter of the stone card. "
        f"SYMMETRY & SAFE-ZONE MARGINS (CRITICAL): Center the central cartouche/filigree dead-center horizontally and vertically "
        f"with generous, equal (~6-8%) flat Z=0 limestone margins on BOTH the left and right edges so no scroll, rosette, or spire "
        f"ever crowds the card perimeter. Place the top-left and inverted bottom-right corner indices at strictly equal, symmetric "
        f"insets (~5% from left/right edges, ~4% from top/bottom edges) so the bottom-right index never crowds the right border. "
        f"STRICT PROHIBITIONS: NO tabletop, NO background surface, NO external drop shadow, NO perspective tilt, "
        f"NO rounded-corner cutouts or white corner slivers, NO border margins, NO padding, NO warm/gold/brass tones."
    )

    prompts.append({
        'index': idx,
        'card_name': name,
        'suit': suit,
        'rank': rank_label,
        'layout_ref': layout_ref,
        'style_anchor': style_anchor,
        'prompt': prompt,
    })

os.makedirs('assets', exist_ok=True)
manifest_path = 'assets/baroque_stone_light_prompts.json'
with open(manifest_path, 'w', encoding='utf-8') as f:
    json.dump(prompts, f, indent=2)

subsets = {
    'court_and_aces': [p for p in prompts if any(k in p['card_name'] for k in ('jack', 'queen', 'king', '01_ace'))],
    'spades': [p for p in prompts if p['card_name'].startswith('spades')],
    'hearts': [p for p in prompts if p['card_name'].startswith('hearts')],
    'clubs': [p for p in prompts if p['card_name'].startswith('clubs')],
    'diamonds': [p for p in prompts if p['card_name'].startswith('diamonds')],
    'jokers': [p for p in prompts if p['card_name'].startswith('joker')],
}
for sub_name, sub_list in subsets.items():
    sub_path = f'assets/baroque_stone_light_{sub_name}.json'
    with open(sub_path, 'w', encoding='utf-8') as f:
        json.dump(sub_list, f, indent=2)

print(f"Generated {len(prompts)} prompts in {manifest_path} (+ {len(subsets)} subsets)")

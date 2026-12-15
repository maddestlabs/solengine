#!/usr/bin/env python3
"""
tools/assemble_papercraft_deck.py
=================================
Assembles the 54-card Layered Cut-Paper Diorama / Kirigami ('Papercraft') deck:
1. Extracts the 4 stepped 3-tier kirigami suit pip medallions (Spades, Hearts, Clubs
   from raw/suit_pips_sheet.png; Diamonds from raw/diamonds_05_ref.png) with soft
   studio drop shadows preserved via local background-plane separation.
2. Extracts the 4 crisp solid cut-paper corner suit pips from the top-left of each Ace.
3. Builds a clean 5:7 (864x1210) warm ivory cotton-rag spot-card base preserving the
   authentic layered cream kirigami inner frame from raw/diamonds_05_ref.png.
4. Deterministically composites all 36 spot cards (2..10 across all 4 suits) with
   standard 5:7 solitaire pip layouts and raised cut-paper serif corner indices.
5. Normalizes all 18 AI hero cards (4 Aces, 12 Courts, 2 Jokers) from 3:4 (864x1152)
   onto exact 5:7 (864x1210) via seamless gradient-matched cotton rag extension,
   applies surgical 180-degree corner index mirroring where needed (hearts_11_jack,
   joker_black, spades_13_king), and harmonizes border luminance across all 54 cards.
6. Downsamples cleanly to 360x504, writes assets/deck_cards/papercraft/png/*.png,
   assembles decks/papercraft.png (3240x3024 9x6 master sheet), removes any stale
   decks/papercraft.bin cache, and packages decks/papercraft.eats.
"""

import argparse
import os
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from deck_pipeline import CARD_NAMES
from package_deck_eats import package_png_deck

TARGET_W, TARGET_H = 360, 504
WORK_W, WORK_H = 864, 1210  # Exact 5:7 ratio matching 864px raw width (864 * 7 / 5 = 1209.6)
COLS, ROWS = 9, 6

# Warm ivory cotton rag target border color
TARGET_PAPER_RGB = np.array([239.0, 234.0, 223.0], dtype=np.float32)

# Suit colors matching the approved pilot cards
RED_INK_RGB = (196, 28, 42)     # Vivid crimson-vermilion cardstock (#C41C2A)
BLACK_INK_RGB = (29, 31, 35)    # Deep ink-charcoal cardstock (#1D1F23)

HERO_CARDS = {
    "spades_01_ace", "hearts_01_ace", "clubs_01_ace", "diamonds_01_ace",
    "spades_11_jack", "spades_12_queen", "spades_13_king",
    "hearts_11_jack", "hearts_12_queen", "hearts_13_king",
    "clubs_11_jack", "clubs_12_queen", "clubs_13_king",
    "diamonds_11_jack", "diamonds_12_queen", "diamonds_13_king",
    "joker_black", "joker_red",
}

# Cards whose bottom-right corner index should be cleanly mirrored 180 deg from top-left
MIRROR_BR_CARDS = {
    "hearts_11_jack": (0.0, 0.0, 0.175, 0.305),
    "spades_13_king": (0.0, 0.0, 0.175, 0.305),
    "joker_black":    (0.0, 0.0, 0.145, 0.485),
}

# Standard 5:7 spot pip positions in 360x504 space: (x, y, inverted)
PIP_LAYOUTS_360 = {
    2:  [(180, 130, False), (180, 374, True)],
    3:  [(180, 122, False), (180, 252, False), (180, 382, True)],
    4:  [(126, 130, False), (234, 130, False), (126, 374, True), (234, 374, True)],
    5:  [(126, 130, False), (234, 130, False), (180, 252, False), (126, 374, True), (234, 374, True)],
    6:  [(126, 126, False), (234, 126, False), (126, 252, False), (234, 252, False), (126, 378, True), (234, 378, True)],
    7:  [(126, 120, False), (234, 120, False), (180, 186, False), (126, 252, False), (234, 252, False), (126, 384, True), (234, 384, True)],
    8:  [(126, 120, False), (234, 120, False), (180, 186, False), (126, 252, False), (234, 252, False), (180, 318, True), (126, 384, True), (234, 384, True)],
    9:  [(126, 114, False), (234, 114, False), (126, 206, False), (234, 206, False), (180, 252, False), (126, 298, True), (234, 298, True), (126, 390, True), (234, 390, True)],
    10: [(126, 114, False), (234, 114, False), (180, 160, False), (126, 206, False), (234, 206, False), (126, 298, True), (234, 298, True), (180, 344, True), (126, 390, True), (234, 390, True)],
}

# Pip target height (in 864x1210 working space) by rank
PIP_HEIGHT_WORK = {
    2: 205, 3: 195, 4: 195, 5: 192,
    6: 185, 7: 178, 8: 175, 9: 162, 10: 158,
}


def fit_bg_plane(rgb: np.ndarray, border_frac: float = 0.04) -> np.ndarray:
    """Fit a smooth linear RGB background plane (a*x + b*y + c) to the outer border pixels."""
    h, w, _ = rgb.shape
    bw = max(8, int(w * border_frac))
    bh = max(8, int(h * border_frac))
    ys, xs = np.mgrid[0:h, 0:w]
    mask = np.zeros((h, w), dtype=bool)
    mask[:bh, :] = True
    mask[-bh:, :] = True
    mask[:, :bw] = True
    mask[:, -bw:] = True

    x_s = xs[mask].astype(np.float64) / w
    y_s = ys[mask].astype(np.float64) / h
    A = np.stack([x_s, y_s, np.ones_like(x_s)], axis=1)

    plane = np.empty((h, w, 3), dtype=np.float32)
    xn = xs.astype(np.float64) / w
    yn = ys.astype(np.float64) / h
    for ch in range(3):
        vals = rgb[:, :, ch][mask].astype(np.float64)
        # Robust IRLS: drop outliers (e.g. corner indices)
        med = np.median(vals)
        keep = np.abs(vals - med) < 25.0
        if keep.sum() < 50:
            keep = np.ones_like(vals, dtype=bool)
        coef, _, _, _ = np.linalg.lstsq(A[keep], vals[keep], rcond=None)
        plane[:, :, ch] = (coef[0] * xn + coef[1] * yn + coef[2]).astype(np.float32)
    return plane


def sample_rag_grain(rgb: np.ndarray) -> np.ndarray:
    """Extract a zero-mean fine cotton rag paper grain tile from quiet TR/BL corners."""
    h, w, _ = rgb.shape
    p1 = rgb[int(h * 0.02):int(h * 0.13), int(w * 0.84):int(w * 0.97)].astype(np.float32)
    p2 = rgb[int(h * 0.87):int(h * 0.98), int(w * 0.03):int(w * 0.16)].astype(np.float32)
    patch = p1 if np.std(p1) <= np.std(p2) else p2
    # Remove any linear gradient inside the patch
    plane = fit_bg_plane(patch, border_frac=0.25)
    grain = patch - plane
    # 2x2 mirror tile for seamless tiling
    mh = np.concatenate([grain, grain[:, ::-1, :]], axis=1)
    mhv = np.concatenate([mh, mh[::-1, :, :]], axis=0)
    return mhv


def tile_grain(grain_tile: np.ndarray, width: int, height: int) -> np.ndarray:
    th, tw, _ = grain_tile.shape
    ry = (height // th) + 2
    rx = (width // tw) + 2
    return np.tile(grain_tile, (ry, rx, 1))[:height, :width, :]


def make_cotton_canvas(width: int, height: int, src_rgb: np.ndarray) -> np.ndarray:
    """Build a seamless warm-ivory cotton rag canvas matching src_rgb's lighting gradient."""
    h, w, _ = src_rgb.shape
    c_tl = np.median(src_rgb[int(h * 0.015):int(h * 0.055), int(w * 0.25):int(w * 0.45)].reshape(-1, 3), axis=0)
    c_tr = np.median(src_rgb[int(h * 0.02):int(h * 0.12), int(w * 0.85):int(w * 0.97)].reshape(-1, 3), axis=0)
    c_bl = np.median(src_rgb[int(h * 0.88):int(h * 0.98), int(w * 0.03):int(w * 0.15)].reshape(-1, 3), axis=0)
    c_br = np.median(src_rgb[int(h * 0.945):int(h * 0.985), int(w * 0.55):int(w * 0.75)].reshape(-1, 3), axis=0)

    u = np.linspace(0.0, 1.0, width, dtype=np.float32)[None, :, None]
    v = np.linspace(0.0, 1.0, height, dtype=np.float32)[:, None, None]
    grad = (c_tl * (1.0 - u) + c_tr * u) * (1.0 - v) + (c_bl * (1.0 - u) + c_br * u) * v
    grain = tile_grain(sample_rag_grain(src_rgb), width, height)
    return np.clip(grad + grain, 0, 255).astype(np.float32)


def extend_to_5_7(src_rgb: np.ndarray) -> np.ndarray:
    """
    Extend an 864x1152 (3:4) hero card to exact 5:7 (864x1210) by adding ~29px
    of seamless gradient-matched cotton rag stock top and bottom (zero distortion).
    """
    h, w, _ = src_rgb.shape
    if (w, h) == (WORK_W, WORK_H):
        return src_rgb.astype(np.float32)
    if w != WORK_W:
        scale = WORK_W / float(w)
        nh = int(round(h * scale))
        src_rgb = np.array(Image.fromarray(src_rgb).resize((WORK_W, nh), Image.Resampling.LANCZOS))
        h, w, _ = src_rgb.shape

    canvas = make_cotton_canvas(WORK_W, WORK_H, src_rgb)
    pad_top = (WORK_H - h) // 2
    if pad_top < 0:
        crop_top = (-pad_top)
        return src_rgb[crop_top:crop_top + WORK_H, :WORK_W, :].astype(np.float32)

    # Feather top and bottom 10px smoothly into the extended rag margin
    feather = 10
    alpha = np.ones((h, w, 1), dtype=np.float32)
    ramp = np.linspace(0.0, 1.0, feather, dtype=np.float32)[:, None, None]
    alpha[:feather, :, :] = ramp
    alpha[-feather:, :, :] = ramp[::-1]

    roi = canvas[pad_top:pad_top + h, :, :]
    canvas[pad_top:pad_top + h, :, :] = src_rgb.astype(np.float32) * alpha + roi * (1.0 - alpha)
    return canvas


def mirror_br_index_from_tl(card_f: np.ndarray, box_frac: tuple) -> np.ndarray:
    """
    Replace the bottom-right corner index with a cleanly 180-degree rotated copy
    of the top-left corner index, preserving cotton rag grain seamlessly.
    """
    h, w, _ = card_f.shape
    x0 = int(round(box_frac[0] * w))
    y0 = int(round(box_frac[1] * h))
    x1 = int(round(box_frac[2] * w))
    y1 = int(round(box_frac[3] * h))

    out = card_f.copy()
    bg_plane = fit_bg_plane(card_f, border_frac=0.03)
    grain = tile_grain(sample_rag_grain(card_f), w, h)

    # Clear the old bottom-right index zone to clean local rag paper
    bx0, by0, bx1, by1 = w - x1, h - y1, w - x0, h - y0
    # Slightly expand clear box inward by 6px to remove any residual shadow
    cx0 = max(0, bx0 - 6)
    cy0 = max(0, by0 - 6)
    out[cy0:by1, cx0:bx1, :] = np.clip(bg_plane[cy0:by1, cx0:bx1, :] + grain[cy0:by1, cx0:bx1, :], 0, 255)

    # Extract TL patch and separate ink/shadow from TL local paper plane
    tl_patch = card_f[y0:y1, x0:x1, :]
    tl_bg = bg_plane[y0:y1, x0:x1, :]
    br_bg = bg_plane[by0:by1, bx0:bx1, :]

    # Rotate TL patch and its local bg 180 degrees
    rot_patch = tl_patch[::-1, ::-1, :]
    rot_bg = tl_bg[::-1, ::-1, :]

    # Transfer color delta smoothly (adapting to BR background illumination)
    diff = np.linalg.norm(rot_patch - rot_bg, axis=2)
    # Soft feather mask: 0 for pure paper, 1 for ink + drop shadow
    mask = np.clip((diff - 6.0) / 14.0, 0.0, 1.0)
    # Soften mask edges slightly
    mask_im = Image.fromarray((mask * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(radius=1.0))
    mask = (np.array(mask_im, dtype=np.float32) / 255.0)[:, :, None]

    # Multiplicative transfer preserves rag texture under shadows & keeps ink crisp
    ratio = np.clip(rot_patch / np.maximum(rot_bg, 1.0), 0.0, 1.25)
    transferred = np.clip(out[by0:by1, bx0:bx1, :] * ratio, 0, 255)
    # For saturated ink (high diff), use exact color from rot_patch adjusted for bg shift
    ink_mask = np.clip((diff - 35.0) / 25.0, 0.0, 1.0)[:, :, None]
    blended_fg = rot_patch * ink_mask + transferred * (1.0 - ink_mask)

    out[by0:by1, bx0:bx1, :] = blended_fg * mask + out[by0:by1, bx0:bx1, :] * (1.0 - mask)
    return out


def harmonize_paper_tone(card_f: np.ndarray) -> np.ndarray:
    """Subtly normalize the quiet outer cotton-rag border RGB to TARGET_PAPER_RGB."""
    h, w, _ = card_f.shape
    p_tr = card_f[int(h * 0.02):int(h * 0.10), int(w * 0.86):int(w * 0.97)].reshape(-1, 3)
    p_bl = card_f[int(h * 0.90):int(h * 0.98), int(w * 0.03):int(w * 0.14)].reshape(-1, 3)
    cur = np.median(np.concatenate([p_tr, p_bl], axis=0), axis=0)
    # Gentle white-balance / exposure gain capped to avoid clipping
    gain = np.clip(TARGET_PAPER_RGB / np.maximum(cur, 1.0), 0.92, 1.08)
    return np.clip(card_f * gain[None, None, :], 0, 255)


def extract_medallion(rgb: np.ndarray, bg_plane: np.ndarray, crop_box: tuple) -> dict:
    """
    Extract a kirigami pip medallion from `rgb[y0:y1, x0:x1]` with both:
      - `rgb`: foreground colors
      - `fg_alpha`: hard-ish anti-aliased opacity for solid paper layers
      - `shadow_mult`: multiplicative shadow field (<=1.0) preserving soft studio shadows
      - `core_h`: vertical height of the crisp pip silhouette (excluding shadow tail)
    """
    x0, y0, x1, y1 = crop_box
    patch = rgb[y0:y1, x0:x1, :].astype(np.float32)
    bg = bg_plane[y0:y1, x0:x1, :].astype(np.float32)

    diff = np.linalg.norm(patch - bg, axis=2)
    # Chromaticity difference distinguishes colored paper (red/charcoal/teal/gold) from neutral shadow
    p_luma = patch.mean(axis=2, keepdims=True)
    b_luma = bg.mean(axis=2, keepdims=True)
    p_chroma = patch - p_luma
    b_chroma = bg - b_luma
    chroma_diff = np.linalg.norm(p_chroma - b_chroma, axis=2)

    # Core silhouette = high total diff OR noticeable chroma diff (includes interior cream/gold inlay!)
    # Find tight bounding box of the core silhouette (diff > 55)
    core = (diff > 55.0)
    ys, xs = np.where(core)
    cy0, cy1 = int(ys.min()), int(ys.max())
    cx0, cx1 = int(xs.min()), int(xs.max())
    core_h = cy1 - cy0 + 1
    core_w = cx1 - cx0 + 1

    # Pad symmetrically around core center so rotation/centering lands dead-on
    pad = max(24, int(max(core_w, core_h) * 0.14))
    px0 = max(0, cx0 - pad)
    py0 = max(0, cy0 - pad)
    px1 = min(patch.shape[1], cx1 + pad + 1)
    py1 = min(patch.shape[0], cy1 + pad + 1)

    p = patch[py0:py1, px0:px1, :]
    b = bg[py0:py1, px0:px1, :]
    d = diff[py0:py1, px0:px1]

    # Build a filled core mask (so interior cream filigree stays 100% opaque foreground!)
    # Flood-fill outside from corners of the padded box where d < 32
    ph, pw = d.shape
    outside = np.zeros((ph, pw), dtype=bool)
    bg_like = d < 32.0
    stack = []
    for sx in range(pw):
        if bg_like[0, sx]:
            outside[0, sx] = True
            stack.append((0, sx))
        if bg_like[ph - 1, sx]:
            outside[ph - 1, sx] = True
            stack.append((ph - 1, sx))
    for sy in range(ph):
        if bg_like[sy, 0]:
            outside[sy, 0] = True
            stack.append((sy, 0))
        if bg_like[sy, pw - 1]:
            outside[sy, pw - 1] = True
            stack.append((sy, pw - 1))
    while stack:
        sy, sx = stack.pop()
        for ny, nx in ((sy - 1, sx), (sy + 1, sx), (sy, sx - 1), (sy, sx + 1)):
            if 0 <= ny < ph and 0 <= nx < pw and not outside[ny, nx] and bg_like[ny, nx]:
                outside[ny, nx] = True
                stack.append((ny, nx))

    inside = ~outside
    # Smooth anti-aliased foreground alpha for the pip itself
    fg_alpha = inside.astype(np.float32)
    fg_alpha = np.array(
        Image.fromarray((fg_alpha * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(radius=0.8)),
        dtype=np.float32,
    ) / 255.0

    # Multiplicative shadow field outside the pip
    ratio = np.clip(p / np.maximum(b, 1.0), 0.35, 1.0)
    # Fade shadow cleanly to 1.0 near patch edges so zero rectangular seams appear
    edge_fade = np.ones((ph, pw), dtype=np.float32)
    ef = min(14, pad // 2)
    if ef > 1:
        r = np.linspace(0.0, 1.0, ef, dtype=np.float32)
        edge_fade[:ef, :] *= r[:, None]
        edge_fade[-ef:, :] *= r[::-1, None]
        edge_fade[:, :ef] *= r[None, :]
        edge_fade[:, -ef:] *= r[None, ::-1]
    # Also suppress tiny paper-grain noise in shadow region (only darken where luma drop > 4)
    luma_drop = np.clip((b.mean(axis=2) - p.mean(axis=2) - 4.0) / 10.0, 0.0, 1.0)
    sh_weight = (edge_fade * luma_drop)[:, :, None]
    shadow_mult = 1.0 - (1.0 - ratio) * sh_weight

    # Core center relative to extracted patch
    center_x = (cx0 + cx1) * 0.5 - px0
    center_y = (cy0 + cy1) * 0.5 - py0

    return {
        "rgb": p,
        "fg_alpha": fg_alpha,
        "shadow_mult": shadow_mult,
        "core_h": float(core_h),
        "core_w": float(core_w),
        "cx": center_x,
        "cy": center_y,
    }


def composite_medallion(canvas: np.ndarray, med: dict, cx: float, cy: float, target_h: float, invert: bool = False):
    """Composite a kirigami pip medallion onto `canvas` centered at (cx, cy) with height `target_h`."""
    scale = target_h / med["core_h"]
    src_rgb = med["rgb"]
    src_a = med["fg_alpha"]
    src_sh = med["shadow_mult"]
    mcx, mcy = med["cx"], med["cy"]
    mh, mw = src_a.shape

    if invert:
        src_rgb = src_rgb[::-1, ::-1, :]
        src_a = src_a[::-1, ::-1]
        src_sh = src_sh[::-1, ::-1, :]
        mcx = mw - 1 - mcx
        mcy = mh - 1 - mcy

    nw = max(4, int(round(mw * scale)))
    nh = max(4, int(round(mh * scale)))

    rgb_r = np.array(Image.fromarray(np.clip(src_rgb, 0, 255).astype(np.uint8)).resize((nw, nh), Image.Resampling.LANCZOS), dtype=np.float32)
    a_r = np.array(Image.fromarray(np.clip(src_a * 255, 0, 255).astype(np.uint8)).resize((nw, nh), Image.Resampling.LANCZOS), dtype=np.float32) / 255.0
    sh_r = np.array(Image.fromarray(np.clip(src_sh * 255, 0, 255).astype(np.uint8)).resize((nw, nh), Image.Resampling.LANCZOS), dtype=np.float32) / 255.0

    # Placement top-left so medallion core center lands at (cx, cy)
    x0 = int(round(cx - mcx * scale))
    y0 = int(round(cy - mcy * scale))
    x1, y1 = x0 + nw, y0 + nh

    ch, cw, _ = canvas.shape
    sx0, sy0 = max(0, -x0), max(0, -y0)
    dx0, dy0 = max(0, x0), max(0, y0)
    dx1, dy1 = min(cw, x1), min(ch, y1)
    sx1, sy1 = sx0 + (dx1 - dx0), sy0 + (dy1 - dy0)
    if dx1 <= dx0 or dy1 <= dy0:
        return

    roi = canvas[dy0:dy1, dx0:dx1, :]
    sh_crop = sh_r[sy0:sy1, sx0:sx1, :]
    a_crop = a_r[sy0:sy1, sx0:sx1, None]
    fg_crop = rgb_r[sy0:sy1, sx0:sx1, :]

    # 1. Multiply soft drop shadow onto canvas
    shadowed = roi * sh_crop
    # 2. Alpha-blend solid kirigami pip over shadowed canvas
    canvas[dy0:dy1, dx0:dx1, :] = fg_crop * a_crop + shadowed * (1.0 - a_crop)


def build_spot_base_template(d5_rgb: np.ndarray) -> np.ndarray:
    """
    Create a clean 864x1210 (5:7) spot card base template from raw/diamonds_05_ref.png:
    keeps the authentic layered cream kirigami inner frame while cleanly clearing the
    5 diamond pips and corner indices with matching cotton rag texture.
    """
    base = extend_to_5_7(d5_rgb)
    h, w, _ = base.shape
    clean_rag = make_cotton_canvas(w, h, d5_rgb)

    # Build a feathered clear mask for interior + corner index zones so zero seams appear
    clear_mask = np.zeros((h, w), dtype=np.float32)
    clear_mask[210:1000, 190:674] = 1.0
    clear_mask[0:370, 0:144] = 1.0
    clear_mask[h - 370:h, w - 144:w] = 1.0
    # Match clean_rag local plane to base's actual plane for invisible feathering
    base_plane = fit_bg_plane(base, border_frac=0.03)
    rag_plane = fit_bg_plane(clean_rag, border_frac=0.03)
    matched_rag = np.clip(clean_rag + (base_plane - rag_plane), 0, 255)
    # Feather mask edges by 8px
    fm = np.array(
        Image.fromarray((clear_mask * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(radius=6.0)),
        dtype=np.float32,
    ) / 255.0
    # Keep outer edges of the corner zones 100% cleared (don't fade at image border)
    fm[0:355, 0:132] = 1.0
    fm[h - 355:h, w - 132:w] = 1.0
    fm[222:988, 202:662] = 1.0
    base = matched_rag * fm[:, :, None] + base * (1.0 - fm[:, :, None])

    return harmonize_paper_tone(base)


def extract_corner_pip(ace_rgb: np.ndarray) -> dict:
    """Extract the crisp solid cut-paper mini suit pip from the top-left of an Ace card."""
    h, w, _ = ace_rgb.shape
    bg = fit_bg_plane(ace_rgb, border_frac=0.03)
    # Corner suit pip sits below the "A" in x=0.01..0.14, y=0.14..0.26
    crop = (int(w * 0.01), int(h * 0.145), int(w * 0.14), int(h * 0.255))
    return extract_medallion(ace_rgb, bg, crop)


def stamp_cut_paper_index(canvas: np.ndarray, rank_str: str, suit_pip: dict, color_rgb: tuple, font_path: str):
    """
    Stamp crisp raised cut-paper serif rank numeral + authentic cut-paper mini suit pip
    in the top-left corner and rotated 180-degrees in the bottom-right corner.
    """
    h, w, _ = canvas.shape
    # Render on a local RGBA patch for the rank numeral with subtle paper grain + top-left raking shadow
    pw, ph = 156, 170
    font_size = 112 if rank_str != "10" else 92
    font = ImageFont.truetype(font_path, font_size)

    mask_im = Image.new("L", (pw, ph), 0)
    draw = ImageDraw.Draw(mask_im)
    if rank_str == "10":
        # Tight, balanced kerning for "10" so it sits neatly in the narrow corner margin
        b1 = draw.textbbox((0, 0), "1", font=font)
        b0 = draw.textbbox((0, 0), "0", font=font)
        w1 = b1[2] - b1[0]
        w0 = b0[2] - b0[0]
        gap = -6
        total_w = w1 + w0 + gap
        sx = (pw - total_w) // 2
        sy = 24
        draw.text((sx - b1[0], sy - b1[1]), "1", fill=255, font=font)
        draw.text((sx + w1 + gap - b0[0], sy - b0[1]), "0", fill=255, font=font)
    else:
        bb = draw.textbbox((0, 0), rank_str, font=font)
        tw = bb[2] - bb[0]
        sx = (pw - tw) // 2 - bb[0]
        sy = 24 - bb[1]
        draw.text((sx, sy), rank_str, fill=255, font=font)

    # Create subtle cut-paper drop shadow (offset +5px X, +6px Y, soft Gaussian blur)
    sh_im = Image.new("L", (pw, ph), 0)
    sh_im.paste(mask_im, (5, 6))
    sh_im = sh_im.filter(ImageFilter.GaussianBlur(radius=3.8))
    sh_arr = np.array(sh_im, dtype=np.float32) / 255.0

    fg_arr = np.array(mask_im, dtype=np.float32) / 255.0
    # Subtle top-left paper bevel highlight (+1px) and paper micro-grain
    rng = np.random.default_rng(42)
    grain = rng.normal(0.0, 2.2, (ph, pw, 3)).astype(np.float32)
    ink_layer = np.clip(np.array(color_rgb, dtype=np.float32)[None, None, :] + grain, 0, 255)

    cx_tl, cy_tl = 74, 114
    pip_cy_tl = 228
    pip_h = 82.0

    def _apply_numeral(dst: np.ndarray, cx: int, cy: int, invert: bool):
        a = fg_arr[::-1, ::-1] if invert else fg_arr
        s = sh_arr[::-1, ::-1] if invert else sh_arr
        ink = ink_layer[::-1, ::-1, :] if invert else ink_layer
        x0 = cx - pw // 2
        y0 = cy - ph // 2
        x1, y1 = x0 + pw, y0 + ph
        sx0, sy0 = max(0, -x0), max(0, -y0)
        dx0, dy0 = max(0, x0), max(0, y0)
        dx1, dy1 = min(w, x1), min(h, y1)
        sx1, sy1 = sx0 + (dx1 - dx0), sy0 + (dy1 - dy0)
        roi = dst[dy0:dy1, dx0:dx1, :]
        # Apply soft multiplicative studio shadow
        sh_m = 1.0 - 0.30 * s[sy0:sy1, sx0:sx1, None]
        shadowed = roi * sh_m
        # Composite raised cut-paper ink
        ac = a[sy0:sy1, sx0:sx1, None]
        dst[dy0:dy1, dx0:dx1, :] = ink[sy0:sy1, sx0:sx1, :] * ac + shadowed * (1.0 - ac)

    # Top-left upright
    _apply_numeral(canvas, cx_tl, cy_tl, invert=False)
    composite_medallion(canvas, suit_pip, cx_tl, pip_cy_tl, target_h=pip_h, invert=False)

    # Bottom-right 180-degree mirrored
    _apply_numeral(canvas, w - cx_tl, h - cy_tl, invert=True)
    composite_medallion(canvas, suit_pip, w - cx_tl, h - pip_cy_tl, target_h=pip_h, invert=True)


def main():
    parser = argparse.ArgumentParser(description="Assemble the 54-card Papercraft Kirigami deck.")
    parser.add_argument("--raw-dir", default="assets/deck_cards/papercraft/raw")
    parser.add_argument("--out-cards-dir", default="assets/deck_cards/papercraft/png")
    parser.add_argument("--out-sheet", default="decks/papercraft.png")
    parser.add_argument("--out-eats", default="decks/papercraft.eats")
    parser.add_argument("--preview-out", default="")
    args = parser.parse_args()

    os.makedirs(args.out_cards_dir, exist_ok=True)
    font_path = r"C:\Windows\Fonts\georgiab.ttf"
    if not os.path.exists(font_path):
        font_path = r"C:\Windows\Fonts\timesbd.ttf"

    print("[Papercraft] Loading master pip medallions & spot template...")
    pips_sheet = np.array(Image.open(os.path.join(args.raw_dir, "suit_pips_sheet.png")).convert("RGB"))
    pips_bg = fit_bg_plane(pips_sheet, border_frac=0.05)
    sw = pips_sheet.shape[1]
    sh = pips_sheet.shape[0]

    d5_rgb = np.array(Image.open(os.path.join(args.raw_dir, "diamonds_05_ref.png")).convert("RGB"))
    d5_bg = fit_bg_plane(d5_rgb, border_frac=0.03)

    medallions = {
        "spades":   extract_medallion(pips_sheet, pips_bg, (0, 0, sw // 3, sh)),
        "hearts":   extract_medallion(pips_sheet, pips_bg, (sw // 3, 0, (2 * sw) // 3, sh)),
        "clubs":    extract_medallion(pips_sheet, pips_bg, ((2 * sw) // 3, 0, sw, sh)),
        "diamonds": extract_medallion(d5_rgb, d5_bg, (318, 438, 546, 706)),
    }
    for s, m in medallions.items():
        print(f"  medallion {s:8s}: core={m['core_w']:.0f}x{m['core_h']:.0f}, patch={m['rgb'].shape[1]}x{m['rgb'].shape[0]}")

    corner_pips = {}
    for suit in ("spades", "hearts", "clubs", "diamonds"):
        ace_rgb = np.array(Image.open(os.path.join(args.raw_dir, f"{suit}_01_ace.png")).convert("RGB"))
        corner_pips[suit] = extract_corner_pip(ace_rgb)

    spot_base = build_spot_base_template(d5_rgb)

    sheet = Image.new("RGB", (COLS * TARGET_W, ROWS * TARGET_H), (239, 234, 223))

    for idx, card_name in enumerate(CARD_NAMES):
        if card_name in HERO_CARDS:
            src_path = os.path.join(args.raw_dir, f"{card_name}.png")
            raw_rgb = np.array(Image.open(src_path).convert("RGB"))
            card_f = extend_to_5_7(raw_rgb)
            if card_name in MIRROR_BR_CARDS:
                card_f = mirror_br_index_from_tl(card_f, MIRROR_BR_CARDS[card_name])
            card_f = harmonize_paper_tone(card_f)
        else:
            # Deterministic spot card (2..10)
            parts = card_name.split("_")
            suit = parts[0]
            rank_num = int(parts[1])
            is_red = suit in ("hearts", "diamonds")
            color_rgb = RED_INK_RGB if is_red else BLACK_INK_RGB

            card_f = spot_base.copy()
            pip_h = PIP_HEIGHT_WORK[rank_num]
            sx = WORK_W / float(TARGET_W)
            sy = WORK_H / float(TARGET_H)
            for px, py, inv in PIP_LAYOUTS_360[rank_num]:
                composite_medallion(card_f, medallions[suit], px * sx, py * sy, target_h=pip_h, invert=inv)
            stamp_cut_paper_index(card_f, str(rank_num), corner_pips[suit], color_rgb, font_path)

        card_im = Image.fromarray(np.clip(card_f, 0, 255).astype(np.uint8)).resize(
            (TARGET_W, TARGET_H), Image.Resampling.LANCZOS
        )
        card_im.save(os.path.join(args.out_cards_dir, f"{card_name}.png"), "PNG")

        col = idx % COLS
        row = idx // COLS
        sheet.paste(card_im, (col * TARGET_W, row * TARGET_H))

    os.makedirs(os.path.dirname(args.out_sheet), exist_ok=True)
    sheet.save(args.out_sheet, "PNG")
    print(f"[Papercraft] Assembled 9x6 master sheet: {args.out_sheet} ({sheet.size[0]}x{sheet.size[1]})")

    # Invalidate stale binary cache if present
    bin_path = os.path.splitext(args.out_sheet)[0] + ".bin"
    if os.path.exists(bin_path):
        os.remove(bin_path)
        print(f"[Papercraft] Removed stale binary cache: {bin_path}")

    # Package self-contained .eats deck recipe
    package_png_deck(args.out_sheet, args.out_eats, name="Papercraft Kirigami", theme_id="papercraft")

    # Optional visual contact sheet preview with dark gutters
    if args.preview_out:
        tw, th, pad = 180, 252, 8
        prev = Image.new("RGB", (pad + COLS * (tw + pad), pad + ROWS * (th + pad)), (28, 30, 34))
        for idx, card_name in enumerate(CARD_NAMES):
            c_im = Image.open(os.path.join(args.out_cards_dir, f"{card_name}.png")).resize(
                (tw, th), Image.Resampling.LANCZOS
            )
            col = idx % COLS
            row = idx // COLS
            prev.paste(c_im, (pad + col * (tw + pad), pad + row * (th + pad)))
        prev.save(args.preview_out, "PNG")
        print(f"[Papercraft] Saved 9x6 preview sheet: {args.preview_out}")


if __name__ == "__main__":
    main()

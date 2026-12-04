#!/usr/bin/env python3
"""
tools/assemble_baroque_stone_light.py
=====================================
Assembles the Baroque Stone Light 54-card deck with automated geometry & safe-zone QA:
1. Strips tiny outer corner bevel artifacts (if present).
2. Measures the top-left vs. bottom-right corner index insets and smoothly repositions
   any edge-crowded bottom-right index inward so TL and BR margins match symmetrically.
3. Auto-centers the central relief artwork and fits any 3:4 / 5:7 input onto an exact
   5:7 canvas (360x504 for atlas, or 720x1008 for high-res anchors) by seamlessly
   extending the Z=0 honed limestone slab rather than center-cropping the left/right edges.
4. Normalizes Z=0 limestone slab border luminance across all 54 cards so Solitaire
   cascades match seamlessly.
5. Compiles the master 9x6 bitmap sheet (3240x3024 PNG) at decks/baroque_stone_light.png,
   invalidates stale .bin cache, and packages decks/baroque_stone_light.eats.
"""

import argparse
import os
import sys
import numpy as np
from PIL import Image, ImageFilter, ImageStat

sys.path.insert(0, 'tools')
from deck_pipeline import CARD_NAMES
from package_deck_eats import package_png_deck

TARGET_W, TARGET_H = 360, 504
COLS, ROWS = 9, 6
TARGET_SLAB_LUMA = 212.0  # Honed pale cool-gray limestone Z=0 target (~#D4D8DE)


def _sample_slab_tile(rgb: np.ndarray) -> np.ndarray:
    """Extract a clean Z=0 honed limestone patch from quiet corners/edges for seamless extension."""
    h, w, _ = rgb.shape
    # Top-right quiet corner (away from TL index and central oval)
    p1 = rgb[int(h * 0.03):int(h * 0.14), int(w * 0.84):int(w * 0.96)]
    # Bottom-left quiet corner
    p2 = rgb[int(h * 0.86):int(h * 0.97), int(w * 0.04):int(w * 0.16)]
    # Pick whichever has lower variance (cleaner flat Z=0 stone)
    if np.std(p1) <= np.std(p2):
        return p1.copy()
    return p2.copy()


def _make_seamless_slab(width: int, height: int, tile: np.ndarray) -> np.ndarray:
    """Tile a Z=0 stone patch using 2x2 mirrored reflection so there are zero repeating seams."""
    mirror_h = np.concatenate([tile, tile[:, ::-1, :]], axis=1)
    mirror_hv = np.concatenate([mirror_h, mirror_h[::-1, :, :]], axis=0)
    th, tw, _ = mirror_hv.shape
    reps_y = (height // th) + 2
    reps_x = (width // tw) + 2
    tiled = np.tile(mirror_hv, (reps_y, reps_x, 1))
    return tiled[:height, :width, :].copy()


def _make_gradient_matched_slab(width: int, height: int, arr: np.ndarray) -> np.ndarray:
    """
    Build a seamless Z=0 honed limestone canvas whose low-frequency RGB gradient matches
    the card's actual top-left -> bottom-right raking studio light (zero brightness seam,
    zero reflected artwork).
    """
    tile = _sample_slab_tile(arr).astype(np.float32)
    tile_mean = tile.mean(axis=(0, 1), keepdims=True)
    # Zero-mean fine mineral stone texture
    grain = _make_seamless_slab(width, height, tile).astype(np.float32) - tile_mean

    # Sample median RGB of each of the 4 quiet perimeter zones on the source card
    h, w, _ = arr.shape
    c_tl = np.median(arr[int(h * 0.02):int(h * 0.06), int(w * 0.22):int(w * 0.35)].reshape(-1, 3), axis=0)
    c_tr = np.median(arr[int(h * 0.03):int(h * 0.14), int(w * 0.84):int(w * 0.96)].reshape(-1, 3), axis=0)
    c_bl = np.median(arr[int(h * 0.86):int(h * 0.97), int(w * 0.04):int(w * 0.16)].reshape(-1, 3), axis=0)
    c_br = np.median(arr[int(h * 0.94):int(h * 0.98), int(w * 0.65):int(w * 0.78)].reshape(-1, 3), axis=0)

    u = np.linspace(0.0, 1.0, width, dtype=np.float32)[None, :, None]
    v = np.linspace(0.0, 1.0, height, dtype=np.float32)[:, None, None]
    top = c_tl * (1.0 - u) + c_tr * u
    bot = c_bl * (1.0 - u) + c_br * u
    grad = top * (1.0 - v) + bot * v
    return np.clip(grad + grain, 0, 255).astype(np.uint8)


def _balance_br_index(rgb: np.ndarray) -> np.ndarray:
    """If the bottom-right index crowds the right edge more than TL crowds the left, shift BR inward seamlessly."""
    out = rgb.copy()
    h, w, _ = out.shape
    gray = out.mean(axis=2)
    t = max(4, int(w * 0.03))
    bg = float(np.median(np.concatenate([
        gray[t:t + 12, w // 2 - 40:w // 2 + 40].ravel(),
        gray[-t - 12:-t, w // 2 - 40:w // 2 + 40].ravel(),
    ])))
    diff = np.abs(gray - bg)

    b = max(2, int(w * 0.015))
    mask = diff > 32.0
    mask[:b, :] = False
    mask[-b:, :] = False
    mask[:, :b] = False
    mask[:, -b:] = False

    tl_w = int(w * 0.18)
    tl_h = int(h * 0.27)
    br_x0 = w - tl_w
    br_y0 = h - tl_h

    tl_ys, tl_xs = np.where(mask[:tl_h, :tl_w])
    br_ys, br_xs = np.where(mask[br_y0:, br_x0:])
    if len(tl_xs) < 20 or len(br_xs) < 20:
        return out

    tl_left = int(tl_xs.min())
    br_right = int(w - 1 - (br_x0 + br_xs.max()))
    shift_x = tl_left - br_right  # positive => BR needs to move left

    if shift_x < int(w * 0.012):
        return out

    x1 = max(0, br_x0 + int(br_xs.min()) - 6)
    x2 = min(w, br_x0 + int(br_xs.max()) + 6)
    y1 = max(0, br_y0 + int(br_ys.min()) - 6)
    y2 = min(h, br_y0 + int(br_ys.max()) + 6)

    avail = 0
    for dx in range(1, shift_x + 1):
        col_x = x1 - dx
        if col_x < 0 or np.any(mask[y1:y2, col_x]):
            break
        avail = dx
    shift_x = min(shift_x, max(0, avail - 4))
    if shift_x <= 2:
        return out

    # Fill old footprint using gradient-matched clean stone (zero brightness mismatch)
    patch = out[y1:y2, x1:x2].copy()
    bg_slab = _make_gradient_matched_slab(w, h, out)
    out[y1:y2, x1:x2] = bg_slab[y1:y2, x1:x2]

    nx1 = x1 - shift_x
    nx2 = x2 - shift_x
    ph, pw = y2 - y1, x2 - x1
    alpha = np.ones((ph, pw), dtype=np.float32)
    f = min(5, pw // 6, ph // 6)
    for i in range(f):
        v = (i + 1) / (f + 1)
        alpha[i, :] *= v
        alpha[ph - 1 - i, :] *= v
        alpha[:, i] *= v
        alpha[:, pw - 1 - i] *= v
    a3 = alpha[:, :, None]
    out[y1:y2, nx1:nx2] = np.clip(patch * a3 + out[y1:y2, nx1:nx2] * (1.0 - a3), 0, 255).astype(np.uint8)
    return out


def clean_and_fit_5x7(
    im: Image.Image,
    out_size=(TARGET_W, TARGET_H),
    trim_pct: float = 0.015,
    safe_margin_pct: float = 0.045,
    balance_indices: bool = True,
) -> Image.Image:
    """
    Clean outer corner slivers, balance BR index margin, and fit any 3:4 / 5:7 input
    onto an exact 5:7 canvas by extending with a bilinearly brightness-matched Z=0
    honed limestone slab (zero seam, zero reflected artifacts, symmetric safe-zone margins).
    """
    rgb_im = im.convert('RGB')
    w, h = rgb_im.size
    if trim_pct > 0:
        dx = int(round(w * trim_pct))
        dy = int(round(h * trim_pct))
        rgb_im = rgb_im.crop((dx, dy, w - dx, h - dy))

    arr = np.array(rgb_im, dtype=np.uint8)
    if balance_indices:
        arr = _balance_br_index(arr)

    ah, aw, _ = arr.shape
    pad_x = int(round(aw * safe_margin_pct))
    canvas_w = aw + 2 * pad_x
    canvas_h = int(round(canvas_w * (out_size[1] / out_size[0])))
    if canvas_h < ah:
        canvas_h = ah
        canvas_w = int(round(canvas_h * (out_size[0] / out_size[1])))
        pad_x = (canvas_w - aw) // 2

    canvas = _make_gradient_matched_slab(canvas_w, canvas_h, arr)
    paste_x = (canvas_w - aw) // 2
    paste_y = (canvas_h - ah) // 2

    # Smooth 14px perimeter feather so source blends invisibly into gradient-matched Z=0 stone
    f = min(14, aw // 20, ah // 20)
    alpha = np.ones((ah, aw), dtype=np.float32)
    for i in range(f):
        v = (i + 1) / (f + 1)
        alpha[i, :] *= v
        alpha[ah - 1 - i, :] *= v
        alpha[:, i] *= v
        alpha[:, aw - 1 - i] *= v
    a3 = alpha[:, :, None]
    region = canvas[paste_y:paste_y + ah, paste_x:paste_x + aw]
    canvas[paste_y:paste_y + ah, paste_x:paste_x + aw] = np.clip(
        arr * a3 + region * (1.0 - a3), 0, 255
    ).astype(np.uint8)

    out_im = Image.fromarray(canvas, mode='RGB').convert('RGBA')
    if out_im.size != out_size:
        out_im = out_im.resize(out_size, Image.Resampling.LANCZOS)
    return out_im


def normalize_slab_luminance(im: Image.Image, target_luma: float = TARGET_SLAB_LUMA) -> Image.Image:
    """Gently align the Z=0 stone border luminance so adjacent cards in a cascade have uniform slab tone."""
    rgb = im.convert('RGB')
    w, h = rgb.size
    s1 = rgb.crop((w - 50, 10, w - 10, 50)).convert('L')
    s2 = rgb.crop((10, h - 50, 50, h - 10)).convert('L')
    mean_luma = 0.5 * (ImageStat.Stat(s1).mean[0] + ImageStat.Stat(s2).mean[0])
    if mean_luma < 40:
        return im  # Skip dark fallback cards
    gain = max(0.88, min(1.12, target_luma / mean_luma))
    if abs(gain - 1.0) < 0.01:
        return im
    r, g, b, a = im.split()
    lut = [min(255, int(round(i * gain))) for i in range(256)]
    return Image.merge('RGBA', (r.point(lut), g.point(lut), b.point(lut), a))


def main():
    parser = argparse.ArgumentParser(description='Assemble Baroque Stone Light 9x6 or 9x7 deck atlas.')
    parser.add_argument('--cards-dir', default='assets/deck_cards/baroque_stone_light/png')
    parser.add_argument('--backs-dir', default='assets/deck_cards/baroque_stone_light/backs',
                        help='Optional directory of card back PNGs (embedded into row 7 when non-empty)')
    parser.add_argument('--fallback-dir', default='assets/deck_cards/baroque_dark_ref/png')
    parser.add_argument('--trim', type=float, default=0.015, help='Outer trim fraction to strip corner slivers')
    parser.add_argument('--safe-margin', type=float, default=0.045, help='Minimum symmetric Z=0 left/right stone margin')
    parser.add_argument('--no-luma-norm', action='store_true', help='Disable Z=0 slab luminance normalization')
    parser.add_argument('--no-package', action='store_true', help='Skip packaging .eats')
    args = parser.parse_args()

    out_master_png = 'decks/baroque_stone_light.png'
    out_master_eats = 'decks/baroque_stone_light.eats'
    out_master_bin = 'decks/baroque_stone_light.bin'

    back_files = []
    if args.backs_dir and os.path.isdir(args.backs_dir):
        back_files = sorted(
            os.path.join(args.backs_dir, f)
            for f in os.listdir(args.backs_dir)
            if f.lower().endswith(('.png', '.jpg', '.jpeg'))
        )[:COLS]

    total_rows = ROWS + (1 if back_files else 0)
    sheet_w = COLS * TARGET_W
    sheet_h = total_rows * TARGET_H
    master_sheet = Image.new('RGBA', (sheet_w, sheet_h), (0, 0, 0, 0))
    missing_cards = []

    for idx, name in enumerate(CARD_NAMES):
        card_path = os.path.join(args.cards_dir, f'{name}.png')
        if os.path.exists(card_path):
            im = Image.open(card_path)
            if args.trim > 0 or args.safe_margin > 0:
                im = clean_and_fit_5x7(
                    im,
                    out_size=(TARGET_W, TARGET_H),
                    trim_pct=args.trim,
                    safe_margin_pct=args.safe_margin,
                    balance_indices=True,
                )
            else:
                im = im.convert('RGBA')
                if im.size != (TARGET_W, TARGET_H):
                    im = im.resize((TARGET_W, TARGET_H), Image.Resampling.LANCZOS)
            if not args.no_luma_norm:
                im = normalize_slab_luminance(im)
        else:
            missing_cards.append(name)
            fb_path = os.path.join(args.fallback_dir, f'{name}.png')
            if os.path.exists(fb_path):
                im = Image.open(fb_path).convert('RGBA').resize((TARGET_W, TARGET_H), Image.Resampling.LANCZOS)
            else:
                im = Image.new('RGBA', (TARGET_W, TARGET_H), (212, 216, 222, 255))

        col = idx % COLS
        row = idx // COLS
        master_sheet.paste(im, (col * TARGET_W, row * TARGET_H))

    for col, bpath in enumerate(back_files):
        bim = Image.open(bpath).convert('RGBA')
        if bim.size != (TARGET_W, TARGET_H):
            bim = bim.resize((TARGET_W, TARGET_H), Image.Resampling.LANCZOS)
        master_sheet.paste(bim, (col * TARGET_W, ROWS * TARGET_H))

    os.makedirs('decks', exist_ok=True)
    master_sheet.save(out_master_png, format='PNG')
    grid_label = f'{COLS}x{total_rows}'
    print(f'Master {grid_label} sheet saved: {out_master_png} ({sheet_w}x{sheet_h}, {os.path.getsize(out_master_png):,} bytes)')
    if back_files:
        print(f'Embedded {len(back_files)} card back(s) in row 7 (cols 0-{len(back_files)-1}).')

    if os.path.exists(out_master_bin):
        os.remove(out_master_bin)
        print('Invalidated stale .bin cache.')

    if not args.no_package:
        package_png_deck(out_master_png, out_master_eats, name='Baroque Stone Light', theme_id='baroque_stone_light')
        print('Packaged deck to', out_master_eats)

    present = len(CARD_NAMES) - len(missing_cards)
    if missing_cards:
        print(f'\n[NOTE] Incremental build: {present}/54 native Baroque Stone Light cards present.')
    else:
        print(f'\n[SUCCESS] Full 54-card ({grid_label}) Baroque Stone Light deck assembled completely!')


if __name__ == '__main__':
    main()

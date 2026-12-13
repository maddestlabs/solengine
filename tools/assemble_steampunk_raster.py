#!/usr/bin/env python3
"""
Assemble a compact, 100%-consistent 54-card raster Classic Victorian Steampunk deck
from our 18 Nano Banana 3 hero cards + 36 deterministic spot cards stamped with
the actual 2K steampunk Ace emblems, then package into decks/steampunk_raster.eats.
"""

import base64
import os
import sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import deck_pipeline

# Standard 5:7 pip positions in 720x1008 (2x SSAA) coordinates: (x, y, inverted)
PIP_LAYOUTS_2X = {
    2:  [(360, 248, False), (360, 760, True)],
    3:  [(360, 232, False), (360, 504, False), (360, 776, True)],
    4:  [(248, 248, False), (472, 248, False), (248, 760, True), (472, 760, True)],
    5:  [(248, 248, False), (472, 248, False), (360, 504, False), (248, 760, True), (472, 760, True)],
    6:  [(248, 248, False), (472, 248, False), (248, 504, False), (472, 504, False), (248, 760, True), (472, 760, True)],
    7:  [(248, 236, False), (472, 236, False), (360, 370, False), (248, 504, False), (472, 504, False), (248, 772, True), (472, 772, True)],
    8:  [(248, 236, False), (472, 236, False), (360, 370, False), (248, 504, False), (472, 504, False), (360, 638, True), (248, 772, True), (472, 772, True)],
    9:  [(248, 224, False), (472, 224, False), (248, 410, False), (472, 410, False), (360, 504, False), (248, 598, True), (472, 598, True), (248, 784, True), (472, 784, True)],
    10: [(248, 224, False), (472, 224, False), (360, 318, False), (248, 410, False), (472, 410, False), (248, 598, True), (472, 598, True), (360, 690, True), (248, 784, True), (472, 784, True)],
}


def load_victorian_serif_font(size: int) -> ImageFont.FreeTypeFont:
    for path in (
        r"C:\Windows\Fonts\BELLB.TTF",
        r"C:\Windows\Fonts\palab.ttf",
        r"C:\Windows\Fonts\timesbd.ttf",
        r"C:\Windows\Fonts\georgiab.ttf",
    ):
        if os.path.exists(path):
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()


def build_unified_corner_stamp(rank_str: str, is_red: bool, pip_sprite: Image.Image) -> Image.Image:
    """Build a tall, condensed Victorian serif corner rank + steampunk pip stamp (92x228 at 2x SSAA)."""
    ink = (20, 19, 18, 255)
    red = (200, 25, 40, 255)
    idx_col = red if is_red else ink

    # Render rank at tall size and horizontally condense (~0.66x) to match classic Victorian court proportions
    is_ten = (rank_str == "10")
    font_size = 114 if is_ten else 124
    condense_x = 0.56 if is_ten else 0.66
    font = load_victorian_serif_font(font_size)

    tmp = Image.new("RGBA", (220, 160), (0, 0, 0, 0))
    tdraw = ImageDraw.Draw(tmp)
    tb = tdraw.textbbox((0, 0), rank_str, font=font)
    tw, th = max(1, tb[2] - tb[0]), max(1, tb[3] - tb[1])
    tdraw.text((10 - tb[0], 10 - tb[1]), rank_str, fill=idx_col, font=font)
    glyph = tmp.crop((10, 10, 10 + tw, 10 + th))
    cond_w = max(1, int(round(tw * condense_x)))
    glyph = glyph.resize((cond_w, th), Image.Resampling.LANCZOS)

    # Fit corner pip cleanly beneath the rank inside the 92px outer margin
    pw, ph = pip_sprite.size
    corner_h = 74
    corner_w = max(1, int(round(pw * (corner_h / float(ph)))))
    if corner_w > 76:
        scale = 76.0 / float(corner_w)
        corner_w = 76
        corner_h = max(1, int(round(corner_h * scale)))
    corner_pip = pip_sprite.resize((corner_w, corner_h), Image.Resampling.LANCZOS)

    stamp_w, stamp_h = 92, 232
    stamp = Image.new("RGBA", (stamp_w, stamp_h), (0, 0, 0, 0))
    # Place glyph near top (y=12) and pip directly below (y=12+th+10)
    gx = (stamp_w - cond_w) // 2
    gy = 14
    stamp.alpha_composite(glyph, (gx, gy))
    px = (stamp_w - corner_w) // 2
    py = min(stamp_h - corner_h - 4, gy + th + 12)
    stamp.alpha_composite(corner_pip, (px, py))
    return stamp


def normalize_hero_card_corners(hero_path: Path, rank_str: str, is_red: bool,
                                pip_sprite: Image.Image) -> Image.Image:
    """Completely clear original AI corner indices/pips outside the frame and apply the unified stamp."""
    W, H = 720, 1008
    im = Image.open(hero_path).convert("RGBA").resize((W, H), Image.Resampling.LANCZOS)
    arr = np.asarray(im, dtype=np.float32)

    # Sample clean local parchment from top-right & bottom-left outer margins
    tl_bg = np.median(arr[6:22, W - 36 : W - 8, :3].reshape(-1, 3), axis=0)
    br_bg = np.median(arr[H - 22 : H - 6, 8:36, :3].reshape(-1, 3), axis=0)
    parch_tl = tuple(int(round(c)) for c in tl_bg) + (255,)
    parch_br = tuple(int(round(c)) for c in br_bg) + (255,)

    # Detect exact outer edges of the black rectangular inner frame in y=340..440 (well below any corner pip!)
    dark_l = np.mean(arr[340:440, 88:118, :3], axis=2) < 100
    xs_l = np.where(dark_l.any(axis=0))[0]
    x_frame_l = (88 + int(xs_l[0])) if len(xs_l) else 95
    x_frame_l = max(93, min(108, x_frame_l))

    dark_r = np.mean(arr[H - 440 : H - 340, W - 118 : W - 88, :3], axis=2) < 100
    xs_r = np.where(dark_r.any(axis=0))[0]
    x_frame_r = (W - 118 + int(xs_r[-1])) if len(xs_r) else (W - 95)
    x_frame_r = min(W - 93, max(W - 108, x_frame_r))

    # Top & bottom frame rails (scanned horizontally near x=130..210 where crowns don't protrude)
    dark_t = np.mean(arr[70:115, 130:210, :3], axis=2) < 100
    ys_t = np.where(dark_t.any(axis=1))[0]
    y_frame_t = (70 + int(ys_t[0])) if len(ys_t) else 90
    y_frame_t = max(84, min(102, y_frame_t))

    dark_b = np.mean(arr[H - 115 : H - 70, W - 210 : W - 130, :3], axis=2) < 100
    ys_b = np.where(dark_b.any(axis=1))[0]
    y_frame_b = (H - 115 + int(ys_b[-1])) if len(ys_b) else (H - 90)
    y_frame_b = min(H - 84, max(H - 102, y_frame_b))

    draw = ImageDraw.Draw(im)
    # 1. Clear ENTIRE top-left & bottom-right outer parchment margin (up to 2px outside the frame rails)
    draw.rectangle([0, 0, x_frame_l - 2, 360], fill=parch_tl)
    draw.rectangle([0, 0, 180, y_frame_t - 2], fill=parch_tl)
    draw.rectangle([x_frame_r + 2, H - 360, W, H], fill=parch_br)
    draw.rectangle([W - 180, y_frame_b + 2, W, H], fill=parch_br)

    # 2. Stamp the exact unified condensed Victorian corner rank + steampunk pip
    stamp = build_unified_corner_stamp(rank_str, is_red, pip_sprite)
    im.alpha_composite(stamp, (2, 18))
    im.alpha_composite(stamp.rotate(180), (W - 92 - 2, H - 232 - 18))
    return im.convert("RGB").resize((360, 504), Image.Resampling.LANCZOS)


def extract_ace_pip_sprite(ace_path: Path, bg_rgb: tuple, suit: str = "") -> Image.Image:
    """Extract the full unclipped central steampunk suit emblem from a 2K Ace card as a clean RGBA sprite."""
    from collections import deque

    im = Image.open(ace_path).convert("RGBA")
    w, h = im.size
    if suit in ("clubs", "diamonds"):
        # Clubs & Diamonds Aces break past the side frame lines; crop wider horizontally and tighter vertically
        # (inside top/bottom frame lines) so only the central emblem + tiny side-frame stubs appear.
        crop = im.crop((int(w * 0.05), int(h * 0.21), int(w * 0.95), int(h * 0.79)))
        crop = crop.resize((540, 560), Image.Resampling.LANCZOS)
    else:
        # Spades & Hearts Aces sit completely inside the inner frame
        crop = im.crop((int(w * 0.16), int(h * 0.15), int(w * 0.84), int(h * 0.85)))
        crop = crop.resize((440, 680), Image.Resampling.LANCZOS)

    arr = np.asarray(crop, dtype=np.float32).copy()
    ch, cw = arr.shape[:2]

    # Sample parchment from a clean spot near top-center
    local_bg = np.median(arr[4:14, cw // 2 - 20 : cw // 2 + 20, :3].reshape(-1, 3), axis=0)
    dist = np.sqrt(np.sum((arr[:, :, :3] - local_bg) ** 2, axis=2))

    # For clubs/diamonds, erase the thin vertical black frame rails on the far left/right
    # in the top & bottom strips (where the emblem doesn't extend horizontally) so they disconnect cleanly!
    if suit in ("clubs", "diamonds"):
        # Top & bottom 22% strips: zero out thin frame rails near x in [8%..18%] and [82%..92%]
        y_top = int(ch * 0.26)
        y_bot = int(ch * 0.74)
        lx0, lx1 = int(cw * 0.06), int(cw * 0.18)
        rx0, rx1 = int(cw * 0.82), int(cw * 0.94)
        dist[:y_top, lx0:lx1] = 0.0
        dist[:y_top, rx0:rx1] = 0.0
        dist[y_bot:, lx0:lx1] = 0.0
        dist[y_bot:, rx0:rx1] = 0.0
        if suit == "diamonds":
            # Diamond tapers toward top & bottom, so clear slightly wider top/bottom rails
            y_t2, y_b2 = int(ch * 0.34), int(ch * 0.66)
            dist[:y_t2, lx0:lx1] = 0.0
            dist[:y_t2, rx0:rx1] = 0.0
            dist[y_b2:, lx0:lx1] = 0.0
            dist[y_b2:, rx0:rx1] = 0.0

    # 1. Flood-fill background from the outer border of the crop
    is_bg = np.zeros((ch, cw), dtype=bool)
    thresh = 38.0
    q = deque()
    for x in range(cw):
        if dist[0, x] < thresh:
            is_bg[0, x] = True; q.append((0, x))
        if dist[ch - 1, x] < thresh:
            is_bg[ch - 1, x] = True; q.append((ch - 1, x))
    for y in range(ch):
        if dist[y, 0] < thresh:
            is_bg[y, 0] = True; q.append((y, 0))
        if dist[y, cw - 1] < thresh:
            is_bg[y, cw - 1] = True; q.append((y, cw - 1))
    while q:
        cy, cx = q.popleft()
        for ny, nx in ((cy - 1, cx), (cy + 1, cx), (cy, cx - 1), (cy, cx + 1)):
            if 0 <= ny < ch and 0 <= nx < cw and not is_bg[ny, nx] and dist[ny, nx] < thresh:
                is_bg[ny, nx] = True
                q.append((ny, nx))

    fg = ~is_bg

    # 2. Keep ONLY the central suit emblem connected component (discards corner flourishes & frame stubs)
    labels = np.zeros((ch, cw), dtype=np.int32)
    cur_label = 0
    best_label = 0
    best_score = -1.0
    cy_mid, cx_mid = ch * 0.5, cw * 0.5

    for y in range(0, ch, 2):
        for x in range(0, cw, 2):
            if fg[y, x] and labels[y, x] == 0:
                cur_label += 1
                cq = deque([(y, x)])
                labels[y, x] = cur_label
                area = 0
                sum_x = 0.0
                sum_y = 0.0
                touches_edge = False
                while cq:
                    py, px = cq.popleft()
                    area += 1
                    sum_x += px
                    sum_y += py
                    if py <= 1 or py >= ch - 2 or px <= 1 or px >= cw - 2:
                        touches_edge = True
                    for ny, nx in ((py - 1, px), (py + 1, px), (py, px - 1), (py, px + 1)):
                        if 0 <= ny < ch and 0 <= nx < cw and fg[ny, nx] and labels[ny, nx] == 0:
                            labels[ny, nx] = cur_label
                            cq.append((ny, nx))
                if area < 500 or touches_edge:
                    continue
                mx = sum_x / area
                my = sum_y / area
                d_center = ((mx - cx_mid) ** 2 + (my - cy_mid) ** 2) ** 0.5
                score = area / (1.0 + d_center * 0.02)
                if score > best_score:
                    best_score = score
                    best_label = cur_label

    keep = (labels == best_label) if best_label > 0 else fg
    arr[:, :, 3] = np.where(keep, 255.0, 0.0)
    out = Image.fromarray(arr.astype(np.uint8), "RGBA")
    bbox = out.getbbox()
    if bbox:
        bx0 = max(0, bbox[0] - 2)
        by0 = max(0, bbox[1] - 2)
        bx1 = min(cw, bbox[2] + 2)
        by1 = min(ch, bbox[3] + 2)
        out = out.crop((bx0, by0, bx1, by1))
    return out


def render_spot_card_2x(suit: str, rank_num: int, pip_sprite: Image.Image, bg_rgb: tuple) -> Image.Image:
    """Render a crisp 720x1008 (2x SSAA) Victorian Steampunk spot card and downsample to 360x504."""
    W, H = 720, 1008
    im = Image.new("RGBA", (W, H), bg_rgb + (255,))
    draw = ImageDraw.Draw(im)

    ink = (20, 19, 18, 255)
    brass = (216, 168, 78, 255)
    red = (200, 25, 40, 255)
    is_red = suit in ("hearts", "diamonds")
    idx_col = red if is_red else ink

    # Matching notched double-line Victorian frame (2x SSAA coords, matching hero x=96..624!)
    x0, y0, x1, y1 = 96, 90, W - 96, H - 90
    draw.rectangle([x0, y0, x1, y1], outline=ink, width=5)
    draw.rectangle([x0 + 10, y0 + 10, x1 - 10, y1 - 10], outline=ink, width=2)
    draw.rectangle([x0 + 15, y0 + 15, x1 - 15, y1 - 15], outline=brass, width=2)

    # Notched corner brackets (matches our Hero cards!)
    n = 36
    draw.line([(x0, y0 + n), (x0 + n, y0 + n), (x0 + n, y0)], fill=ink, width=3)
    draw.line([(x1, y0 + n), (x1 - n, y0 + n), (x1 - n, y0)], fill=ink, width=3)
    draw.line([(x0, y1 - n), (x0 + n, y1 - n), (x0 + n, y1)], fill=ink, width=3)
    draw.line([(x1, y1 - n), (x1 - n, y1 - n), (x1 - n, y1)], fill=ink, width=3)
    for cx, cy in ((x0 + 18, y0 + 18), (x1 - 18, y0 + 18), (x0 + 18, y1 - 18), (x1 - 18, y1 - 18)):
        draw.ellipse([cx - 5, cy - 5, cx + 5, cy + 5], fill=brass, outline=ink, width=2)

    # Unified tall condensed Victorian corner stamp (identical across all 52 cards!)
    stamp = build_unified_corner_stamp(str(rank_num), is_red, pip_sprite)
    im.alpha_composite(stamp, (2, 18))
    im.alpha_composite(stamp.rotate(180), (W - 92 - 2, H - 232 - 18))

    # Field pips
    pw, ph = pip_sprite.size
    pip_h = 186 if rank_num <= 6 else (166 if rank_num <= 8 else 150)
    pip_w = max(1, int(round(pw * (pip_h / float(ph)))))
    pip_up = pip_sprite.resize((pip_w, pip_h), Image.Resampling.LANCZOS)
    pip_dn = pip_up.rotate(180)

    for px, py, inv in PIP_LAYOUTS_2X[rank_num]:
        sp = pip_dn if inv else pip_up
        im.alpha_composite(sp, (int(px - pip_w / 2), int(py - pip_h / 2)))

    return im.convert("RGB").resize((360, 504), Image.Resampling.LANCZOS)


def extract_court_pip_sprite(card_path: Path, x0: float, y0: float, x1: float, y1: float) -> Image.Image:
    """Extract an isolated, unclipped steampunk suit emblem from a court card's top-left medallion."""
    from collections import deque

    im = Image.open(card_path).convert("RGBA")
    w, h = im.size
    crop = im.crop((int(w * x0), int(h * y0), int(w * x1), int(h * y1)))
    arr = np.asarray(crop, dtype=np.float32).copy()
    ch, cw = arr.shape[:2]
    bg = np.median(arr[2:10, cw - 12 : cw - 2, :3].reshape(-1, 3), axis=0)
    dist = np.sqrt(np.sum((arr[:, :, :3] - bg) ** 2, axis=2))
    is_bg = np.zeros((ch, cw), dtype=bool)
    q = deque()
    for x in range(cw):
        if dist[0, x] < 38: is_bg[0, x] = True; q.append((0, x))
        if dist[ch - 1, x] < 38: is_bg[ch - 1, x] = True; q.append((ch - 1, x))
    for y in range(ch):
        if dist[y, 0] < 38: is_bg[y, 0] = True; q.append((y, 0))
        if dist[y, cw - 1] < 38: is_bg[y, cw - 1] = True; q.append((y, cw - 1))
    while q:
        cy, cx = q.popleft()
        for ny, nx in ((cy - 1, cx), (cy + 1, cx), (cy, cx - 1), (cy, cx + 1)):
            if 0 <= ny < ch and 0 <= nx < cw and not is_bg[ny, nx] and dist[ny, nx] < 38:
                is_bg[ny, nx] = True
                q.append((ny, nx))
    fg = ~is_bg
    labels = np.zeros((ch, cw), dtype=np.int32)
    best_lbl, best_area = 0, 0
    lbl = 0
    for y in range(0, ch, 2):
        for x in range(0, cw, 2):
            if fg[y, x] and labels[y, x] == 0:
                lbl += 1
                cq = deque([(y, x)])
                labels[y, x] = lbl
                area = 0
                edge = False
                while cq:
                    py, px = cq.popleft()
                    area += 1
                    if py <= 1 or py >= ch - 2 or px <= 1 or px >= cw - 2:
                        edge = True
                    for ny, nx in ((py - 1, px), (py + 1, px), (py, px - 1), (py, px + 1)):
                        if 0 <= ny < ch and 0 <= nx < cw and fg[ny, nx] and labels[ny, nx] == 0:
                            labels[ny, nx] = lbl
                            cq.append((ny, nx))
                if not edge and area > best_area:
                    best_area, best_lbl = area, lbl
    arr[:, :, 3] = np.where(labels == best_lbl, 255.0, 0.0)
    out = Image.fromarray(arr.astype(np.uint8), "RGBA")
    bb = out.getbbox()
    if bb:
        out = out.crop(bb)
    return out


def main():
    hero_dir = Path("assets/deck_cards/steampunk_vector/png")
    out_dir = Path("assets/deck_cards/steampunk_raster/png")
    out_dir.mkdir(parents=True, exist_ok=True)

    # Sample exact parchment color from corner of our Queen of Spades anchor
    anchor = Image.open(hero_dir / "spades_12_queen.png").convert("RGB")
    bg_rgb = anchor.getpixel((12, 12))
    print(f"[Steampunk Raster] Sampled parchment RGB: {bg_rgb}")

    # Extract 4 completely unclipped steampunk suit pip sprites
    pip_sprites = {
        "spades": extract_ace_pip_sprite(hero_dir / "spades_01_ace.png", bg_rgb, suit="spades"),
        "hearts": extract_ace_pip_sprite(hero_dir / "hearts_01_ace.png", bg_rgb, suit="hearts"),
        "clubs": extract_court_pip_sprite(hero_dir / "clubs_12_queen.png", 0.16, 0.11, 0.38, 0.33),
        "diamonds": extract_court_pip_sprite(hero_dir / "diamonds_11_jack.png", 0.145, 0.10, 0.37, 0.34),
    }
    for suit, sp in pip_sprites.items():
        print(f"  -> Extracted {suit} pip sprite: {sp.size}")

    # Assemble 9x6 master sheet (3240 x 3024)
    card_w, card_h = 360, 504
    sheet = Image.new("RGB", (card_w * 9, card_h * 6), bg_rgb)

    rank_lookup = {"ace": "A", "jack": "J", "queen": "Q", "king": "K"}
    for idx, name in enumerate(deck_pipeline.CARD_NAMES):
        col = idx % 9
        row = idx // 9
        hero_path = hero_dir / f"{name}.png"
        if hero_path.exists():
            if name.startswith("joker"):
                card_im = Image.open(hero_path).convert("RGB").resize((card_w, card_h), Image.Resampling.LANCZOS)
            else:
                parts = name.split("_")
                suit = parts[0]
                is_red = suit in ("hearts", "diamonds")
                rank_str = rank_lookup.get(parts[-1], "A")
                card_im = normalize_hero_card_corners(hero_path, rank_str, is_red, pip_sprites[suit])
        else:
            parts = name.split("_")
            suit = parts[0]
            rank_num = int(parts[1])
            card_im = render_spot_card_2x(suit, rank_num, pip_sprites[suit], bg_rgb)
        card_im.save(out_dir / f"{name}.png", "PNG")
        sheet.paste(card_im, (col * card_w, row * card_h))

    # Save master JPG (compact high quality, ~1.5 MB) + preview
    jpg_out = Path("decks/steampunk_raster.jpg")
    sheet.save(jpg_out, "JPEG", quality=85, subsampling=2, optimize=True)
    jpg_bytes = jpg_out.read_bytes()
    print(f"[Steampunk Raster] Wrote {jpg_out}: {len(jpg_bytes):,} B ({sheet.size[0]}x{sheet.size[1]})")

    preview_out = Path("assets/deck_cards/steampunk_raster/full_54_preview.jpg")
    sheet.resize((1260, 1176), Image.Resampling.LANCZOS).save(preview_out, "JPEG", quality=88)

    # Package into self-contained .eats recipe
    b64 = base64.b64encode(jpg_bytes).decode("ascii")
    eats_out = Path("decks/steampunk_raster.eats")
    eats_content = f'''# SolEngine Deck Recipe — Victorian Steampunk (Raster)

sol.define_deck({{
    id: "steampunk_raster",
    name: "Victorian Steampunk",
    author: "SolEngine / Nano Banana 3",
    description: "Consistent 3240x3024 9x6 JPG master sheet (18 two-anchor Nano Banana 3 hero cards + 36 matched steampunk spot cards).",
    version: 1
}})

deck_blob = """{b64}"""

sol.set_deck(deck_blob, {{
    format: "jpg",
    card_w: 360,
    card_h: 504,
    theme_id: "steampunk_raster"
}})
'''
    eats_out.write_text(eats_content, encoding="utf-8")
    print(f"[Steampunk Raster] Packaged {eats_out}: {eats_out.stat().st_size:,} B (JPG={len(jpg_bytes):,} B)")


if __name__ == "__main__":
    main()

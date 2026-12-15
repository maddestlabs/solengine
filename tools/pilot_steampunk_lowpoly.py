#!/usr/bin/env python3
"""
2-Card Pilot (v2): True Minimalist Low-Poly Zero-Bezier Victorian Steampunk Deck
================================================================================
Tests outline-free, bold large-facet low-poly Nano Banana 3 restyling +
EatsTrace (`--preset low_poly --curves lines`) + top-half court cropping +
parity-accurate EMSH v2/v3 (11-bit quantized, SoA delta-varint, zlib-9) measurement.
"""

import argparse
import os
import struct
import subprocess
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
import svg_to_evec
from build_sol_classic import (
    Palette,
    SymMesh,
    _zigzag,
    _write_var_u32,
)

# Tight, high-contrast 10-color Victorian Steampunk palette (strong Oklab separation)
LOWPOLY_STEAMPUNK_PALETTE = [
    "#f3ead6",  # Antique cream parchment (card face)
    "#fbf6ea",  # Crisp ivory (face / hand highlight)
    "#141312",  # Deep charcoal (black suits, deep shadows)
    "#1f3b4d",  # Deep Victorian slate navy
    "#3a6073",  # Muted steampunk teal (goggle lenses / steel)
    "#d8a84e",  # Burnished gold / bright brass
    "#9e6b27",  # Antique bronze / dark brass midtone
    "#6b3e19",  # Aged leather / deep bronze shadow
    "#c81928",  # Vivid crimson red (Hearts / Diamonds / velvet)
    "#7a111a",  # Deep burgundy / ruby shadow
]
PALETTE_CSV = ",".join(LOWPOLY_STEAMPUNK_PALETTE)


def build_minimal_lowpoly_prompt(card_name: str, has_style_anchor: bool) -> str:
    is_hearts = "hearts" in card_name
    suit_name = "Hearts" if is_hearts else "Spades"
    suit_color_rule = (
        "This is a RED suit (Hearts): use vivid crimson red (#c81928) and deep burgundy (#7a111a) for the royal velvet cape, rose, and heart emblem, accented with burnished gold (#d8a84e) and bronze (#9e6b27)."
        if is_hearts
        else "This is a BLACK suit (Spades): use deep charcoal (#141312), slate navy (#1f3b4d), and muted teal (#3a6073) for the cloak and spade emblem, accented with burnished gold (#d8a84e), antique bronze (#9e6b27), and crimson (#c81928) trim."
    )
    style_ref_note = (
        "Image 1 is the Victorian Steampunk Queen character concept/pose to reimagine. "
        "Image 2 is the LOCKED ultra-minimalist low-poly geometric style anchor — match its exact LARGE flat-shaded triangular facets, ZERO black outlines, and clean geometric simplicity."
        if has_style_anchor
        else "Image 1 is the Victorian Steampunk Queen character concept/pose to reimagine."
    )

    return (
        f"Reimagine this Victorian Steampunk Queen of {suit_name} playing card as an ULTRA-MINIMALIST, BOLD, "
        f"OUTLINE-FREE LOW-POLY GEOMETRIC ARTWORK (like 'Another World', 'Monument Valley', or bold faceted papercraft).\n\n"
        f"{style_ref_note}\n\n"
        f"CRITICAL MINIMALISM & GEOMETRY RULES (MUST FOLLOW):\n"
        f"1. ZERO BLACK OUTLINES: Do NOT draw black ink linework or dark outlines around shapes! Adjacent flat-shaded colored polygons must touch directly edge-to-edge using strong light/dark value contrast instead of ink lines.\n"
        f"2. LARGE BOLD FACETS ONLY (~80-120 polygons total per half): Build the entire portrait strictly from LARGE, CLEAN, STRAIGHT-EDGED TRIANGLES and SIMPLE POLYGONS. Every single curve must become 3-5 straight edges.\n"
        f"3. ELIMINATE ALL MICRO-DETAILS: Completely REMOVE all filigree swirls, all tiny watch gears, all rivets, all hatching, and all intricate patterns! Replace clockwork motifs with 2 or 3 large, bold, chunky geometric octagonal brass medallions or simple 6-tooth angular brass cogs. Make the brass goggles two crisp hexagonal teal lenses in bold chunky brass rims.\n"
        f"4. PRESERVE VICTORIAN STEAMPUNK IDENTITY: Keep the double-headed (mirrored top and bottom) royal playing card composition, regal Victorian Queen silhouette, goggles on forehead, {'geometric brass crown and faceted crimson rose' if is_hearts else 'geometric brass headdress and angular clockwork scepter'}, and bold faceted {suit_name} emblem inside a clean straight rectangular border on flat antique cream parchment (#f3ead6).\n"
        f"5. STRICTLY FLAT 10-COLOR PALETTE: Use ONLY flat solid color fills (ZERO gradients, ZERO paper texture, ZERO shading blur, ZERO noise) from: "
        f"antique parchment (#f3ead6), crisp ivory (#fbf6ea), deep charcoal (#141312), slate navy (#1f3b4d), muted teal (#3a6073), "
        f"burnished gold (#d8a84e), antique bronze (#9e6b27), dark bronze (#6b3e19), vivid crimson (#c81928), deep burgundy (#7a111a).\n"
        f"6. {suit_color_rule}\n"
        f"7. Full-bleed 2:3 vertical playing card on flat #f3ead6 parchment, clean corner index area, no drop shadow or table background."
    )


def restyle_card_nano_banana(
    card_name: str,
    source_png: Path,
    out_png: Path,
    api_key: str,
    style_anchor_png: Path = None,
    force: bool = False,
) -> bool:
    if out_png.exists() and not force:
        print(f"  [skip] {out_png.name} already exists")
        return True

    img_paths = [str(source_png)]
    has_style = style_anchor_png is not None and style_anchor_png.exists()
    if has_style:
        img_paths.append(str(style_anchor_png))

    prompt = build_minimal_lowpoly_prompt(card_name, has_style)
    out_png.parent.mkdir(parents=True, exist_ok=True)

    for attempt in range(3):
        try:
            print(f"  [Nano Banana v2] Restyling {card_name} (attempt {attempt + 1})...")
            img_bytes = deck_pipeline._call_raster_2k_rest(
                api_key=api_key,
                model_name="gemini-nano-banana-3",
                prompt_text=prompt,
                image_paths=img_paths,
                aspect_ratio="2:3",
                image_size="2K",
            )
            if img_bytes:
                out_png.write_bytes(img_bytes)
                print(f"  -> Saved {out_png} ({len(img_bytes):,} B)")
                return True
        except Exception as e:
            print(f"  -> Error on {card_name}: {e}")
            time.sleep((attempt + 1) * 4)
    return False


def crop_top_half_court_interior(png_path: Path, out_crop_png: Path) -> Path:
    """Crop strictly to the top-half court interior (inside the rectangular frame) for 180-deg mirrored tracing."""
    im = Image.open(png_path).convert("RGB")
    w, h = im.size
    # Standard Victorian court inner frame sits roughly at x=[14%..86%], y=[9.5%..50%]
    box = (int(w * 0.145), int(h * 0.095), int(w * 0.855), int(h * 0.50))
    crop = im.crop(box)
    crop.save(out_crop_png, "PNG")
    return out_crop_png


def trace_lowpoly_svg(
    png_path: Path,
    svg_out: Path,
    simplify_mm: float = 0.45,
    max_dim: int = 720,
) -> bool:
    exe = deck_pipeline._find_eatstrace_cli()
    if not exe:
        fallback = Path(r"C:\git\eatstrace\build\Release\eatstrace-cli.exe")
        exe = str(fallback) if fallback.exists() else None
    if not exe:
        print("Error: eatstrace-cli.exe not found!")
        return False

    svg_out.parent.mkdir(parents=True, exist_ok=True)
    cmd = [
        exe,
        str(png_path),
        "-o",
        str(svg_out),
        "--preset",
        "low_poly",
        "--curves",
        "lines",
        "--palette",
        PALETTE_CSV,
        "--max-dim",
        str(max_dim),
        "--simplify",
        f"{simplify_mm:.3f}",
        "--seam-trap",
        "0.08",
        "--decimals",
        "1",
        "--no-bg-remove",
        "--backing-color",
        "#f3ead6",
    ]
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        print(f"  [EatsTrace FAIL] {png_path.name}: {res.stderr or res.stdout}")
        return False
    if res.stdout.strip():
        print(f"  {res.stdout.strip()}")
    return svg_out.exists()


def _triangulate_rings_parity(rings: List[List[Tuple[float, float]]]) -> List[Tuple[np.ndarray, np.ndarray]]:
    """Parity-accurate outer/hole grouping (handles islands-inside-holes cleanly) + earcut triangulation."""
    valid = []
    for r in rings:
        if len(r) >= 3 and abs(svg_to_evec._poly_signed_area(r)) >= 1e-3:
            valid.append(r)
    if not valid:
        return []

    areas = [abs(svg_to_evec._poly_signed_area(r)) for r in valid]
    bboxes = []
    for r in valid:
        xs = [p[0] for p in r]
        ys = [p[1] for p in r]
        bboxes.append((min(xs), min(ys), max(xs), max(ys)))

    n = len(valid)
    # Find immediate smallest enclosing parent for each ring
    parent = [-1] * n
    depth = [0] * n
    order = sorted(range(n), key=lambda i: areas[i], reverse=True)
    for pos_i, i in enumerate(order):
        px, py = valid[i][0]
        # Search smaller-to-larger among rings strictly larger than i
        best_p = -1
        for pos_j in range(pos_i - 1, -1, -1):
            j = order[pos_j]
            bx0, by0, bx1, by1 = bboxes[j]
            if px < bx0 or px > bx1 or py < by0 or py > by1:
                continue
            if svg_to_evec._point_in_poly(px, py, valid[j]):
                best_p = j
                break
        parent[i] = best_p
        depth[i] = 0 if best_p == -1 else depth[best_p] + 1

    # Even depth = outer fill ring; odd depth = hole belonging to its immediate even parent
    holes_by_outer: Dict[int, List[int]] = {i: [] for i in range(n) if depth[i] % 2 == 0}
    for i in range(n):
        if depth[i] % 2 == 1 and parent[i] in holes_by_outer:
            holes_by_outer[parent[i]].append(i)

    results = []
    for o_idx, h_list in holes_by_outer.items():
        ring_list = [valid[o_idx]] + [valid[h] for h in h_list]
        coords: List[float] = []
        hole_offsets: List[int] = []
        v_count = 0
        for ri, r in enumerate(ring_list):
            if ri > 0:
                hole_offsets.append(v_count)
            for px, py in r:
                coords.append(px)
                coords.append(py)
                v_count += 1
        if v_count < 3:
            continue
        pts_np = np.array(coords, dtype=np.float64).reshape(-1, 2)
        rings_np = np.array(hole_offsets + [v_count], dtype=np.uint32)
        tris = earcut.triangulate_float64(pts_np, rings_np)
        if len(tris) >= 3:
            results.append((pts_np, tris))
    return results


def measure_emshz_for_svg(svg_path: Path, q_max: int = 2047) -> dict:
    """Pack a straight-line SVG into EMSH v2/v3 (11-bit SoA delta-varint + zlib-9) and report exact stats."""
    svg_text = svg_path.read_text(encoding="utf-8")
    evec = svg_to_evec.svg_to_evec_bytes(svg_text)
    vw, vh, _gradients, shapes = svg_to_evec._parse_evec_shapes(evec)

    pal = Palette()
    sym = SymMesh()
    total_polys = 0

    for fill_argb, _stroke_argb, _stroke_w, _sflags, _fgi, _sgi, _minx, _miny, _maxx, _maxy, paths in shapes:
        if (fill_argb >> 24) == 0:
            continue
        rings: List[List[Tuple[float, float]]] = []
        for _closed, verbs in paths:
            pts: List[Tuple[float, float]] = []
            for v in verbs:
                if v[0] == 0:
                    if len(pts) >= 3:
                        rings.append(pts)
                    pts = [(v[1], v[2])]
                elif v[0] == 1:
                    pts.append((v[1], v[2]))
                elif v[0] == 2:
                    pts.append((v[5], v[6]))
            if len(pts) >= 3:
                rings.append(pts)
        if not rings:
            continue

        abgr = svg_to_evec._argb_to_abgr(fill_argb)
        cidx = pal.idx(abgr)

        for pts_np, tris in _triangulate_rings_parity(rings):
            base = len(sym.verts)
            for px, py in pts_np:
                sym.verts.append((float(px), float(py), cidx))
            for t in tris:
                sym.indices.append(base + int(t))
            total_polys += 1

    if not sym.verts or not sym.indices:
        return {"svg_bytes": svg_path.stat().st_size, "emshz_bytes": 0, "verts": 0, "tris": 0, "polys": 0}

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

    comp = zlib.compress(bytes(out), level=9)
    return {
        "svg_bytes": svg_path.stat().st_size,
        "emsh_raw_bytes": len(out),
        "emshz_bytes": len(comp),
        "verts": len(dedup_verts),
        "tris": len(dedup_indices) // 3,
        "polys": total_polys,
        "colors": len(pal.colors),
    }


def render_svg_polygons_to_image(svg_path: Path, out_w: int = 460, out_h: int = 345) -> Image.Image:
    """Parity-accurate Pillow 2x SSAA rasterizer for EatsTrace straight-line SVGs."""
    svg_text = svg_path.read_text(encoding="utf-8")
    evec = svg_to_evec.svg_to_evec_bytes(svg_text)
    vw, vh, _gradients, shapes = svg_to_evec._parse_evec_shapes(evec)

    ss = 2
    W, H = out_w * ss, out_h * ss
    sx = W / max(vw, 1e-4)
    sy = H / max(vh, 1e-4)

    img = Image.new("RGB", (W, H), (243, 234, 214))
    draw = ImageDraw.Draw(img)

    for fill_argb, _stroke_argb, _stroke_w, _sflags, _fgi, _sgi, _minx, _miny, _maxx, _maxy, paths in shapes:
        if (fill_argb >> 24) == 0:
            continue
        col = ((fill_argb >> 16) & 0xFF, (fill_argb >> 8) & 0xFF, fill_argb & 0xFF)
        rings: List[List[Tuple[float, float]]] = []
        for _closed, verbs in paths:
            pts: List[Tuple[float, float]] = []
            for v in verbs:
                if v[0] == 0:
                    if len(pts) >= 3:
                        rings.append(pts)
                    pts = [(v[1], v[2])]
                elif v[0] == 1:
                    pts.append((v[1], v[2]))
                elif v[0] == 2:
                    pts.append((v[5], v[6]))
            if len(pts) >= 3:
                rings.append(pts)
        if not rings:
            continue

        for pts_np, tris in _triangulate_rings_parity(rings):
            scaled = pts_np * np.array([sx, sy])
            for k in range(0, len(tris), 3):
                draw.polygon(
                    [tuple(scaled[tris[k]]), tuple(scaled[tris[k + 1]]), tuple(scaled[tris[k + 2]])],
                    fill=col,
                )

    return img.resize((out_w, out_h), Image.Resampling.LANCZOS)


def render_mirrored_card_preview(half_svg: Path, card_w: int = 460, card_h: int = 690) -> Image.Image:
    """Render a full double-headed card preview by mirroring the traced top-half court interior 180 deg."""
    card = Image.new("RGB", (card_w, card_h), (243, 234, 214))
    inner_x0, inner_y0 = int(card_w * 0.145), int(card_h * 0.095)
    inner_w = int(card_w * 0.71)
    half_h = int(card_h * 0.405)

    top_im = render_svg_polygons_to_image(half_svg, inner_w, half_h)
    bot_im = top_im.rotate(180)
    card.paste(top_im, (inner_x0, inner_y0))
    card.paste(bot_im, (inner_x0, inner_y0 + half_h))

    draw = ImageDraw.Draw(card)
    draw.rectangle([inner_x0 - 3, inner_y0 - 3, inner_x0 + inner_w + 3, inner_y0 + half_h * 2 + 3], outline=(20, 19, 18), width=3)
    return card


def main():
    ap = argparse.ArgumentParser(description="2-card v2 pilot for True Minimalist Low-Poly Victorian Steampunk deck.")
    ap.add_argument("--force", action="store_true", help="Regenerate Nano Banana v2 PNGs even if cached")
    ap.add_argument("--simplify", type=float, nargs="+", default=[0.35, 0.55, 0.80], help="EatsTrace simplify mm values")
    args = ap.parse_args()

    src_dir = Path("assets/deck_cards/steampunk_vector/png")
    out_dir = Path("assets/deck_cards/steampunk_lowpoly_pilot_v2")
    out_dir.mkdir(parents=True, exist_ok=True)

    api_key = deck_pipeline._load_gemini_api_key()
    if not api_key:
        print("Error: GEMINI_API_KEY not found.")
        sys.exit(1)

    anchors = ["spades_12_queen", "hearts_12_queen"]
    spades_lp_png = out_dir / "spades_12_queen_lowpoly_v2.png"

    print("=== Step 1: Nano Banana 3 Outline-Free Minimalist Low-Poly Restyle ===")
    for name in anchors:
        src_png = src_dir / f"{name}.png"
        dst_png = out_dir / f"{name}_lowpoly_v2.png"
        style_ref = spades_lp_png if name != "spades_12_queen" else None
        ok = restyle_card_nano_banana(name, src_png, dst_png, api_key, style_anchor_png=style_ref, force=args.force)
        if not ok:
            print(f"Failed to restyle {name}")
            sys.exit(1)

    print("\n=== Step 2: Crop Top-Half Court Interior & EatsTrace (--preset low_poly --curves lines) ===")
    summary_rows = []
    for name in anchors:
        lp_png = out_dir / f"{name}_lowpoly_v2.png"
        half_png = crop_top_half_court_interior(lp_png, out_dir / f"{name}_top_half.png")
        for simp in args.simplify:
            tag = f"s{int(round(simp * 100)):02d}"
            svg_path = out_dir / f"{name}_half_{tag}.svg"
            if not trace_lowpoly_svg(half_png, svg_path, simplify_mm=simp):
                sys.exit(1)
            st = measure_emshz_for_svg(svg_path)
            summary_rows.append((name, simp, st, svg_path))
            print(
                f"  [{name} top-half | simplify={simp:.2f}mm] "
                f"SVG={st['svg_bytes']/1024:.1f}KB | "
                f"Half EMSHZ={st['emshz_bytes']/1024:.1f}KB ({st['tris']} tris, {st['verts']} verts, {st['polys']} polys)"
            )

    print("\n=== Step 3: Projected Full 54-Card Deck EMSHZ Size ===")
    for simp in args.simplify:
        rows_s = [r for r in summary_rows if abs(r[1] - simp) < 1e-6]
        avg_half_court = sum(r[2]["emshz_bytes"] for r in rows_s) / len(rows_s)
        # 12 mirrored courts (1 half each) + 4 aces (~0.9x half-court) + 2 jokers (~1.2x half-court) + ~6KB instanced spots/frames/ranks
        proj_emshz = (12 * avg_half_court) + (4 * avg_half_court * 0.9) + (2 * avg_half_court * 1.2) + 6144
        proj_eats = proj_emshz * 4 / 3 + 1024
        print(
            f"  simplify={simp:.2f}mm -> avg half-court={avg_half_court/1024:.1f} KB | "
            f"projected 54-card EMSHZ={proj_emshz/1024:.1f} KB | projected .eats={proj_eats/1024:.1f} KB"
        )

    print("\n=== Step 4: Rendering Visual Comparison Sheet ===")
    card_w, card_h = 460, 690
    pad = 24
    header_h = 44
    cols = 2 + len(args.simplify)
    rows = len(anchors)
    sheet_w = pad + cols * (card_w + pad)
    sheet_h = pad + rows * (card_h + header_h + pad)
    sheet = Image.new("RGB", (sheet_w, sheet_h), (28, 30, 34))
    draw = ImageDraw.Draw(sheet)

    for ri, name in enumerate(anchors):
        y0 = pad + ri * (card_h + header_h + pad)
        orig_im = Image.open(src_dir / f"{name}.png").convert("RGB").resize((card_w, card_h), Image.Resampling.LANCZOS)
        lp_im = Image.open(out_dir / f"{name}_lowpoly_v2.png").convert("RGB").resize((card_w, card_h), Image.Resampling.LANCZOS)

        items = [
            (f"{name} - Original Raster", orig_im),
            (f"{name} - Nano Banana Minimal Low-Poly", lp_im),
        ]
        for simp in args.simplify:
            r_match = [r for r in summary_rows if r[0] == name and abs(r[1] - simp) < 1e-6][0]
            st, svg_p = r_match[2], r_match[3]
            half_kb = st["emshz_bytes"] / 1024.0
            tris = st["tris"]
            vec_im = render_mirrored_card_preview(svg_p, card_w, card_h)
            items.append((f"Mirrored EMSH ({simp:.2f}mm) | {half_kb:.1f}KB ({tris} tris)", vec_im))

        for ci, (label, im) in enumerate(items):
            x0 = pad + ci * (card_w + pad)
            draw.text((x0 + 4, y0 + 12), label, fill=(235, 232, 222))
            sheet.paste(im, (x0, y0 + header_h))

    comp_path = out_dir / "pilot_v2_comparison.jpg"
    sheet.save(comp_path, "JPEG", quality=92)
    print(f"Saved comparison sheet: {comp_path}")


if __name__ == "__main__":
    main()

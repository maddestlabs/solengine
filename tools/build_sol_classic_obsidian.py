#!/usr/bin/env python3
"""
tools/build_sol_classic_obsidian.py

Builds "Sol Classic Obsidian" (decks/sol_classic_obsidian.eats) directly from the
authentic Classic Victorian vector artwork (decks/classic_svg.svg), purpose-built
for a matte black PVC + metallic foil aesthetic:

- Matte Obsidian Black (#13151A) card substrate
- Crisp Silver-White (#DCE2EE) Spade/Club pips, corner indices, and court frames
- Luminous Crimson (#E83044) Heart/Diamond pips, indices, and red court accents
- Two-tone Cobalt (#2684E6) & Light Sky-Blue (#6BC0FF) court robes & crowns
- Explicit Silver-Gray (#C8D0DC) vector fill polygons for enclosed court faces,
  hands, hair, beards, and white garment bands (extracted via morphological
  gap-sealed contour tracing on the native 750x1050 vector cells)
- Dark Obsidian Charcoal (#12151C) facial & garment linework on top of the silver
  faces and blue robes (positive polarity — zero X-ray inversion!)

Outputs compact GPU-ready EMSH v2 (.eats) using the same instancing, 180-degree
court mirroring, and 11-bit quantization pipeline as tools/build_sol_classic.py.
"""

import argparse
import base64
import math
import struct
import zlib
from pathlib import Path
from typing import Dict, List, Optional, Tuple

import cv2
import mapbox_earcut as earcut
import numpy as np

from build_sol_classic import (
    COLOR_OVERRIDE,
    Palette,
    SymMesh,
    _normalize_subpaths,
    _shape_signature,
    _write_var_u32,
    _zigzag,
    extract_subpaths_simplified,
)
from svg_to_evec import _argb_to_abgr, _parse_evec_shapes, svg_to_evec_bytes

# Obsidian Foil Palette (ARGB)
COL_OBSIDIAN_BG   = 0xFF13151A  # Matte black PVC substrate
COL_DARK_LINE     = 0xFF101319  # Dark charcoal facial/garment linework
COL_SILVER_FOIL   = 0xFFDCE2EE  # Crisp silver-white pips, indices & court border
COL_SILVER_FACE   = 0xFFC6CEDB  # Alabaster / silver-gray court faces, hands & white collars
COL_CRIMSON_FOIL  = 0xFFE83044  # Vivid metallic crimson (Hearts, Diamonds, red court accents)
COL_COBALT_FOIL   = 0xFF2886E8  # Rich cobalt blue foil (court blue accents)
COL_SKYBLUE_FOIL  = 0xFF6AC0FF  # Luminous light/sky blue foil (court gold/yellow accents)


def _is_near_black(rgb: int) -> bool:
    r, g, b = (rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF
    return r < 24 and g < 24 and b < 24


def _is_near_white(rgb: int) -> bool:
    r, g, b = (rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF
    return r > 235 and g > 235 and b > 235


def _extract_court_enclosed_silver_polygons(
    cell_records: list,
    cell_w: float,
    cell_h: float,
) -> List[List[Tuple[float, float]]]:
    """
    Rasterizes all non-plate artwork of a court card onto a native-res mask,
    seals 1-4px outline gaps via morphological closing, flood-fills exterior
    background from the outer border + extreme inner corners of the court frame,
    and traces clean simplified contours for every enclosed unfilled region
    (faces, hair, beards, collars, white garment panels) in the TOP HALF of the
    card (which EMSH v2 mirrors 180 degrees to the bottom half).
    """
    W, H = int(round(cell_w)), int(round(cell_h))
    ink = np.zeros((H, W), dtype=np.uint8)
    frame_box = None

    for rec in cell_records:
        has_fill, fill_col, has_stroke, stroke_col, sw, lmin_x, lmin_y, bw, bh, subpaths = rec
        rgb_f = fill_col & 0xFFFFFF
        # Skip the full-card white plate
        if has_fill and _is_near_white(rgb_f) and bw > cell_w * 0.85 and bh > cell_h * 0.85:
            continue
        # Detect the outer rectangular court frame
        if bw > cell_w * 0.55 and bh > cell_h * 0.65:
            frame_box = (lmin_x, lmin_y, lmin_x + bw, lmin_y + bh)

        # Draw all fills (except white fills which are hands/dots) and all strokes into ink mask
        if has_fill and not _is_near_white(rgb_f):
            polys = []
            for _closed, pts in subpaths:
                if len(pts) >= 3:
                    arr = np.round(np.array(pts, dtype=np.float32)).astype(np.int32)
                    polys.append(arr)
            if polys:
                cv2.fillPoly(ink, polys, 255)
        if has_stroke:
            thick = max(2, int(round(sw * 1.15)))
            for closed, pts in subpaths:
                if len(pts) >= 2:
                    arr = np.round(np.array(pts, dtype=np.float32)).astype(np.int32)
                    cv2.polylines(ink, [arr], closed, 255, thickness=thick, lineType=cv2.LINE_8)

    # Court box interior bounds
    if frame_box is not None:
        fx0, fy0, fx1, fy1 = frame_box
        ix0, iy0 = int(round(fx0 + 4)), int(round(fy0 + 4))
        ix1, iy1 = int(round(fx1 - 4)), int(round(fy1 - 4))
    else:
        ix0, iy0 = int(round(W * 0.14)), int(round(H * 0.10))
        ix1, iy1 = int(round(W * 0.86)), int(round(H * 0.90))

    # Seal 1-5px hairline gaps in court outlines using morphological closing on the ink mask
    k_close = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (7, 7))
    sealed_ink = cv2.morphologyEx(ink, cv2.MORPH_CLOSE, k_close)
    # Also dilate ink by 1px to guarantee zero diagonal leaks
    k_dil = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (3, 3))
    barrier = cv2.dilate(sealed_ink, k_dil, iterations=1)

    # Flood-fill exterior paper from the 4 outer edges + the 4 extreme inner corners of the court box
    ff_mask = np.zeros((H + 2, W + 2), dtype=np.uint8)
    ff_mask[1:-1, 1:-1] = (barrier > 0).astype(np.uint8)
    exterior = np.zeros((H, W), dtype=np.uint8)

    def seed_flood(sx: int, sy: int) -> None:
        if 0 <= sx < W and 0 <= sy < H and ff_mask[sy + 1, sx + 1] == 0:
            cv2.floodFill(exterior, ff_mask, (sx, sy), 255, flags=4 | (255 << 8))

    # Outer border seeds
    seed_flood(2, 2)
    seed_flood(W - 3, 2)
    seed_flood(2, H - 3)
    seed_flood(W - 3, H - 3)

    # Extreme inner corners of the court frame (always empty background around head & corner pip)
    corner_offsets = [
        (ix0 + 10, iy0 + 10),
        (ix1 - 10, iy0 + 10),
        (ix0 + 10, iy1 - 10),
        (ix1 - 10, iy1 - 10),
        (ix0 + 28, iy0 + 10),
        (ix1 - 28, iy1 - 10),
    ]
    for sx, sy in corner_offsets:
        seed_flood(sx, sy)

    # Expand exterior by 2px into non-ink pixels so silhouette edges stay tight
    ext_dil = cv2.dilate(exterior, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (5, 5)), iterations=1)
    exterior = np.where((ext_dil > 0) & (ink == 0), 255, exterior).astype(np.uint8)

    # Enclosed unfilled regions inside the court box (not ink and not exterior)
    enclosed = np.zeros((H, W), dtype=np.uint8)
    enclosed[iy0:iy1, ix0:ix1] = np.where(
        (ink[iy0:iy1, ix0:ix1] == 0) & (exterior[iy0:iy1, ix0:ix1] == 0),
        255,
        0,
    ).astype(np.uint8)

    # Slight 2px dilation of enclosed regions under the strokes so zero 1px dark seam appears
    # between the silver fill and the overlying dark facial/collar strokes!
    enclosed = cv2.dilate(enclosed, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (5, 5)), iterations=1)
    # Clip strictly inside the court frame and outside the exterior background
    enclosed[exterior > 0] = 0
    enclosed[:iy0, :] = 0
    enclosed[iy1:, :] = 0
    enclosed[:, :ix0] = 0
    enclosed[:, ix1:] = 0

    # Restrict to top half (+ slight overlap across midline) since EMSH v2 mirrors 180 deg!
    mid_y = H // 2
    enclosed[mid_y + 10 :, :] = 0

    contours, _hier = cv2.findContours(enclosed, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
    out_polys: List[List[Tuple[float, float]]] = []
    for cnt in contours:
        area = cv2.contourArea(cnt)
        if area < 45.0:
            continue
        approx = cv2.approxPolyDP(cnt, epsilon=1.6, closed=True)
        if len(approx) >= 3:
            pts = [(float(p[0][0]), float(p[0][1])) for p in approx]
            out_polys.append(pts)
    return out_polys


def convert_classic_svg_to_obsidian_emsh_v2(
    svg_text: str,
    spot_tol: float = 1.6,
    spot_rdp: float = 1.0,
    court_tol: float = 3.2,
    court_rdp: float = 2.0,
    court_min_bbox: float = 5.0,
    court_min_area: float = 12.0,
    q_max: int = 2047,
    strip_king_mustaches: bool = True,
) -> Tuple[bytes, dict, list, float, float]:
    raw_evec = svg_to_evec_bytes(svg_text)
    parsed = _parse_evec_shapes(raw_evec)
    if len(parsed) == 4:
        vw, vh, _grads, shapes = parsed
    else:
        vw, vh, shapes = parsed

    cols, rows = 9, 6
    cell_w = vw / float(cols)
    cell_h = vh / float(rows)
    cell_count = cols * rows
    pal = Palette()

    # Step 1: Collect shapes per card cell
    cell_shapes: List[list] = [[] for _ in range(cell_count)]
    for sh in shapes:
        if len(sh) >= 11:
            fill_col, stroke_col, sw, sflags, _fg, _sg, min_x, min_y, max_x, max_y, t_paths = sh[:11]
        else:
            fill_col, stroke_col, sw, sflags, min_x, min_y, max_x, max_y, t_paths = sh[:9]
        has_fill = (sflags & 1) != 0 and ((fill_col >> 24) & 0xFF) > 0
        has_stroke = (sflags & 2) != 0 and sw > 0.0 and ((stroke_col >> 24) & 0xFF) > 0
        if not has_fill and not has_stroke:
            continue
        pad = (sw * 0.5) if has_stroke else 0.0
        c0 = max(0, min(cols - 1, int(math.floor((min_x - pad) / cell_w))))
        c1 = max(0, min(cols - 1, int(math.floor((max_x + pad) / cell_w))))
        r0 = max(0, min(rows - 1, int(math.floor((min_y - pad) / cell_h))))
        r1 = max(0, min(rows - 1, int(math.floor((max_y + pad) / cell_h))))
        for r in range(r0, r1 + 1):
            for c in range(c0, c1 + 1):
                cell_shapes[r * cols + c].append((fill_col, stroke_col, sw, sflags, min_x, min_y, max_x, max_y, t_paths))

    prepared_cells: List[list] = [[] for _ in range(cell_count)]
    sig_counts: Dict[Tuple, int] = {}
    culled_micro = 0
    mirrored_dropped = 0

    for cidx in range(cell_count):
        r = cidx // cols
        c = cidx % cols
        ox = c * cell_w
        oy = r * cell_h
        is_court = (cidx < 52) and ((cidx % 13) >= 10)
        tol = court_tol if is_court else spot_tol
        rdp = court_rdp if is_court else spot_rdp
        min_bbox = court_min_bbox if is_court else 0.0

        # Pre-extract local shapes for court silhouette tracing
        raw_court_records = []
        if is_court:
            for sh in cell_shapes[cidx]:
                fill_col, stroke_col, sw, sflags, min_x, min_y, max_x, max_y, t_paths = sh
                has_fill = (sflags & 1) != 0 and ((fill_col >> 24) & 0xFF) > 0
                has_stroke = (sflags & 2) != 0 and sw > 0.0 and ((stroke_col >> 24) & 0xFF) > 0
                lmin_x, lmax_x = min_x - ox, max_x - ox
                lmin_y, lmax_y = min_y - oy, max_y - oy
                bw, bh = lmax_x - lmin_x, lmax_y - lmin_y
                local_paths = []
                for closed, verbs in t_paths:
                    lverbs = []
                    for v in verbs:
                        if v[0] in (0, 1):
                            lverbs.append((v[0], v[1] - ox, v[2] - oy))
                        else:
                            lverbs.append((2, v[1] - ox, v[2] - oy, v[3] - ox, v[4] - oy, v[5] - ox, v[6] - oy))
                    local_paths.append((closed, lverbs))
                subpaths = extract_subpaths_simplified(local_paths, 1.5, 0.8)
                if subpaths:
                    raw_court_records.append((has_fill, fill_col, has_stroke, stroke_col, sw, lmin_x, lmin_y, bw, bh, subpaths))

        court_silver_polys = (
            _extract_court_enclosed_silver_polygons(raw_court_records, cell_w, cell_h)
            if is_court else []
        )
        silver_injected = False

        for sh in cell_shapes[cidx]:
            fill_col, stroke_col, sw, sflags, min_x, min_y, max_x, max_y, t_paths = sh
            has_fill = (sflags & 1) != 0 and ((fill_col >> 24) & 0xFF) > 0
            has_stroke = (sflags & 2) != 0 and sw > 0.0 and ((stroke_col >> 24) & 0xFF) > 0

            lmin_x, lmax_x = min_x - ox, max_x - ox
            lmin_y, lmax_y = min_y - oy, max_y - oy
            bw = lmax_x - lmin_x
            bh = lmax_y - lmin_y

            if is_court and bw < min_bbox and bh < min_bbox:
                culled_micro += 1
                continue

            # Strip mustache shapes on K♠ (12), K♣ (38), K♦ (51) so all 4 Kings match clean K♥ look
            if strip_king_mustaches and cidx in (12, 38, 51):
                if has_fill and has_stroke and (fill_col & 0xFFFFFF) == 0x061974:
                    if 255.0 <= lmin_y <= 285.0 and 28.0 <= bw <= 46.0 and 15.0 <= bh <= 20.0:
                        culled_micro += 1
                        continue

            is_plate = has_fill and _is_near_white(fill_col & 0xFFFFFF) and bw > cell_w * 0.85 and bh > cell_h * 0.85
            is_court_frame = is_court and bw > cell_w * 0.55 and bh > cell_h * 0.65

            is_half = False
            if is_court:
                mid_y = cell_h * 0.5
                spans_both = (lmin_y < mid_y - 120.0) and (lmax_y > mid_y + 120.0)
                if spans_both:
                    is_half = False
                elif lmin_y >= mid_y - 4.0:
                    mirrored_dropped += 1
                    continue
                elif lmax_y <= mid_y + 18.0:
                    is_half = True

            local_paths = []
            for closed, verbs in t_paths:
                lverbs = []
                for v in verbs:
                    if v[0] in (0, 1):
                        lverbs.append((v[0], v[1] - ox, v[2] - oy))
                    else:
                        lverbs.append((2, v[1] - ox, v[2] - oy, v[3] - ox, v[4] - oy, v[5] - ox, v[6] - oy))
                local_paths.append((closed, lverbs))

            min_dim = min(bw, bh)
            if min_dim < 60.0:
                eff_tol = min(tol, max(0.30, min_dim * 0.04))
                eff_rdp = min(rdp, max(0.20, min_dim * 0.03))
            else:
                eff_tol = tol
                eff_rdp = rdp
            subpaths = extract_subpaths_simplified(local_paths, eff_tol, eff_rdp)
            if not subpaths:
                continue

            # Remap fill & stroke colors to Obsidian Foil palette!
            new_fill = fill_col
            new_stroke = stroke_col
            in_court_interior = is_court and (lmin_x > 105.0 and lmax_x < cell_w - 105.0 and lmin_y > 85.0 and lmax_y < cell_h - 85.0)
            is_inner_corner_pip = is_court and has_fill and not has_stroke and _is_near_black(fill_col & 0xFFFFFF) and (
                (lmin_x < 245.0 and lmin_y < 290.0 and bw > 40.0 and bh > 40.0) or
                (lmax_x > cell_w - 245.0 and lmax_y > cell_h - 290.0 and bw > 40.0 and bh > 40.0)
            )

            if has_fill:
                frgb = fill_col & 0xFFFFFF
                if is_plate:
                    new_fill = COL_OBSIDIAN_BG
                elif _is_near_white(frgb):
                    new_fill = COL_SILVER_FACE
                elif _is_near_black(frgb):
                    if not is_court or not in_court_interior or is_inner_corner_pip:
                        new_fill = COL_SILVER_FOIL
                    else:
                        new_fill = COL_DARK_LINE
                elif frgb == 0xCC0000:
                    new_fill = COL_CRIMSON_FOIL
                elif frgb == 0x061974:
                    new_fill = COL_COBALT_FOIL
                elif frgb == 0xFFCF40:
                    new_fill = COL_SKYBLUE_FOIL

            if has_stroke:
                srgb = stroke_col & 0xFFFFFF
                if is_court_frame:
                    new_stroke = COL_SILVER_FOIL
                elif _is_near_white(srgb):
                    new_stroke = COL_SILVER_FACE
                elif srgb == 0xCC0000:
                    new_stroke = COL_CRIMSON_FOIL
                elif srgb == 0xFFCF40:
                    new_stroke = COL_SKYBLUE_FOIL
                else:
                    # Court facial/robe outlines (#061974 / #000000) stay dark obsidian charcoal
                    # on top of silver faces & blue robes; non-court strokes become silver foil
                    new_stroke = COL_DARK_LINE if (is_court and in_court_interior) else COL_SILVER_FOIL

            f_idx = pal.idx(_argb_to_abgr(new_fill)) if has_fill else -1
            s_idx = pal.idx(_argb_to_abgr(new_stroke)) if has_stroke else -1

            n_pts = sum(len(p[1]) for p in subpaths)
            is_inst_candidate = (has_fill and not has_stroke and bw > 4.0 and bh > 4.0 and n_pts >= 6)
            sig_up = sig_180 = None
            if is_inst_candidate:
                sig_up = _shape_signature(subpaths, lmin_x, lmin_y, bw, bh, rot180=False)
                sig_180 = _shape_signature(subpaths, lmin_x, lmin_y, bw, bh, rot180=True)
                canon = min(sig_up, sig_180)
                sig_counts[canon] = sig_counts.get(canon, 0) + 1

            prepared_cells[cidx].append(
                (is_half, has_fill, f_idx, has_stroke, s_idx, sw, lmin_x, lmin_y, bw, bh, subpaths, sig_up, sig_180)
            )

            # Immediately after the matte-black card plate, inject the silver-gray enclosed court
            # face/collar/hair vector polygons so all court fills & dark facial lines draw cleanly on top!
            if is_plate and is_court and not silver_injected and court_silver_polys:
                silver_injected = True
                sf_idx = pal.idx(_argb_to_abgr(COL_SILVER_FACE))
                for poly in court_silver_polys:
                    pxs = [p[0] for p in poly]
                    pys = [p[1] for p in poly]
                    pmin_x, pmax_x = min(pxs), max(pxs)
                    pmin_y, pmax_y = min(pys), max(pys)
                    prepared_cells[cidx].append(
                        (True, True, sf_idx, False, -1, 0.0, pmin_x, pmin_y, pmax_x - pmin_x, pmax_y - pmin_y, [(True, poly)], None, None)
                    )

    # Step 2: Build shared symbols & instances (identical EMSH v2 encoder as build_sol_classic.py)
    symbols: List[SymMesh] = []
    shared_sig_to_sym: Dict[Tuple, Tuple[int, Tuple]] = {}
    cell_instances: List[List[Tuple[int, int, int, float, float, float, float, float]]] = [[] for _ in range(cell_count)]
    shared_instances_used = 0

    for cidx in range(cell_count):
        is_court = (cidx < 52) and ((cidx % 13) >= 10)
        min_area = court_min_area if is_court else 0.2

        inline_base = SymMesh()
        inline_half = SymMesh()
        half_shared_insts: List[Tuple[int, int, int, float, float, float, float, float]] = []

        def flush_inline_base() -> None:
            nonlocal inline_base
            if inline_base.verts and inline_base.indices:
                sidx = len(symbols)
                symbols.append(inline_base)
                cell_instances[cidx].append((sidx, COLOR_OVERRIDE, 0, 0.0, 0.0, 1.0, 1.0, 0.0))
                inline_base = SymMesh()

        for rec in prepared_cells[cidx]:
            is_half, has_fill, f_idx, has_stroke, s_idx, sw, lmin_x, lmin_y, bw, bh, subpaths, sig_up, sig_180 = rec
            if sig_up is not None:
                canon = min(sig_up, sig_180)
                if sig_counts.get(canon, 0) >= 2:
                    if canon not in shared_sig_to_sym:
                        norm_sp = _normalize_subpaths(subpaths, lmin_x, lmin_y, bw, bh)
                        sm = SymMesh()
                        sm.add_fill(norm_sp, COLOR_OVERRIDE, min_ring_area=1e-7)
                        if sm.verts and sm.indices:
                            sym_i = len(symbols)
                            symbols.append(sm)
                            shared_sig_to_sym[canon] = (sym_i, sig_up)
                        else:
                            shared_sig_to_sym[canon] = (-1, sig_up)
                    sym_i, stored_sig = shared_sig_to_sym[canon]
                    if sym_i >= 0:
                        shared_instances_used += 1
                        if sig_up == stored_sig:
                            inst = (sym_i, f_idx, 0, lmin_x, lmin_y, bw, bh, 0.0)
                        else:
                            inst = (sym_i, f_idx, 0, lmin_x + bw, lmin_y + bh, bw, bh, math.pi)
                        if is_half:
                            half_shared_insts.append(inst)
                        else:
                            flush_inline_base()
                            cell_instances[cidx].append(inst)
                        continue

            target = inline_half if is_half else inline_base
            if has_fill:
                target.add_fill(subpaths, f_idx, min_area)
            if has_stroke:
                target.add_stroke(subpaths, sw, s_idx)

        flush_inline_base()

        if inline_half.verts and inline_half.indices:
            half_sym_idx = len(symbols)
            symbols.append(inline_half)
            cell_instances[cidx].append((half_sym_idx, COLOR_OVERRIDE, 0, 0.0, 0.0, 1.0, 1.0, 0.0))
            cell_instances[cidx].append((half_sym_idx, COLOR_OVERRIDE, 0, cell_w, cell_h, 1.0, 1.0, math.pi))

        for sym_i, col_ov, flags, tx, ty, sx, sy, rot in half_shared_insts:
            cell_instances[cidx].append((sym_i, col_ov, flags, tx, ty, sx, sy, rot))
            rot2 = (rot + math.pi) % (2.0 * math.pi)
            cell_instances[cidx].append((sym_i, col_ov, flags, cell_w - tx, cell_h - ty, sx, sy, rot2))

    # Step 3: Serialize compact EMSH v3 binary (exact layout for VectorMesh::parse)
    out = bytearray()
    out.extend(b"EMSH")
    out.extend(struct.pack("<HHffI", 3, 0, vw, vh, cell_count))
    out.extend(struct.pack("<H", len(pal.colors)))
    for abgr in pal.colors:
        out.extend(struct.pack("<I", abgr))
    out.extend(struct.pack("<H", len(symbols)))

    total_verts = 0
    total_tris = 0
    for sym in symbols:
        xs = [v[0] for v in sym.verts]
        ys = [v[1] for v in sym.verts]
        min_x, max_x = min(xs), max(xs)
        min_y, max_y = min(ys), max(ys)
        span_x = max(1e-6, max_x - min_x)
        span_y = max(1e-6, max_y - min_y)

        dedup_map: Dict[Tuple[int, int, int], int] = {}
        dedup_verts: List[Tuple[int, int, int]] = []
        remap: List[int] = [0] * len(sym.verts)
        for i, (vx, vy, cidx_v) in enumerate(sym.verts):
            qx = max(0, min(q_max, int(round(((vx - min_x) / span_x) * q_max))))
            qy = max(0, min(q_max, int(round(((vy - min_y) / span_y) * q_max))))
            key = (qx, qy, cidx_v & 0xFF)
            ni = dedup_map.get(key)
            if ni is None:
                ni = len(dedup_verts)
                dedup_map[key] = ni
                dedup_verts.append(key)
            remap[i] = ni

        dedup_indices: List[int] = []
        for k in range(0, len(sym.indices), 3):
            a = remap[sym.indices[k]]
            b = remap[sym.indices[k + 1]]
            c = remap[sym.indices[k + 2]]
            if a != b and b != c and a != c:
                dedup_indices.extend((a, b, c))

        total_verts += len(dedup_verts)
        total_tris += len(dedup_indices) // 3

        out.extend(struct.pack("<ffffHIH", min_x, min_y, max_x, max_y, len(dedup_verts), len(dedup_indices), q_max))
        prev = 0
        for qx, _qy, _cidx in dedup_verts:
            _write_var_u32(out, _zigzag(qx - prev))
            prev = qx
        prev = 0
        for _qx, qy, _cidx in dedup_verts:
            _write_var_u32(out, _zigzag(qy - prev))
            prev = qy
        for _qx, _qy, cidx_v in dedup_verts:
            out.append(cidx_v)
        prev = 0
        for idx in dedup_indices:
            _write_var_u32(out, _zigzag(idx - prev))
            prev = idx

    for insts in cell_instances:
        out.extend(struct.pack("<ffffH", 0.0, 0.0, cell_w, cell_h, len(insts)))
        for sym_idx, col_ov, flags, tx, ty, sx, sy, rot in insts:
            out.extend(struct.pack("<HBBfffff", sym_idx, col_ov & 0xFF, flags & 0xFF, tx, ty, sx, sy, rot))

    stats = {
        "palette_colors": len(pal.colors),
        "total_symbols": len(symbols),
        "shared_symbols": len(shared_sig_to_sym),
        "shared_instances": shared_instances_used,
        "stored_verts": total_verts,
        "stored_tris": total_tris,
        "culled_micro_shapes": culled_micro,
        "mirrored_bottom_shapes_dropped": mirrored_dropped,
    }
    return bytes(out), stats, (pal.colors, symbols, cell_instances), cell_w, cell_h


def render_preview_sheet(pal_colors, symbols, cell_instances, cell_w: float, cell_h: float, out_png: Path) -> None:
    """Renders a 4x4 contact sheet of all 12 court cards + 4 sample pip cards for visual verification."""
    # Cards: J/Q/K of Spades (10,11,12), Hearts (23,24,25), Clubs (36,37,38), Diamonds (49,50,51)
    # plus A♠ (0), 7♥ (19), 5♣ (30), A♦ (39)
    sample_cells = [10, 11, 12, 0, 23, 24, 25, 19, 36, 37, 38, 30, 49, 50, 51, 39]
    tw, th = 225, 315
    sx_card, sy_card = tw / cell_w, th / cell_h
    pad = 12
    sheet = np.full((4 * (th + pad) + pad, 4 * (tw + pad) + pad, 3), 38, dtype=np.uint8)

    for idx_i, cidx in enumerate(sample_cells):
        img = np.full((th, tw, 3), 38, dtype=np.uint8)
        for sym_idx, col_ov, _flags, tx, ty, sx, sy, rot in cell_instances[cidx]:
            sym = symbols[sym_idx]
            ca, sa = math.cos(rot), math.sin(rot)
            v_arr = np.empty((len(sym.verts), 2), dtype=np.float32)
            for vi, (vx, vy, _ci) in enumerate(sym.verts):
                x1 = vx * sx
                y1 = vy * sy
                x2 = x1 * ca - y1 * sa + tx
                y2 = x1 * sa + y1 * ca + ty
                v_arr[vi, 0] = x2 * sx_card
                v_arr[vi, 1] = y2 * sy_card

            # Group triangles by color
            tris_by_col: Dict[int, list] = {}
            for k in range(0, len(sym.indices), 3):
                i0, i1, i2 = sym.indices[k], sym.indices[k + 1], sym.indices[k + 2]
                c_i = col_ov if col_ov != COLOR_OVERRIDE else sym.verts[i0][2]
                abgr = pal_colors[c_i]
                bgr = ((abgr >> 16) & 0xFF, (abgr >> 8) & 0xFF, abgr & 0xFF)
                tris_by_col.setdefault(bgr, []).append(
                    np.round(np.array([v_arr[i0], v_arr[i1], v_arr[i2]])).astype(np.int32)
                )
            for bgr, tlist in tris_by_col.items():
                cv2.fillPoly(img, tlist, bgr, lineType=cv2.LINE_AA)

        rr, cc = idx_i // 4, idx_i % 4
        y0 = pad + rr * (th + pad)
        x0 = pad + cc * (tw + pad)
        sheet[y0 : y0 + th, x0 : x0 + tw] = img

    out_png.parent.mkdir(parents=True, exist_ok=True)
    cv2.imwrite(str(out_png), sheet)
    print(f"Wrote preview contact sheet: {out_png}")


def main() -> None:
    ap = argparse.ArgumentParser(description="Build Sol Classic Obsidian EMSH v2 deck from Classic Victorian SVG.")
    ap.add_argument("--svg", default="decks/classic_svg.svg", help="Input Classic Victorian SVG")
    ap.add_argument("-o", "--out", default="decks/sol_classic_obsidian.eats", help="Output .eats path")
    ap.add_argument("--preview", default="", help="Optional preview contact sheet PNG path")
    args = ap.parse_args()

    svg_text = Path(args.svg).read_text(encoding="utf-8")
    raw_emsh, stats, render_data, cell_w, cell_h = convert_classic_svg_to_obsidian_emsh_v2(svg_text)
    comp = zlib.compress(raw_emsh, level=9)
    b64 = base64.b64encode(comp).decode("ascii")

    eats_content = f'''# SolEngine Deck Recipe — Sol Classic Obsidian (Matte Black & Metallic Foil EMSH v2)
# Classic Victorian artwork re-mastered for matte black PVC & metallic foil:
# obsidian black substrate, alabaster/silver-gray court faces with dark charcoal linework,
# crisp silver-white black-suit pips, crimson hearts & diamonds, and cobalt/sky-blue court robes.

sol.define_deck({{
    id: "sol_classic_obsidian",
    name: "Sol Classic Obsidian",
    author: "Public Domain CC0 / Maddest Labs",
    description: "Matte black & metallic foil Classic Victorian deck with silver court faces and cobalt/crimson foil accents.",
    version: 1
}})

deck_blob = """{b64}"""

sol.set_deck(deck_blob, {{
    format: "emshz",
    card_w: 360,
    card_h: 504,
    theme_id: "sol_classic_obsidian"
}})
'''
    out_path = Path(args.out)
    out_path.write_text(eats_content, encoding="utf-8")
    print(f"Wrote {out_path}:")
    print(f"  Stats       : {stats}")
    print(f"  Raw EMSH v2 : {len(raw_emsh):,} bytes ({len(raw_emsh)/1024:.1f} KB)")
    print(f"  EMSHZ (zlib): {len(comp):,} bytes ({len(comp)/1024:.1f} KB)")
    print(f"  .eats total : {len(eats_content):,} bytes ({len(eats_content)/1024:.1f} KB)")

    if args.preview:
        render_preview_sheet(render_data[0], render_data[1], render_data[2], cell_w, cell_h, Path(args.preview))


if __name__ == "__main__":
    main()

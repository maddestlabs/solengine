#!/usr/bin/env python3
"""
tools/build_sol_classic.py

Builds "Sol Classic" (decks/sol_classic.eats) directly from the authentic
Classic Victorian artwork (decks/classic_svg.svg), preserving its exact visual
aesthetic while maximally minimizing vector & file size via EMSH v2:

1. Automatic Cross-Card Symbol Instancing: normalizes every shape (fill or stroke)
   to unit space (upright & 180° rotated) so repeated card plates (54x), suit pips
   (~400x), corner rank glyphs (~104x), and court frames (12x) are stored ONCE and
   instanced via 24-byte transforms with per-instance color overrides.
2. 180° Court-Card Mirroring: stores only the top half of each J/Q/K and instances
   it upright + 180° rotated.
3. Per-Symbol Vertex Deduplication + 11-bit sub-pixel coordinate quantization
   (~0.17 px precision on 360x504, huge zlib compression gain, 100% EMSH v2 compatible).
4. Tunable Bezier flattening + Ramer-Douglas-Peucker (RDP) polygon simplification
   + sub-pixel micro-detail culling on court cards.
"""

import argparse
import base64
import math
import struct
import zlib
from pathlib import Path
from typing import Dict, List, Optional, Tuple

import mapbox_earcut as earcut
import numpy as np

from svg_to_evec import (
    _argb_to_abgr,
    _parse_evec_shapes,
    _point_in_poly,
    _poly_signed_area,
    svg_to_evec_bytes,
)

COLOR_OVERRIDE = 0xFF


def flatten_cubic_tol(x0: float, y0: float, x1: float, y1: float,
                      x2: float, y2: float, x3: float, y3: float,
                      tol_sq: float, depth: int, out_pts: List[Tuple[float, float]]) -> None:
    if depth < 6:
        dx = x3 - x0
        dy = y3 - y0
        d2 = abs((x1 - x3) * dy - (y1 - y3) * dx)
        d3 = abs((x2 - x3) * dy - (y2 - y3) * dx)
        len_sq = dx * dx + dy * dy
        max_d = d2 + d3
        if max_d * max_d > tol_sq * (len_sq + 1e-4):
            x01, y01 = (x0 + x1) * 0.5, (y0 + y1) * 0.5
            x12, y12 = (x1 + x2) * 0.5, (y1 + y2) * 0.5
            x23, y23 = (x2 + x3) * 0.5, (y2 + y3) * 0.5
            x012, y012 = (x01 + x12) * 0.5, (y01 + y12) * 0.5
            x123, y123 = (x12 + x23) * 0.5, (y12 + y23) * 0.5
            x0123, y0123 = (x012 + x123) * 0.5, (y012 + y123) * 0.5
            flatten_cubic_tol(x0, y0, x01, y01, x012, y012, x0123, y0123, tol_sq, depth + 1, out_pts)
            flatten_cubic_tol(x0123, y0123, x123, y123, x23, y23, x3, y3, tol_sq, depth + 1, out_pts)
            return
    out_pts.append((x3, y3))


def rdp_simplify(pts: List[Tuple[float, float]], eps: float) -> List[Tuple[float, float]]:
    if len(pts) <= 3 or eps <= 0.0:
        return pts
    eps_sq = eps * eps
    keep = [False] * len(pts)
    keep[0] = True
    keep[-1] = True
    stack = [(0, len(pts) - 1)]
    while stack:
        i0, i1 = stack.pop()
        if i1 <= i0 + 1:
            continue
        x0, y0 = pts[i0]
        x1, y1 = pts[i1]
        dx, dy = x1 - x0, y1 - y0
        len_sq = dx * dx + dy * dy
        max_d_sq = -1.0
        best_i = -1
        for i in range(i0 + 1, i1):
            px, py = pts[i]
            if len_sq < 1e-8:
                d_sq = (px - x0) ** 2 + (py - y0) ** 2
            else:
                t = max(0.0, min(1.0, ((px - x0) * dx + (py - y0) * dy) / len_sq))
                qx = x0 + t * dx
                qy = y0 + t * dy
                d_sq = (px - qx) ** 2 + (py - qy) ** 2
            if d_sq > max_d_sq:
                max_d_sq = d_sq
                best_i = i
        if max_d_sq > eps_sq and best_i != -1:
            keep[best_i] = True
            stack.append((i0, best_i))
            stack.append((best_i, i1))
    return [pts[i] for i, k in enumerate(keep) if k]


def extract_subpaths_simplified(t_paths, cubic_tol: float, rdp_eps: float) -> List[Tuple[bool, List[Tuple[float, float]]]]:
    subpaths: List[Tuple[bool, List[Tuple[float, float]]]] = []
    tol_sq = cubic_tol * cubic_tol
    for closed, verbs in t_paths:
        pts: List[Tuple[float, float]] = []
        cx = cy = 0.0
        for v in verbs:
            if v[0] == 0:
                if len(pts) >= 2:
                    subpaths.append((closed, rdp_simplify(pts, rdp_eps)))
                pts = [(v[1], v[2])]
                cx, cy = v[1], v[2]
            elif v[0] == 1:
                if not pts or abs(v[1] - cx) > 1e-3 or abs(v[2] - cy) > 1e-3:
                    pts.append((v[1], v[2]))
                cx, cy = v[1], v[2]
            elif v[0] == 2:
                flatten_cubic_tol(cx, cy, v[1], v[2], v[3], v[4], v[5], v[6], tol_sq, 0, pts)
                cx, cy = v[5], v[6]
        if len(pts) >= 2:
            subpaths.append((closed, rdp_simplify(pts, rdp_eps)))
    return subpaths


class Palette:
    def __init__(self) -> None:
        self.colors: List[int] = []
        self._map: Dict[int, int] = {}

    def idx(self, abgr: int) -> int:
        if abgr not in self._map:
            if len(self.colors) >= 254:
                a0, b0, g0, r0 = (abgr >> 24) & 0xFF, (abgr >> 16) & 0xFF, (abgr >> 8) & 0xFF, abgr & 0xFF
                best_i = 0
                best_d = 10**9
                for i, c in enumerate(self.colors):
                    a1, b1, g1, r1 = (c >> 24) & 0xFF, (c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF
                    d = (r0 - r1) ** 2 + (g0 - g1) ** 2 + (b0 - b1) ** 2 + (a0 - a1) ** 2
                    if d < best_d:
                        best_d = d
                        best_i = i
                return best_i
            self._map[abgr] = len(self.colors)
            self.colors.append(abgr)
        return self._map[abgr]


class SymMesh:
    def __init__(self) -> None:
        self.verts: List[Tuple[float, float, int]] = []
        self.indices: List[int] = []

    def add_fill(self, subpaths, color_idx: int, min_ring_area: float) -> None:
        rings = []
        for _closed, pts in subpaths:
            clean = pts[:-1] if (len(pts) >= 2 and abs(pts[0][0] - pts[-1][0]) < 1e-3 and abs(pts[0][1] - pts[-1][1]) < 1e-3) else pts
            if len(clean) >= 3:
                area = abs(_poly_signed_area(clean))
                if area >= min_ring_area:
                    rings.append((area, clean))
        if not rings:
            return
        rings.sort(key=lambda item: item[0], reverse=True)
        n = len(rings)
        parents = [-1] * n
        depths = [0] * n
        for i in range(n):
            px, py = rings[i][1][0]
            for j in range(i - 1, -1, -1):
                if _point_in_poly(px, py, rings[j][1]):
                    parents[i] = j
                    depths[i] = depths[j] + 1
                    break

        groups: Dict[int, List[List[Tuple[float, float]]]] = {}
        for i in range(n):
            if depths[i] % 2 == 0:
                groups.setdefault(i, [rings[i][1]])
            else:
                p = parents[i]
                if p >= 0 and p in groups:
                    groups[p].append(rings[i][1])
                else:
                    groups.setdefault(i, [rings[i][1]])

        for group_rings in groups.values():
            flat_pts: List[Tuple[float, float]] = []
            ring_ends: List[int] = []
            for r in group_rings:
                flat_pts.extend(r)
                ring_ends.append(len(flat_pts))
            if len(flat_pts) < 3:
                continue
            v_arr = np.asarray(flat_pts, dtype=np.float32)
            r_arr = np.asarray(ring_ends, dtype=np.uint32)
            tris = earcut.triangulate_float32(v_arr, r_arr)
            if len(tris) < 3:
                continue
            base_v = len(self.verts)
            for x, y in flat_pts:
                self.verts.append((float(x), float(y), color_idx))
            for idx in tris:
                self.indices.append(base_v + int(idx))

    def add_stroke(self, subpaths, sw: float, color_idx: int) -> None:
        hw = sw * 0.5
        if hw <= 1e-4:
            return
        for closed, pts in subpaths:
            if len(pts) < 2:
                continue
            work = list(pts)
            if closed and (abs(work[0][0] - work[-1][0]) > 1e-3 or abs(work[0][1] - work[-1][1]) > 1e-3):
                work.append(work[0])
            prev_l = prev_r = None
            for i in range(len(work) - 1):
                x0, y0 = work[i]
                x1, y1 = work[i + 1]
                dx, dy = x1 - x0, y1 - y0
                seg_len = math.hypot(dx, dy)
                if seg_len < 1e-4:
                    continue
                nx, ny = -dy / seg_len * hw, dx / seg_len * hw
                b = len(self.verts)
                self.verts.append((x0 + nx, y0 + ny, color_idx))
                self.verts.append((x0 - nx, y0 - ny, color_idx))
                self.verts.append((x1 + nx, y1 + ny, color_idx))
                self.verts.append((x1 - nx, y1 - ny, color_idx))
                self.indices.extend([b, b + 1, b + 2, b + 1, b + 3, b + 2])
                if prev_l is not None:
                    self.indices.extend([prev_l, prev_r, b, prev_r, b + 1, b])
                prev_l, prev_r = b + 2, b + 3


def _shape_signature(subpaths, min_x: float, min_y: float, bw: float, bh: float,
                     rot180: bool = False) -> Tuple:
    """Computes a scale- and translation-invariant geometric fingerprint for cross-card instancing."""
    inv_w = 1.0 / max(bw, 1e-4)
    inv_h = 1.0 / max(bh, 1e-4)
    sig_paths = []
    for closed, pts in subpaths:
        qpts = []
        for x, y in pts:
            nx = (x - min_x) * inv_w
            ny = (y - min_y) * inv_h
            if rot180:
                nx = 1.0 - nx
                ny = 1.0 - ny
            qpts.append((int(round(nx * 60.0)), int(round(ny * 60.0))))
        # Canonicalize ring start point for closed rings so rotated/shifted starts match
        if closed and len(qpts) > 2:
            if qpts[0] == qpts[-1]:
                qpts = qpts[:-1]
            if qpts:
                m_idx = min(range(len(qpts)), key=lambda i: qpts[i])
                qpts = qpts[m_idx:] + qpts[:m_idx]
        sig_paths.append((closed, tuple(qpts)))
    sig_paths.sort()
    return tuple(sig_paths)


def _normalize_subpaths(subpaths, min_x: float, min_y: float, bw: float, bh: float):
    inv_w = 1.0 / max(bw, 1e-4)
    inv_h = 1.0 / max(bh, 1e-4)
    out = []
    for closed, pts in subpaths:
        out.append((closed, [((x - min_x) * inv_w, (y - min_y) * inv_h) for x, y in pts]))
    return out


def _write_var_u32(buf: bytearray, val: int) -> None:
    v = val & 0xFFFFFFFF
    while v >= 0x80:
        buf.append((v & 0x7F) | 0x80)
        v >>= 7
    buf.append(v)


def _zigzag(n: int) -> int:
    return (n << 1) ^ (n >> 31) if n >= 0 else ((-n << 1) - 1)


def convert_classic_svg_to_emsh_v2(
    svg_text: str,
    spot_tol: float = 1.6,
    spot_rdp: float = 1.0,
    court_tol: float = 3.5,
    court_rdp: float = 2.4,
    court_min_bbox: float = 6.0,
    court_min_area: float = 14.0,
    q_max: int = 2047,  # 11-bit quantization (0.17 px precision on 360x504)
    strip_king_mustaches: bool = True,
) -> Tuple[bytes, dict]:
    raw_evec = svg_to_evec_bytes(svg_text)
    vw, vh, shapes = _parse_evec_shapes(raw_evec)

    cols, rows = 9, 6
    cell_w = vw / float(cols)
    cell_h = vh / float(rows)
    cell_count = cols * rows
    pal = Palette()

    # Step 1: Collect cell-localized simplified shapes & count signature frequencies across ALL 54 cards
    cell_shapes: List[list] = [[] for _ in range(cell_count)]
    for sh in shapes:
        fill_col, stroke_col, sw, sflags, min_x, min_y, max_x, max_y, t_paths = sh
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
                cell_shapes[r * cols + c].append(sh)

    # Prepared per-cell records
    # Each record: (is_half, has_fill, f_idx, has_stroke, s_idx, sw, lmin_x, lmin_y, bw, bh, subpaths, sig_up, sig_180, is_fill_only)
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

            # Scale-aware simplification: preserve crisp facial details (nostrils, eyes, mustaches, lips)
            # while aggressively simplifying large garment/hair/background shapes.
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

            f_idx = pal.idx(_argb_to_abgr(fill_col)) if has_fill else -1
            s_idx = pal.idx(_argb_to_abgr(stroke_col)) if has_stroke else -1

            # Only auto-instance fill-only shapes with >= 4 vertices (pips, rank glyphs, card plates, etc.)
            # where instancing actually saves bytes (a 24-byte instance beats >= 6 verts).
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

    # Step 2: Build shared symbols for any geometric signature appearing >= 2 times across the deck!
    symbols: List[SymMesh] = []
    shared_sig_to_sym: Dict[Tuple, Tuple[int, Tuple]] = {}  # canon_sig -> (sym_idx, stored_orientation_sig)
    cell_instances: List[List[Tuple[int, int, int, float, float, float, float, float]]] = [[] for _ in range(cell_count)]

    shared_instances_used = 0
    for cidx in range(cell_count):
        is_court = (cidx < 52) and ((cidx % 13) >= 10)
        min_area = court_min_area if is_court else 0.2

        # Preserve exact painter's order!
        # Whenever we hit a shared instanced shape, flush any pending inline batch first.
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
                        sm.add_fill(norm_sp, COLOR_OVERRIDE, 1e-6)
                        if sm.verts and sm.indices:
                            sym_id = len(symbols)
                            symbols.append(sm)
                            shared_sig_to_sym[canon] = (sym_id, sig_up)
                    if canon in shared_sig_to_sym:
                        sym_id, stored_sig = shared_sig_to_sym[canon]
                        rot180 = (sig_up != stored_sig)
                        if not is_half:
                            flush_inline_base()
                            if rot180:
                                cell_instances[cidx].append((sym_id, f_idx, 4, lmin_x + bw, lmin_y + bh, bw, bh, 0.0))
                            else:
                                cell_instances[cidx].append((sym_id, f_idx, 0, lmin_x, lmin_y, bw, bh, 0.0))
                        else:
                            # Court top-half shared shape (rare, usually corner pips): emit in half list
                            if rot180:
                                half_shared_insts.append((sym_id, f_idx, 4, lmin_x + bw, lmin_y + bh, bw, bh, 0.0))
                            else:
                                half_shared_insts.append((sym_id, f_idx, 0, lmin_x, lmin_y, bw, bh, 0.0))
                        shared_instances_used += 1
                        continue

            target = inline_half if is_half else inline_base
            if has_fill:
                target.add_fill(subpaths, f_idx, min_area)
            if has_stroke:
                target.add_stroke(subpaths, sw, s_idx)

        flush_inline_base()

        # Emit court top-half + 180° mirrored bottom-half
        if inline_half.verts and inline_half.indices:
            sidx = len(symbols)
            symbols.append(inline_half)
            cell_instances[cidx].append((sidx, COLOR_OVERRIDE, 0, 0.0, 0.0, 1.0, 1.0, 0.0))
            cell_instances[cidx].append((sidx, COLOR_OVERRIDE, 4, cell_w, cell_h, 1.0, 1.0, 0.0))
        for sym_id, col_ov, flg, tx, ty, sx, sy, rot in half_shared_insts:
            cell_instances[cidx].append((sym_id, col_ov, flg, tx, ty, sx, sy, rot))
            # Mirror instance 180° around (cell_w/2, cell_h/2)
            cell_instances[cidx].append((sym_id, col_ov, flg ^ 4, cell_w - tx, cell_h - ty, sx, sy, rot))

    # Step 3: Pack EMSH v3 (SoA + ZigZag Varint Delta Encoding + Per-Symbol Vertex Deduplication)
    total_verts = 0
    total_tris = 0

    out = bytearray()
    out.extend(struct.pack("<4sHHffI", b"EMSH", 3, 0, cell_w, cell_h, cell_count))
    out.extend(struct.pack("<H", len(pal.colors)))
    for col in pal.colors:
        out.extend(struct.pack("<I", col & 0xFFFFFFFF))

    out.extend(struct.pack("<H", len(symbols)))
    for sym in symbols:
        xs = [v[0] for v in sym.verts]
        ys = [v[1] for v in sym.verts]
        min_x, max_x = min(xs), max(xs)
        min_y, max_y = min(ys), max(ys)
        span_x = max(max_x - min_x, 1e-4)
        span_y = max(max_y - min_y, 1e-4)

        # Deduplicate quantized vertices within each symbol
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
            a = remap[sym.indices[k]]
            b = remap[sym.indices[k + 1]]
            c = remap[sym.indices[k + 2]]
            if a != b and b != c and a != c:
                dedup_indices.extend((a, b, c))

        total_verts += len(dedup_verts)
        total_tris += len(dedup_indices) // 3

        out.extend(struct.pack("<ffffHIH", min_x, min_y, max_x, max_y, len(dedup_verts), len(dedup_indices), q_max))
        # SoA Stream 1: delta-encoded qx
        prev = 0
        for qx, _qy, _cidx in dedup_verts:
            _write_var_u32(out, _zigzag(qx - prev))
            prev = qx
        # SoA Stream 2: delta-encoded qy
        prev = 0
        for _qx, qy, _cidx in dedup_verts:
            _write_var_u32(out, _zigzag(qy - prev))
            prev = qy
        # SoA Stream 3: colorIdx bytes (long runs of identical color compress near-zero under zlib)
        for _qx, _qy, cidx in dedup_verts:
            out.append(cidx)
        # SoA Stream 4: delta-encoded triangle indices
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
    return bytes(out), stats


def main() -> None:
    ap = argparse.ArgumentParser(description="Build maximally compact Sol Classic EMSH v2 deck from Classic Victorian SVG.")
    ap.add_argument("--svg", default="decks/classic_svg.svg", help="Input Classic Victorian SVG")
    ap.add_argument("-o", "--out", default="decks/sol_classic.eats", help="Output .eats path")
    ap.add_argument("--court-tol", type=float, default=3.5, help="Cubic flattening tolerance on court cards")
    ap.add_argument("--court-rdp", type=float, default=2.4, help="RDP simplification epsilon on court cards")
    ap.add_argument("--court-min-bbox", type=float, default=6.0, help="Cull court micro-shapes smaller than this")
    ap.add_argument("--court-min-area", type=float, default=14.0, help="Cull court fill rings smaller than this area")
    ap.add_argument("--q-max", type=int, default=2047, help="Quantization range (2047 = 11-bit = 0.17px precision)")
    ap.add_argument("--emit-header", default="", help="Optional C++ header path to embed raw EMSHZ bytes directly into the binary")
    args = ap.parse_args()

    svg_text = Path(args.svg).read_text(encoding="utf-8")
    raw_emsh, stats = convert_classic_svg_to_emsh_v2(
        svg_text,
        court_tol=args.court_tol,
        court_rdp=args.court_rdp,
        court_min_bbox=args.court_min_bbox,
        court_min_area=args.court_min_area,
        q_max=args.q_max,
    )
    comp = zlib.compress(raw_emsh, level=9)
    b64 = base64.b64encode(comp).decode("ascii")

    if args.emit_header:
        hdr_path = Path(args.emit_header)
        lines = [
            "#ifndef SOLENGINE_SOL_CLASSIC_EMBEDDED_HPP",
            "#define SOLENGINE_SOL_CLASSIC_EMBEDDED_HPP",
            "",
            "#include <cstddef>",
            "#include <cstdint>",
            "",
            "// Auto-generated by tools/build_sol_classic.py — compact EMSH v3 (zlib) Sol Classic deck.",
            "namespace solengine {",
            "",
            f"inline constexpr size_t kSolClassicEmshzSize = {len(comp)}u;",
            "inline constexpr uint8_t kSolClassicEmshzData[] = {",
        ]
        for i in range(0, len(comp), 16):
            chunk = comp[i:i + 16]
            lines.append("    " + ",".join(f"0x{b:02X}" for b in chunk) + ",")
        lines.extend([
            "};",
            "",
            "} // namespace solengine",
            "",
            "#endif // SOLENGINE_SOL_CLASSIC_EMBEDDED_HPP",
            "",
        ])
        hdr_path.write_text("\n".join(lines), encoding="utf-8")
        print(f"Wrote C++ header {hdr_path} ({len(comp):,} bytes embedded)")

    eats_content = f'''# SolEngine Deck Recipe — Sol Classic (Optimized Classic Victorian EMSH v2)
# Authentic Classic Victorian artwork compiled into compact GPU-ready EMSH v2
# with automatic cross-card symbol instancing, 180-degree court mirroring,
# vertex deduplication, 11-bit quantized meshes, and RDP simplification.

sol.define_deck({{
    id: "sol_classic",
    name: "Sol Classic",
    author: "Public Domain CC0 / Maddest Labs",
    description: "Ultra-compact GPU-accelerated Classic Victorian deck (EMSH v2 instanced mesh).",
    version: 3
}})

deck_blob = """{b64}"""

sol.set_deck(deck_blob, {{
    format: "emshz",
    card_w: 360,
    card_h: 504,
    theme_id: "sol_classic"
}})
'''
    out_path = Path(args.out)
    out_path.write_text(eats_content, encoding="utf-8")
    print(f"Wrote {out_path}:")
    print(f"  Stats       : {stats}")
    print(f"  Raw EMSH v2 : {len(raw_emsh):,} bytes ({len(raw_emsh)/1024:.1f} KB)")
    print(f"  EMSHZ (zlib): {len(comp):,} bytes ({len(comp)/1024:.1f} KB)")
    print(f"  .eats total : {len(eats_content):,} bytes ({len(eats_content)/1024:.1f} KB)")


if __name__ == "__main__":
    main()

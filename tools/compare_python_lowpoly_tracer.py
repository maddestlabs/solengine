#!/usr/bin/env python3
"""
Topological Shared-Edge Python Low-Poly Vectorizer vs. EatsTrace Comparison
===========================================================================
Demonstrates a crack-free, watertight planar-graph polygon vectorizer in Python:
  1. Vectorized Oklab palette quantization (locked 10-color Victorian Steampunk palette).
  2. Edge-preserving connected-component despeckling + anti-aliasing halo sliver absorption
     (NO median blur or morphological close -> keeps sharp low-poly triangle tips crisp!).
  3. Exact planar-graph boundary extraction where every 3+ region junction is pinned and
     every shared edge chain between two regions is simplified ONCE with RDP and reused
     identically (reversed) by both neighbors -> ZERO cracks, ZERO overlaps, ZERO seam-trap bulges!
  4. Direct EMSH v2/v3 (11-bit & 10-bit) byte-budget benchmark + full & zoomed comparison
     against EatsTrace (`--preset low_poly --curves lines`).
"""

import math
import os
import struct
import sys
import time
import zlib
from collections import defaultdict
from pathlib import Path
from typing import Dict, List, Tuple

import cv2
import mapbox_earcut as earcut
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_sol_classic import Palette, SymMesh, _zigzag, _write_var_u32, rdp_simplify
from pilot_steampunk_lowpoly import (
    LOWPOLY_STEAMPUNK_PALETTE,
    measure_emshz_for_svg,
    render_svg_polygons_to_image,
)


def hex_to_rgb(h: str) -> Tuple[int, int, int]:
    h = h.lstrip("#")
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16))


def rgb_to_oklab_np(rgb: np.ndarray) -> np.ndarray:
    """Vectorized sRGB [0..255] -> Oklab float32."""
    c = rgb.astype(np.float32) / 255.0
    lin = np.where(c <= 0.04045, c / 12.92, np.power((c + 0.055) / 1.055, 2.4))
    r, g, b = lin[..., 0], lin[..., 1], lin[..., 2]
    l = np.cbrt(np.maximum(0.0, 0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b))
    m = np.cbrt(np.maximum(0.0, 0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b))
    s = np.cbrt(np.maximum(0.0, 0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b))
    L = 0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s
    a = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s
    bb = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s
    return np.stack([L, a, bb], axis=-1)


def quantize_and_despeckle(
    img_rgb: np.ndarray,
    palette_hex: List[str],
    min_area_px: int = 20,
    sliver_max_area: int = 120,
    sliver_max_thickness: float = 1.35,
    protected_colors: Tuple[int, ...] = (),
    protected_min_area_px: int = 5,
    bilateral_d: int = 3,
    bilateral_sigma_color: float = 18.0,
) -> Tuple[np.ndarray, np.ndarray]:
    """
    Snap pixels to locked Oklab palette, then absorb tiny speckles and 1-2px
    anti-aliasing halo slivers into their dominant adjacent region while keeping
    sharp low-poly corners and protected high-contrast features (eyes/lips) intact.
    """
    # Light edge-preserving bilateral filter to suppress JPEG/AA noise without blurring thin eyes/lips
    if bilateral_d > 0:
        smooth = cv2.bilateralFilter(img_rgb, d=bilateral_d, sigmaColor=bilateral_sigma_color, sigmaSpace=2)
    else:
        smooth = img_rgb

    pal_rgb = np.array([hex_to_rgb(h) for h in palette_hex], dtype=np.uint8)
    pal_lab = rgb_to_oklab_np(pal_rgb)  # (P, 3)
    img_lab = rgb_to_oklab_np(smooth)   # (H, W, 3)

    # Nearest palette color in Oklab
    diff = img_lab[:, :, None, :] - pal_lab[None, None, :, :]
    dist2 = np.sum(diff * diff, axis=-1)
    color_idx = np.argmin(dist2, axis=-1).astype(np.int32)

    H, W = color_idx.shape
    struct4 = np.array([[0, 1, 0], [1, 1, 1], [0, 1, 0]], dtype=np.int32)

    # Iterative connected-component speckle & AA-sliver absorption
    for _pass in range(4):
        changed = False
        # Label connected components per color
        comp_id = np.zeros((H, W), dtype=np.int32)
        next_id = 1
        comp_color = [0]
        for c in range(len(palette_hex)):
            mask = (color_idx == c)
            if not mask.any():
                continue
            lbl, n = ndimage.label(mask, structure=struct4)
            if n > 0:
                nz = lbl > 0
                comp_id[nz] = lbl[nz] + (next_id - 1)
                comp_color.extend([c] * n)
                next_id += n

        areas = np.bincount(comp_id.ravel())
        # Compute boundary perimeter (number of exposed 4-neighbor edges) per component
        perim = np.zeros(next_id, dtype=np.int32)
        # Horizontal diffs
        dh = comp_id[:, :-1] != comp_id[:, 1:]
        np.add.at(perim, comp_id[:, :-1][dh], 1)
        np.add.at(perim, comp_id[:, 1:][dh], 1)
        # Vertical diffs
        dv = comp_id[:-1, :] != comp_id[1:, :]
        np.add.at(perim, comp_id[:-1, :][dv], 1)
        np.add.at(perim, comp_id[1:, :][dv], 1)

        # Find components to absorb: tiny speckles OR very thin anti-aliasing halo slivers
        # Protected high-contrast feature colors (charcoal eyes/brows, crimson lips) skip sliver absorption!
        prot_set = set(protected_colors)
        bad = np.zeros(next_id, dtype=bool)
        for cid in range(1, next_id):
            a = int(areas[cid])
            p = max(1, int(perim[cid]))
            c = comp_color[cid]
            if c in prot_set:
                if a < protected_min_area_px:
                    bad[cid] = True
            else:
                if a < min_area_px:
                    bad[cid] = True
                elif a < sliver_max_area and (float(a) / float(p)) < sliver_max_thickness:
                    bad[cid] = True

        if not bad.any():
            break

        # Build neighbor color votes for bad components
        votes: Dict[int, Dict[int, int]] = defaultdict(lambda: defaultdict(int))
        # Horizontal borders
        ys, xs = np.where(dh)
        c1 = comp_id[ys, xs]
        c2 = comp_id[ys, xs + 1]
        for a_id, b_id in zip(c1.tolist(), c2.tolist()):
            if bad[a_id] and not bad[b_id]:
                votes[a_id][comp_color[b_id]] += 1
            if bad[b_id] and not bad[a_id]:
                votes[b_id][comp_color[a_id]] += 1
        # Vertical borders
        ys, xs = np.where(dv)
        c1 = comp_id[ys, xs]
        c2 = comp_id[ys + 1, xs]
        for a_id, b_id in zip(c1.tolist(), c2.tolist()):
            if bad[a_id] and not bad[b_id]:
                votes[a_id][comp_color[b_id]] += 1
            if bad[b_id] and not bad[a_id]:
                votes[b_id][comp_color[a_id]] += 1

        remap_color = np.array(comp_color, dtype=np.int32)
        for cid, vmap in votes.items():
            best_c = max(vmap.items(), key=lambda kv: kv[1])[0]
            if best_c != comp_color[cid]:
                remap_color[cid] = best_c
                changed = True

        if not changed:
            break
        color_idx = remap_color[comp_id]

    # Final connected-component labeling for topological region extraction
    region_id = np.zeros((H, W), dtype=np.int32)
    region_color = [0]
    next_id = 1
    for c in range(len(palette_hex)):
        mask = (color_idx == c)
        if not mask.any():
            continue
        lbl, n = ndimage.label(mask, structure=struct4)
        if n > 0:
            nz = lbl > 0
            region_id[nz] = lbl[nz] + (next_id - 1)
            region_color.extend([c] * n)
            next_id += n

    return region_id, np.array(region_color, dtype=np.int32)


def extract_topological_polygons(
    region_id: np.ndarray,
    region_color: np.ndarray,
    rdp_eps: float = 2.0,
) -> List[Tuple[int, List[List[Tuple[float, float]]]]]:
    """
    Crack-free planar-graph polygon extraction:
      - Extracts exact closed pixel-boundary loops for every connected region.
      - Pins every junction vertex where >= 3 distinct regions (or border) meet.
      - Simplifies every shared boundary chain ONCE with RDP and reuses the exact
        same vertices (reversed) for the neighboring region -> 100% watertight!
    Returns list of (color_idx, [outer_ring, hole1, hole2, ...]).
    """
    H, W = region_id.shape
    # Pad with -1 outside image border
    grid = np.full((H + 2, W + 2), -1, dtype=np.int32)
    grid[1:-1, 1:-1] = region_id

    # 1. Build directed boundary half-edges per region (keeping region on the RIGHT in y-down = CW outer, CCW hole)
    #    Wait: let's keep region on the RIGHT in y-down:
    #      - Top edge of pixel (y,x): (x, y) -> (x+1, y) has (y,x) below (RIGHT in y-down!)
    #      - Right edge of pixel (y,x): (x+1, y) -> (x+1, y+1) has (y,x) left (RIGHT in y-down!)
    #      - Bottom edge of pixel (y,x): (x+1, y+1) -> (x, y+1) has (y,x) above (RIGHT in y-down!)
    #      - Left edge of pixel (y,x): (x, y+1) -> (x, y) has (y,x) right (RIGHT in y-down!)
    #    Let's verify: (0,0)->(1,0)->(1,1)->(0,1)->(0,0) is CLOCKWISE in y-down, with pixel (0,0) inside!
    #    And we also track undirected edge degree at every grid vertex (x, y) in [0..W] x [0..H].
    region_edges: Dict[int, Dict[Tuple[int, int], List[Tuple[int, int]]]] = defaultdict(lambda: defaultdict(list))
    undirected_deg: Dict[Tuple[int, int], int] = defaultdict(int)

    # Horizontal boundaries between grid[y, x] (above) and grid[y+1, x] (below), for y in 0..H, x in 1..W
    top = grid[:-1, 1:-1]
    bot = grid[1:, 1:-1]
    ys, xs = np.where(top != bot)
    for y, x in zip(ys.tolist(), xs.tolist()):
        r_top = int(top[y, x])
        r_bot = int(bot[y, x])
        p0 = (x, y)
        p1 = (x + 1, y)
        undirected_deg[p0] += 1
        undirected_deg[p1] += 1
        if r_bot > 0:
            region_edges[r_bot][p0].append(p1)  # pixel below -> walk right
        if r_top > 0:
            region_edges[r_top][p1].append(p0)  # pixel above -> walk left

    # Vertical boundaries between grid[y, x] (left) and grid[y, x+1] (right), for y in 1..H, x in 0..W
    left = grid[1:-1, :-1]
    right = grid[1:-1, 1:]
    ys, xs = np.where(left != right)
    for y, x in zip(ys.tolist(), xs.tolist()):
        r_left = int(left[y, x])
        r_right = int(right[y, x])
        p0 = (x, y)
        p1 = (x, y + 1)
        undirected_deg[p0] += 1
        undirected_deg[p1] += 1
        if r_left > 0:
            region_edges[r_left][p0].append(p1)   # pixel left -> walk down
        if r_right > 0:
            region_edges[r_right][p1].append(p0)  # pixel right -> walk up

    # Junction vertices: any grid corner with undirected degree != 2
    # (Also pin the 4 image corners so the outer border stays rectangular)
    junctions = {v for v, d in undirected_deg.items() if d != 2}
    junctions.update([(0, 0), (W, 0), (W, H), (0, H)])

    # Global cache of simplified undirected chains: key = (start, end, mid_sample) -> simplified [(x,y), ...]
    chain_cache: Dict[Tuple, List[Tuple[float, float]]] = {}

    def simplify_shared_chain(pts: List[Tuple[int, int]]) -> List[Tuple[float, float]]:
        """Simplify a chain between two pinned junctions ONCE; reuse reversed if seen from neighbor."""
        if len(pts) <= 2:
            return [(float(p[0]), float(p[1])) for p in pts]
        # Canonical direction: compare pts vs reversed(pts) lexicographically
        rev = pts[::-1]
        if pts <= rev:
            canon = pts
            is_rev = False
        else:
            canon = rev
            is_rev = True
        # Key uniquely identifies this undirected pixel chain
        key = (canon[0], canon[1], canon[len(canon) // 2], canon[-2], canon[-1], len(canon))
        simp = chain_cache.get(key)
        if simp is None:
            fpts = [(float(p[0]), float(p[1])) for p in canon]
            simp = rdp_simplify(fpts, rdp_eps)
            chain_cache[key] = simp
        return simp[::-1] if is_rev else simp

    def simplify_closed_loop_no_junctions(pts: List[Tuple[int, int]]) -> List[Tuple[float, float]]:
        """Simplify a closed degree-2 island loop with no junctions (split at two farthest vertices)."""
        n = len(pts)
        if n <= 3:
            return [(float(p[0]), float(p[1])) for p in pts]
        # Canonicalize starting at lexicographically smallest vertex
        min_i = min(range(n), key=lambda i: pts[i])
        ring = pts[min_i:] + pts[:min_i]
        # Find vertex farthest from ring[0]
        x0, y0 = ring[0]
        far_i = max(range(1, n), key=lambda i: (ring[i][0] - x0) ** 2 + (ring[i][1] - y0) ** 2)
        c1 = simplify_shared_chain(ring[: far_i + 1])
        c2 = simplify_shared_chain(ring[far_i:] + [ring[0]])
        return c1[:-1] + c2[:-1]

    def trace_region_loops(adj: Dict[Tuple[int, int], List[Tuple[int, int]]]) -> List[List[Tuple[int, int]]]:
        """Trace closed simple loops for one region (resolving rare degree-4 saddles cleanly)."""
        rem = {u: list(vs) for u, vs in adj.items()}
        loops: List[List[Tuple[int, int]]] = []
        for start_u in list(rem.keys()):
            while rem.get(start_u):
                nxt = rem[start_u].pop()
                loop = [start_u]
                prev, cur = start_u, nxt
                while cur != start_u:
                    loop.append(cur)
                    cands = rem.get(cur)
                    if not cands:
                        break
                    if len(cands) == 1:
                        nxt_v = cands.pop()
                    else:
                        # Saddle point: prefer turning right (keeps region on right, never crosses)
                        dx, dy = cur[0] - prev[0], cur[1] - prev[1]
                        # Right turn in y-down: (-dy, dx); straight: (dx, dy); left: (dy, -dx)
                        pref = [(-dy, dx), (dx, dy), (dy, -dx)]
                        pick_i = 0
                        for px, py in pref:
                            for idx, cand in enumerate(cands):
                                if (cand[0] - cur[0], cand[1] - cur[1]) == (px, py):
                                    pick_i = idx
                                    break
                            else:
                                continue
                            break
                        nxt_v = cands.pop(pick_i)
                    prev, cur = cur, nxt_v
                if len(loop) >= 4:
                    loops.append(loop)
        return loops

    out_regions: List[Tuple[int, List[List[Tuple[float, float]]]]] = []
    for rid, adj in region_edges.items():
        cidx = int(region_color[rid])
        raw_loops = trace_region_loops(adj)
        simp_loops: List[List[Tuple[float, float]]] = []
        for loop in raw_loops:
            j_indices = [i for i, v in enumerate(loop) if v in junctions]
            if not j_indices:
                sl = simplify_closed_loop_no_junctions(loop)
            else:
                # Rotate loop so it starts at the first junction
                j0 = j_indices[0]
                rot = loop[j0:] + loop[:j0]
                j_pos = [i for i, v in enumerate(rot) if v in junctions]
                j_pos.append(len(rot))
                sl = []
                for k in range(len(j_pos) - 1):
                    a, b = j_pos[k], j_pos[k + 1]
                    seg = rot[a:b] + [rot[0] if b == len(rot) else rot[b]]
                    sseg = simplify_shared_chain(seg)
                    sl.extend(sseg[:-1])
            if len(sl) >= 3:
                simp_loops.append(sl)
        if simp_loops:
            out_regions.append((cidx, simp_loops))

    return out_regions


def pack_regions_to_emshz(
    regions: List[Tuple[int, List[List[Tuple[float, float]]]]],
    palette_hex: List[str],
    skip_bg_color_idx: int = 0,
    q_max: int = 1023,
) -> Tuple[dict, List[Tuple[Tuple[int, int, int], np.ndarray, np.ndarray]]]:
    """Triangulate topological regions with earcut and pack into exact EMSH v2/v3 bytes."""
    pal = Palette()
    sym = SymMesh()
    pal_rgb = [hex_to_rgb(h) for h in palette_hex]
    render_tris: List[Tuple[Tuple[int, int, int], np.ndarray, np.ndarray]] = []
    total_polys = 0

    for cidx_raw, loops in regions:
        if cidx_raw == skip_bg_color_idx:
            continue
        r, g, b = pal_rgb[cidx_raw]
        abgr = (0xFF << 24) | (b << 16) | (g << 8) | r
        cidx = pal.idx(abgr)

        # Largest absolute area loop is the outer boundary of this connected component; rest are holes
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

        coords: List[float] = []
        hole_offsets: List[int] = []
        v_count = 0
        for ri, rg in enumerate(ring_list):
            if ri > 0:
                hole_offsets.append(v_count)
            for px, py in rg:
                coords.append(px)
                coords.append(py)
                v_count += 1
        if v_count < 3:
            continue
        pts_np = np.array(coords, dtype=np.float64).reshape(-1, 2)
        rings_np = np.array(hole_offsets + [v_count], dtype=np.uint32)
        tris = earcut.triangulate_float64(pts_np, rings_np)
        if len(tris) < 3:
            continue

        render_tris.append(((r, g, b), pts_np, tris))
        base = len(sym.verts)
        for px, py in pts_np:
            sym.verts.append((float(px), float(py), cidx))
        for t in tris:
            sym.indices.append(base + int(t))
        total_polys += 1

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
    stats = {
        "emsh_raw_bytes": len(out),
        "emshz_bytes": len(comp),
        "verts": len(dedup_verts),
        "tris": len(dedup_indices) // 3,
        "polys": total_polys,
        "q_max": q_max,
    }
    return stats, render_tris


def render_tris_to_image(
    render_tris: List[Tuple[Tuple[int, int, int], np.ndarray, np.ndarray]],
    src_w: int,
    src_h: int,
    out_w: int,
    out_h: int,
) -> Image.Image:
    ss = 2
    W, H = out_w * ss, out_h * ss
    sx = W / float(src_w)
    sy = H / float(src_h)
    img = Image.new("RGB", (W, H), (243, 234, 214))
    draw = ImageDraw.Draw(img)
    for col, pts_np, tris in render_tris:
        scaled = pts_np * np.array([sx, sy])
        for k in range(0, len(tris), 3):
            draw.polygon(
                [tuple(scaled[tris[k]]), tuple(scaled[tris[k + 1]]), tuple(scaled[tris[k + 2]])],
                fill=col,
            )
    return img.resize((out_w, out_h), Image.Resampling.LANCZOS)


def main():
    v2_dir = Path("assets/deck_cards/steampunk_lowpoly_pilot_v2")
    anchors = ["spades_12_queen", "hearts_12_queen"]
    eps_list = [1.5, 2.5, 3.5]

    print("=== Topological Shared-Edge Python Vectorizer vs. EatsTrace ===")
    results = {}
    for name in anchors:
        half_png = v2_dir / f"{name}_top_half.png"
        im = Image.open(half_png).convert("RGB")
        # Work at 600px width (fast & crisp)
        tw = 600
        th = int(round(im.height * (tw / float(im.width))))
        im_small = im.resize((tw, th), Image.Resampling.LANCZOS)
        arr = np.asarray(im_small)

        t0 = time.perf_counter()
        reg_id, reg_col = quantize_and_despeckle(arr, LOWPOLY_STEAMPUNK_PALETTE, min_area_px=18, sliver_max_area=110)
        t_q = (time.perf_counter() - t0) * 1000.0

        # Reference EatsTrace 0.55mm
        et_svg = v2_dir / f"{name}_half_s55.svg"
        et_st = measure_emshz_for_svg(et_svg)
        print(
            f"\n[{name}] EatsTrace (0.55mm, 11-bit): "
            f"EMSHZ={et_st['emshz_bytes']/1024:.1f} KB | {et_st['tris']} tris | {et_st['verts']} verts | {et_st['polys']} polys"
        )

        results[name] = {"orig": im_small, "et_svg": et_svg, "et_st": et_st, "py": []}
        for eps in eps_list:
            t1 = time.perf_counter()
            regs = extract_topological_polygons(reg_id, reg_col, rdp_eps=eps)
            st11, rtris = pack_regions_to_emshz(regs, LOWPOLY_STEAMPUNK_PALETTE, skip_bg_color_idx=0, q_max=2047)
            st10, _ = pack_regions_to_emshz(regs, LOWPOLY_STEAMPUNK_PALETTE, skip_bg_color_idx=0, q_max=1023)
            dt = (time.perf_counter() - t1) * 1000.0
            print(
                f"  Python Topo (eps={eps:.1f}px, {t_q + dt:.0f}ms): "
                f"11-bit={st11['emshz_bytes']/1024:.1f} KB | 10-bit={st10['emshz_bytes']/1024:.1f} KB | "
                f"{st11['tris']} tris | {st11['verts']} verts | {st11['polys']} polys"
            )
            results[name]["py"].append((eps, st11, st10, rtris, tw, th))

    # Projected 54-card deck sizes
    print("\n=== Projected Full 54-Card Deck Size (Python Topological Vectorizer) ===")
    for i, eps in enumerate(eps_list):
        avg11 = sum(results[n]["py"][i][1]["emshz_bytes"] for n in anchors) / len(anchors)
        avg10 = sum(results[n]["py"][i][2]["emshz_bytes"] for n in anchors) / len(anchors)
        # 12 half-courts + 4 aces (~0.9x) + 2 jokers (~1.2x) + 6KB instanced spots/frames/ranks
        p11 = (12 + 3.6 + 2.4) * avg11 + 6144
        p10 = (12 + 3.6 + 2.4) * avg10 + 6144
        print(
            f"  eps={eps:.1f}px -> 11-bit EMSHZ={p11/1024:.1f} KB (.eats={p11*4/3/1024:.1f} KB) | "
            f"10-bit EMSHZ={p10/1024:.1f} KB (.eats={p10*4/3/1024:.1f} KB)"
        )

    # Render side-by-side comparison (Full Top-Half + Zoomed Face/Goggles Crop!)
    # Columns: Nano Banana Raster | EatsTrace (0.55mm) | Python Topo 1.5px | Python Topo 2.5px | Python Topo 3.5px
    cw, ch = 480, 410
    pad = 20
    hdr = 38
    cols = 2 + len(eps_list)
    rows = len(anchors) * 2  # For each Queen: row A = full top-half, row B = 2.5x zoom on face/goggles
    sheet = Image.new("RGB", (pad + cols * (cw + pad), pad + rows * (ch + hdr + pad)), (24, 26, 30))
    draw = ImageDraw.Draw(sheet)

    row_idx = 0
    for name in anchors:
        orig_im = results[name]["orig"].resize((cw, ch), Image.Resampling.LANCZOS)
        et_im = render_svg_polygons_to_image(results[name]["et_svg"], cw, ch)
        et_st = results[name]["et_st"]

        items = [
            (f"{name} - Nano Banana Source", orig_im),
            (f"EatsTrace 0.55mm | {et_st['emshz_bytes']/1024:.1f}KB ({et_st['tris']} tris)", et_im),
        ]
        for eps, st11, st10, rtris, tw, th in results[name]["py"]:
            py_im = render_tris_to_image(rtris, tw, th, cw, ch)
            items.append(
                (f"PyTopo eps={eps:.1f} | {st10['emshz_bytes']/1024:.1f}KB 10b ({st11['tris']} tris)", py_im)
            )

        # Row A: Full top half
        y0 = pad + row_idx * (ch + hdr + pad)
        for ci, (lbl, im) in enumerate(items):
            x0 = pad + ci * (cw + pad)
            draw.text((x0 + 4, y0 + 10), lbl, fill=(235, 232, 222))
            sheet.paste(im, (x0, y0 + hdr))
        row_idx += 1

        # Row B: Zoomed crop on face & goggles (x: 35%..90%, y: 0%..55%)
        y0 = pad + row_idx * (ch + hdr + pad)
        zx0, zy0, zx1, zy1 = int(cw * 0.35), 0, int(cw * 0.90), int(ch * 0.55)
        for ci, (lbl, im) in enumerate(items):
            x0 = pad + ci * (cw + pad)
            draw.text((x0 + 4, y0 + 10), f"ZOOM: {lbl}", fill=(180, 215, 255))
            zoom = im.crop((zx0, zy0, zx1, zy1)).resize((cw, ch), Image.Resampling.NEAREST)
            sheet.paste(zoom, (x0, y0 + hdr))
        row_idx += 1

    out_cmp = v2_dir / "eatstrace_vs_pytopo_comparison.jpg"
    sheet.save(out_cmp, "JPEG", quality=94)
    print(f"\nSaved comparison sheet: {out_cmp}")


if __name__ == "__main__":
    main()

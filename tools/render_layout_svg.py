#!/usr/bin/env python3
"""
SolEngine Pure-CPU SVG Layout Wireframe & Contact-Sheet Renderer
=================================================================
Evaluates Eatscript `on_layout(bw, bh)` functions (and standard `columns` /
`grid` / `pyramid` layouts) in pure Python without launching any GPU/audio
context, rendering crisp SVG layout diagrams suitable for:
  - Offline layout QA (checking proportions, rotations, fan growth, overlaps)
  - Side-by-side HTML contact sheets for rapid batch sign-off
  - Reusable layout diagrams for VitePress `docs/games/`

Usage:
    python tools/render_layout_svg.py eagle_wing windmill archway four_seasons --out-dir docs/public/layouts --html
    python tools/render_layout_svg.py eagle_wing --qa --width 1280 --height 720
"""
from __future__ import annotations

import argparse
import base64
import html
import json
import math
import pathlib
import re
from dataclasses import dataclass, field
from typing import Any

ROOT = pathlib.Path(__file__).resolve().parent.parent


@dataclass
class ZonePose:
    zone: int
    x: float
    y: float
    rot: float = 0.0
    z_order: int = 0
    fan_dir_x: float = 0.0
    fan_dir_y: float = 0.0
    fan_step: float = 0.0
    show_slot: bool = True

    @property
    def fan_x(self) -> float:
        return self.fan_dir_x * self.fan_step

    @property
    def fan_y(self) -> float:
        return self.fan_dir_y * self.fan_step


class EatscriptLayoutEnv:
    """Pure-CPU Python shim for SolEngine's Eatscript on_layout(bw, bh) builtins."""

    def __init__(self, bw: float, bh: float, total_zones: int, active_zone_fn: Any = None):
        self.bw = bw
        self.bh = bh
        self.total_zones = total_zones
        self.active_zone_fn = active_zone_fn
        self.cw = 90.0
        self.ch = 126.0
        self.poses: dict[int, ZonePose] = {}
        self._slots: list[tuple[float, float, float, int]] = []

    def _ensure(self, z: int) -> ZonePose:
        z = int(z)
        if z not in self.poses:
            self.poses[z] = ZonePose(zone=z, x=0.0, y=0.0)
        return self.poses[z]

    def globals_dict(self) -> dict[str, Any]:
        env = self

        def clamp(v: float, lo: float, hi: float) -> float:
            return max(lo, min(hi, v))

        def get_safe_top() -> float:
            return 44.0

        def get_safe_bottom() -> float:
            return 32.0

        def get_safe_left() -> float:
            return 16.0

        def get_safe_right() -> float:
            return 16.0

        def set_card_size(cw: float, ch: float | None = None) -> None:
            env.cw = float(cw)
            env.ch = float(ch) if ch is not None else float(cw) * 1.4

        def get_card_width() -> float:
            return env.cw

        def get_card_height() -> float:
            return env.ch

        def set_zone_pose(z: int, x: float, y: float, rot: float = 0.0, z_order: int = 0) -> None:
            p = env._ensure(z)
            p.x = float(x)
            p.y = float(y)
            p.rot = float(rot)
            p.z_order = int(z_order)

        def set_zone_fan(z: int, dir_x: float, dir_y: float) -> None:
            p = env._ensure(z)
            p.fan_dir_x = float(dir_x)
            p.fan_dir_y = float(dir_y)
            if p.fan_step == 0.0 and (abs(p.fan_dir_x) > 0.001 or abs(p.fan_dir_y) > 0.001):
                p.fan_step = env.cw * 0.24

        def set_zone_fan_step(z: int, step_up: float, _step_down: float | None = None) -> None:
            p = env._ensure(z)
            p.fan_step = max(0.0, float(step_up))

        def set_zone_show_slot(z: int, show: bool) -> None:
            p = env._ensure(z)
            p.show_slot = bool(show)

        def layout_begin() -> None:
            env._slots.clear()

        def layout_add(ux: float, uy: float, deg: float = 0.0, z_order: int = 0) -> None:
            env._slots.append((float(ux), float(uy), float(deg), int(z_order)))

        def layout_count() -> int:
            return len(env._slots)

        def layout_from_ascii(
            art: Any,
            col_step: float = 1.25,
            row_step: float = 1.62,
            base_z: int | None = None,
            ox: float = 0.0,
            oy: float = 0.0,
        ) -> int:
            if isinstance(art, list):
                lines = [str(s) for s in art]
            else:
                lines = str(art).replace("\r", "").split("\n")
            while lines and not lines[0].strip():
                lines.pop(0)
            while lines and not lines[-1].strip():
                lines.pop()
            if not lines:
                return 0
            if base_z is None:
                base_z = len(env._slots)

            glyphs: list[tuple[int, int, float, int]] = []
            min_c, max_c = 10**9, -(10**9)
            min_r, max_r = 10**9, -(10**9)
            for r, line in enumerate(lines):
                for c, ch in enumerate(line):
                    deg = 0.0
                    z_off = 0
                    if ch in "|#Oo":
                        deg = 0.0
                    elif ch == "-":
                        deg = 90.0
                    elif ch == "/":
                        deg = 45.0
                    elif ch == "\\":
                        deg = -45.0
                    elif ch in "(<":
                        deg = -22.5
                    elif ch in ")>":
                        deg = 22.5
                    elif "1" <= ch <= "9":
                        z_off = (ord(ch) - ord("1")) * 10
                    else:
                        continue
                    glyphs.append((c, r, deg, z_off))
                    min_c, max_c = min(min_c, c), max(max_c, c)
                    min_r, max_r = min(min_r, r), max(max_r, r)

            if not glyphs:
                return 0
            mid_c = 0.5 * (min_c + max_c)
            mid_r = 0.5 * (min_r + max_r)
            for i, (c, r, deg, z_off) in enumerate(glyphs):
                ux = ox + (c - mid_c) * float(col_step)
                uy = oy + (r - mid_r) * float(row_step)
                env._slots.append((ux, uy, deg, int(base_z) + z_off + i))
            return len(glyphs)

        def layout_apply(
            first_zone: int,
            bw: float,
            bh: float,
            pad_top: float | None = None,
            pad_bot: float | None = None,
            pad_x: float | None = None,
        ) -> bool:
            if not env._slots:
                return False
            aspect = 1.40
            pt = float(pad_top) if pad_top is not None else (get_safe_top() + 20.0)
            pb = float(pad_bot) if pad_bot is not None else (get_safe_bottom() + 48.0)
            px = float(pad_x) if pad_x is not None else (max(get_safe_left(), get_safe_right()) + 20.0)
            avail_w = max(180.0, float(bw) - 2.0 * px)
            avail_h = max(180.0, float(bh) - pt - pb)

            min_x, max_x, min_y, max_y = 1e9, -1e9, 1e9, -1e9
            for ux, uy, deg, _ in env._slots:
                rad = math.radians(deg)
                ca, sa = abs(math.cos(rad)), abs(math.sin(rad))
                hw = 0.5 * ca + 0.5 * aspect * sa
                hh = 0.5 * sa + 0.5 * aspect * ca
                min_x = min(min_x, ux - hw)
                max_x = max(max_x, ux + hw)
                min_y = min(min_y, uy - hh)
                max_y = max(max_y, uy + hh)

            span_w = max(1.0, max_x - min_x)
            span_h = max(aspect, max_y - min_y)
            cw = clamp(min(avail_w / span_w, avail_h / span_h), 24.0, 128.0)
            ch = cw * aspect
            set_card_size(cw, ch)

            used_w = span_w * cw
            used_h = span_h * cw
            ox = px + (avail_w - used_w) * 0.5 - min_x * cw
            oy = pt + (avail_h - used_h) * 0.5 - min_y * cw
            for i, (ux, uy, deg, zo) in enumerate(env._slots):
                cx = ox + ux * cw
                cy = oy + uy * cw
                set_zone_pose(int(first_zone) + i, cx - cw * 0.5, cy - ch * 0.5, deg, zo)
            return True

        def zone_count() -> int:
            return env.total_zones

        def zone_size(z: int) -> int:
            if env.active_zone_fn is not None:
                return int(env.active_zone_fn(int(z)))
            return 1

        def noop(*_args: Any, **_kwargs: Any) -> Any:
            return True

        def get_stat(*_args: Any, **_kwargs: Any) -> int:
            return 0

        def layout_trim_to(n: int) -> None:
            del env._slots[int(n):]

        def layout_snap_dock(z: int, side: str = "bottom", *_args: Any) -> bool:
            cw, ch = env.cw, env.ch
            if side == "top_left":
                set_zone_pose(z, 24.0, 56.0, 0.0, 50)
            elif side == "top_right":
                set_zone_pose(z, env.bw - 24.0 - cw, 56.0, 0.0, 50)
            else:
                set_zone_pose(z, (env.bw - cw) * 0.5, env.bh - 48.0 - ch, 0.0, 50)
            return True

        return {
            "math": math,
            "min": min,
            "max": max,
            "abs": abs,
            "len": len,
            "int": int,
            "float": float,
            "str": str,
            "range": range,
            "clamp": clamp,
            "sin": math.sin,
            "cos": math.cos,
            "sqrt": math.sqrt,
            "atan2": math.atan2,
            "floor": math.floor,
            "get_safe_top": get_safe_top,
            "get_safe_bottom": get_safe_bottom,
            "get_safe_left": get_safe_left,
            "get_safe_right": get_safe_right,
            "set_card_size": set_card_size,
            "get_card_width": get_card_width,
            "get_card_height": get_card_height,
            "set_zone_pose": set_zone_pose,
            "set_zone_fan": set_zone_fan,
            "set_zone_fan_step": set_zone_fan_step,
            "set_zone_show_slot": set_zone_show_slot,
            "set_zone_scale": noop,
            "set_zone_highlight": noop,
            "set_board_card": noop,
            "clear_card_rows": noop,
            "add_card_row": noop,
            "add_card_bar": noop,
            "add_card_button": noop,
            "set_stat": noop,
            "get_stat": get_stat,
            "get_layout_seed": lambda: 1,
            "seed_int": lambda *_a: 0,
            "seed_float": lambda *_a: 0.5,
            "layout_begin": layout_begin,
            "layout_add": layout_add,
            "layout_count": layout_count,
            "layout_trim_to": layout_trim_to,
            "layout_snap_dock": layout_snap_dock,
            "layout_from_ascii": layout_from_ascii,
            "layout_apply": layout_apply,
            "zone_count": zone_count,
            "zone_size": zone_size,
        }


def parse_game_meta(eats_path: pathlib.Path, game_id: str) -> dict[str, Any]:
    txt = eats_path.read_text(encoding="utf-8")
    game_def_re = re.compile(r"sol\.define_game\s*\(\s*\{(.*?)\n\}\s*\)", re.S)
    for m in game_def_re.finditer(txt):
        body = m.group(1)
        im = re.search(r'\bid\s*:\s*"([^"]+)"', body)
        if not im or im.group(1) != game_id:
            continue

        def get_str(key: str, default: str = "") -> str:
            r = re.search(rf'\b{key}\s*:\s*"([^"]*)"', body)
            return r.group(1) if r else default

        def get_int(key: str, default: int = 0) -> int:
            r = re.search(rf"\b{key}\s*:\s*(\d+)", body)
            return int(r.group(1)) if r else default

        def get_ident(key: str) -> str | None:
            r = re.search(rf"\b{key}\s*:\s*([A-Za-z_]\w*)", body)
            return r.group(1) if r else None

        # Extract doc zone labels and descriptions if present
        zone_labels: dict[int, str] = {}
        zone_descs: dict[int, str] = {}
        for zm in re.finditer(
            r'\{\s*index\s*:\s*(\d+)\s*,\s*name\s*:\s*"([^"]+)"(?:\s*,\s*desc\s*:\s*"((?:[^"\\]|\\.)*)")?',
            body,
        ):
            idx = int(zm.group(1))
            zone_labels[idx] = zm.group(2)
            if zm.group(3):
                zone_descs[idx] = zm.group(3)

        return {
            "id": game_id,
            "name": get_str("name", game_id),
            "family": get_str("family", ""),
            "layout": get_str("layout", "columns"),
            "decks": get_int("decks", 1),
            "foundations": get_int("foundations", 4),
            "tableaus": get_int("tableaus", 7),
            "freecells": get_int("freecells", 0),
            "grid_cols": get_int("grid_cols", 0),
            "stock_deal_mode": get_str("stock_deal_mode", "waste_draw_1"),
            "ribbon_rule": get_str("ribbon_rule", ""),
            "on_layout": get_ident("on_layout"),
            "zone_labels": zone_labels,
            "zone_descs": zone_descs,
            "code_prefix": re.sub(r"sol\.define_game\s*\(\s*\{[\s\S]*?\n\}\s*\)", "", txt),
        }
    raise KeyError(f"Game {game_id!r} not found in {eats_path}")


def classify_zones(meta: dict[str, Any]) -> dict[int, tuple[str, str]]:
    """Map zone index -> (role, short_label)."""
    roles: dict[int, tuple[str, str]] = {}
    layout = meta["layout"]
    fc = meta["freecells"]
    f = meta["foundations"]
    t = meta["tableaus"]
    zlabels = meta["zone_labels"]

    if fc > 0 and layout != "canfield":
        for i in range(fc):
            roles[i] = ("reserve", f"C{i+1}")
        for i in range(f):
            roles[fc + i] = ("foundation", f"F{i+1}")
        for i in range(t):
            roles[fc + f + i] = ("tableau", f"T{i+1}")
    elif layout == "grid":
        for i in range(f):
            roles[i] = ("foundation", f"F{i+1}")
        for i in range(t):
            roles[f + i] = ("tableau", f"T{i+1}")
    else:
        roles[0] = ("stock", "STK")
        roles[1] = ("waste", "WST")
        for i in range(f):
            roles[2 + i] = ("foundation", f"F{i+1}")
        for i in range(t):
            roles[2 + f + i] = ("tableau", f"T{i+1}")

    # Refine roles from doc zone descriptions (e.g. Trunk Reserve, Arch, Hub, Stock, Discarded)
    sorted_zkeys = sorted(zlabels.keys())
    for pos, idx in enumerate(sorted_zkeys):
        label = zlabels[idx]
        low = label.lower()
        if "stock" in low:
            roles[idx] = ("stock", "STK")
        elif "waste" in low:
            roles[idx] = ("waste", "WST")
        elif "discard" in low:
            roles[idx] = ("foundation", "DSC")
        elif "trunk" in low or "reserve" in low or "cell" in low:
            m_cnt = re.search(r"\b(\d+)\b", label)
            if m_cnt and int(m_cnt.group(1)) > 1:
                cnt = int(m_cnt.group(1))
                next_idx = sorted_zkeys[pos + 1] if pos + 1 < len(sorted_zkeys) else idx + cnt
                end_idx = min(idx + cnt, next_idx)
                for k, z_i in enumerate(range(idx, end_idx)):
                    roles[z_i] = ("reserve", f"R{k + 1}")
            else:
                roles[idx] = ("reserve", "RES")
        elif "hub" in low:
            roles[idx] = ("foundation", "HUB")
        elif "arch" in low:
            roles[idx] = ("reserve", f"A{idx}")
        elif "wing" in low:
            roles[idx] = ("tableau", f"W{idx}")

    return roles


def compute_standard_layout(meta: dict[str, Any], bw: float, bh: float) -> EatscriptLayoutEnv:
    lay = meta["layout"]
    fc = meta["freecells"]
    f = meta["foundations"]
    t = meta["tableaus"]
    total = (fc + f + t) if fc > 0 else ((f + t) if lay == "grid" else (2 + f + t))
    env = EatscriptLayoutEnv(bw, bh, total)
    pad_top, pad_bot, pad_x = 56.0, 48.0, 28.0
    avail_w = bw - 2 * pad_x
    avail_h = bh - pad_top - pad_bot

    # 1. Pyramid (7 rows = 28 overlapping cards + bottom Stock/Waste/Foundation)
    if lay == "pyramid":
        rows = 7
        cw = max(28.0, min(84.0, avail_w / 10.5, avail_h / 6.2))
        ch = cw * 1.4
        env.cw, env.ch = cw, ch
        step_x = cw * 1.10
        step_y = ch * 0.42
        cx = bw * 0.5
        idx = 2 + f
        for r in range(rows):
            row_w = r * step_x
            rx0 = cx - row_w * 0.5 - cw * 0.5
            ry = pad_top + r * step_y
            for c in range(r + 1):
                if idx < 2 + f + t:
                    env.poses[idx] = ZonePose(idx, rx0 + c * step_x, ry, 0.0, 10 + r * 10 + c)
                    idx += 1
        bot_y = pad_top + (rows - 1) * step_y + ch + 18.0
        env.poses[0] = ZonePose(0, cx - cw * 1.8, bot_y, 0.0, 90)
        env.poses[1] = ZonePose(1, cx - cw * 0.6, bot_y, 0.0, 91)
        for i in range(f):
            env.poses[2 + i] = ZonePose(2 + i, cx + cw * (0.8 + i * 1.15), bot_y, 0.0, 92 + i)
        return env

    # 2. TriPeaks (3 interlocking peaks of 18 + base row of 10 + bottom Stock/Foundation)
    if lay == "tripeaks":
        cw = max(28.0, min(86.0, avail_w / 11.6, avail_h / 5.6))
        ch = cw * 1.4
        env.cw, env.ch = cw, ch
        step_x = cw * 1.08
        step_y = ch * 0.46
        cx = bw * 0.5
        base_x0 = cx - 4.5 * step_x - cw * 0.5
        idx = 2 + f
        # Peak tops (3)
        for p in range(3):
            px = base_x0 + (1.5 + p * 3.0) * step_x
            env.poses[idx] = ZonePose(idx, px, pad_top, 0.0, 10 + p)
            idx += 1
        # Row 2 (6)
        for p in range(3):
            for c in range(2):
                px = base_x0 + (1.0 + p * 3.0 + c) * step_x
                env.poses[idx] = ZonePose(idx, px, pad_top + step_y, 0.0, 20 + p * 2 + c)
                idx += 1
        # Row 3 (9)
        for c in range(9):
            px = base_x0 + (0.5 + c) * step_x
            env.poses[idx] = ZonePose(idx, px, pad_top + 2 * step_y, 0.0, 30 + c)
            idx += 1
        # Row 4 base (10)
        for c in range(10):
            if idx < 2 + f + t:
                px = base_x0 + c * step_x
                env.poses[idx] = ZonePose(idx, px, pad_top + 3 * step_y, 0.0, 40 + c)
                idx += 1
        bot_y = pad_top + 3 * step_y + ch + 22.0
        env.poses[0] = ZonePose(0, cx - cw * 1.15, bot_y, 0.0, 60)
        for i in range(f):
            env.poses[2 + i] = ZonePose(2 + i, cx + cw * (0.15 + i * 1.15), bot_y, 0.0, 61 + i)
        return env

    # 3. Radial Clock (12 clock-face piles + center 13th pile)
    if lay == "radial_clock":
        cw = max(28.0, min(86.0, avail_w / 10.2, avail_h / 6.8))
        ch = cw * 1.4
        env.cw, env.ch = cw, ch
        cx, cy = bw * 0.5, pad_top + avail_h * 0.5
        rx, ry = cw * 3.4, ch * 1.85
        for i in range(min(12, t)):
            ang = -math.pi * 0.5 + (i / 12.0) * 2.0 * math.pi
            px = cx + math.cos(ang) * rx - cw * 0.5
            py = cy + math.sin(ang) * ry - ch * 0.5
            env.poses[2 + f + i] = ZonePose(2 + f + i, px, py, 0.0, 10 + i)
        if t >= 13:
            env.poses[2 + f + 12] = ZonePose(2 + f + 12, cx - cw * 0.5, cy - ch * 0.5, 0.0, 30)
        return env

    # 4. Fan Grid (e.g. La Belle Lucie, Shamrocks, Fan family: horizontal fanned piles in rows)
    if lay == "fan_grid":
        cols = meta["grid_cols"] if meta["grid_cols"] > 0 else min(6, max(4, math.ceil(math.sqrt(max(1, t)))))
        rows = math.ceil(max(1, t) / cols)
        cw = max(28.0, min(84.0, avail_w / (cols * 1.85), avail_h / ((rows + 1.2) * 1.55)))
        ch = cw * 1.4
        env.cw, env.ch = cw, ch
        gap_x, gap_y = cw * 0.78, ch * 0.16
        f_w = f * cw + max(0, f - 1) * (cw * 0.16)
        f_x0 = (bw - f_w) * 0.5
        for i in range(f):
            env.poses[2 + i] = ZonePose(2 + i, f_x0 + i * (cw * 1.16), pad_top, 0.0, 10 + i)
        cell_w = cw + gap_x
        row_w = cols * cell_w - gap_x
        x0 = (bw - row_w) * 0.5
        y0 = pad_top + ch + 22.0
        for i in range(t):
            r, c = divmod(i, cols)
            env.poses[2 + f + i] = ZonePose(2 + f + i, x0 + c * cell_w, y0 + r * (ch + gap_y), 0.0, 20 + i, 1.0, 0.0, cw * 0.22)
        return env

    # 5. Grid layout (matches SolitaireBoard::recomputeLayout responsive 1..4 top-row wrapping)
    if lay == "grid":
        has_stock = meta["stock_deal_mode"] != "none"
        top_slots = f + (1 if has_stock else 0)
        if meta["grid_cols"] > 0:
            cols = max(1, min(t, meta["grid_cols"]))
        else:
            aspect = avail_w / max(1.0, avail_h)
            cols = max(2, min(t, int(round(math.sqrt(max(1, t) * aspect * 1.4)))))
        rows = math.ceil(max(1, t) / cols)
        gap_x_r, gap_y_r = 0.14, 0.16
        grid_units_h = rows + max(0, rows - 1) * gap_y_r

        best_top_rows = 1 if top_slots > 0 else 0
        best_fnd_per_row = f
        best_stock_extra = has_stock
        best_top_cols = top_slots
        best_cw = 0.0
        if top_slots == 0:
            sw = cols + max(0, cols - 1) * gap_x_r
            best_cw = min(avail_w / sw, avail_h / (1.4 * grid_units_h))
        else:
            max_tr = min(f, 4) if f > 0 else 1
            for r_tr in range(1, max_tr + 1):
                fpr = math.ceil(f / r_tr) if f > 0 else 0
                s_extra = has_stock and (f == 0 or r_tr * fpr <= f)
                cand_tc = (1 if has_stock else 0) if f == 0 else (fpr + (1 if s_extra else 0))
                eff_c = max(cols, cand_tc)
                sw = eff_c + max(0, eff_c - 1) * gap_x_r
                top_uh = r_tr + (max(0, r_tr - 1) + 1.2) * gap_y_r
                cand_w = min(avail_w / sw, avail_h / (1.4 * (top_uh + grid_units_h)))
                if r_tr == 1 or cand_w > best_cw * 1.02:
                    best_cw = cand_w
                    best_top_rows = r_tr
                    best_fnd_per_row = fpr
                    best_stock_extra = s_extra
                    best_top_cols = cand_tc

        cw = max(min(26.0, best_cw), min(96.0, best_cw))
        ch = cw * 1.4
        env.cw, env.ch = cw, ch
        gap_x = max(2.0, cw * gap_x_r)
        gap_y = max(3.0, ch * gap_y_r)
        top_sec_h = (best_top_rows * ch + max(0, best_top_rows - 1) * gap_y + gap_y * 1.2) if best_top_rows > 0 else 0.0
        grid_h = rows * ch + max(0, rows - 1) * gap_y
        top_y = pad_top + max(0.0, (avail_h - (top_sec_h + grid_h)) * 0.5)
        if top_slots > 0:
            top_w = best_top_cols * cw + max(0, best_top_cols - 1) * gap_x
            tx0 = (bw - top_w) * 0.5
            for i in range(f):
                tr = (i // best_fnd_per_row) if best_fnd_per_row > 0 else 0
                tc = (i % best_fnd_per_row) if best_fnd_per_row > 0 else i
                env.poses[i] = ZonePose(i, tx0 + tc * (cw + gap_x), top_y + tr * (ch + gap_y), 0.0, 10 + i)
            if has_stock:
                sr = 0 if best_stock_extra else (f // max(1, best_fnd_per_row))
                sc = best_fnd_per_row if best_stock_extra else (f % max(1, best_fnd_per_row))
                env.poses[f + t] = ZonePose(f + t, tx0 + sc * (cw + gap_x), top_y + sr * (ch + gap_y), 0.0, 15)
        gw = cols * cw + max(0, cols - 1) * gap_x
        gx0 = (bw - gw) * 0.5
        y0 = top_y + top_sec_h
        for i in range(t):
            r, c = divmod(i, cols)
            env.poses[f + i] = ZonePose(f + i, gx0 + c * (cw + gap_x), y0 + r * (ch + gap_y), 0.0, 20 + i)
        return env

    # 6. Default Columns / FreeCell / Canfield (matches SolitaireBoard::recomputeLayout responsive wrapping)
    gap_x_r, gap_y_r = 0.14, 0.16
    is_fc = (fc > 0 and lay != "canfield")
    has_stock = (meta["stock_deal_mode"] != "none")
    top1_cols = (fc + f) if is_fc else ((2 if has_stock else 0) + f)
    split_fc_even = is_fc and (fc > 10 or f > 10)
    top2_cols = ((top1_cols + 1) // 2) if (not is_fc or split_fc_even) else max(fc, f)

    def eval_cand(eff_c: int, tr: int, tab_r: int) -> float:
        sw = eff_c + max(0, eff_c - 1) * gap_x_r
        hu = tr + max(0, tr - 1) * (gap_y_r * 0.75) + gap_y_r + tab_r * (1.0 + (0.65 if tab_r == 2 else 1.45)) + max(0, tab_r - 1) * gap_y_r
        return min(avail_w / max(1.0, sw), avail_h / max(1.0, 1.4 * hu))

    best_tr, best_tab_r = 1, 1
    base_top_cols = top1_cols if is_fc else max(top1_cols, 2 + f)
    w11 = eval_cand(max(base_top_cols, t), 1, 1)
    best_w = w11
    if top1_cols > 8 or t >= 11 or w11 < 44.0:
        if is_fc or f >= 6:
            w21 = eval_cand(max(top2_cols, t), 2, 1)
            if w21 > best_w * 1.12 or (w11 < 34.0 and w21 > best_w):
                best_w, best_tr, best_tab_r = w21, 2, 1
        if t >= 11 and w11 < 44.0:
            t2c = (t + 1) // 2
            w12 = eval_cand(max(top1_cols, t2c), 1, 2)
            if w12 > best_w * 1.12:
                best_w, best_tr, best_tab_r = w12, 1, 2
            if is_fc or f >= 6:
                w22 = eval_cand(max(top2_cols, t2c), 2, 2)
                if w22 > best_w * 1.12 or (best_w < 34.0 and w22 > best_w):
                    best_w, best_tr, best_tab_r = w22, 2, 2

    cw = max(min(24.0, best_w), min(110.0, best_w))
    ch = cw * 1.4
    env.cw, env.ch = cw, ch
    gap = max(2.0, cw * gap_x_r)
    row_gap = max(3.0, ch * gap_y_r)
    top_gap_y = max(2.0, row_gap * 0.75)

    if is_fc:
        if best_tr == 1:
            start_x = (bw - (top1_cols * cw + max(0, top1_cols - 1) * gap)) * 0.5
            for i in range(fc):
                env.poses[i] = ZonePose(i, start_x + i * (cw + gap), pad_top, 0.0, 10 + i)
            for i in range(f):
                env.poses[fc + i] = ZonePose(fc + i, start_x + (fc + i) * (cw + gap), pad_top, 0.0, 20 + i)
        elif not split_fc_even:
            fc_x0 = (bw - (fc * cw + max(0, fc - 1) * gap)) * 0.5
            for i in range(fc):
                env.poses[i] = ZonePose(i, fc_x0 + i * (cw + gap), pad_top, 0.0, 10 + i)
            f_x0 = (bw - (f * cw + max(0, f - 1) * gap)) * 0.5
            for i in range(f):
                env.poses[fc + i] = ZonePose(fc + i, f_x0 + i * (cw + gap), pad_top + ch + top_gap_y, 0.0, 20 + i)
        else:
            per = top2_cols
            rem = top1_cols - per
            r0x = (bw - (per * cw + max(0, per - 1) * gap)) * 0.5
            r1x = (bw - (rem * cw + max(0, rem - 1) * gap)) * 0.5
            for k in range(top1_cols):
                sec = k >= per
                c = (k - per) if sec else k
                env.poses[k] = ZonePose(k, (r1x if sec else r0x) + c * (cw + gap), pad_top + (ch + top_gap_y if sec else 0.0), 0.0, 10 + k)
        tab_start = fc + f
    else:
        if best_tr == 1:
            tab_per_top = ((t + 1) // 2) if best_tab_r == 2 else t
            top_n = max(tab_per_top, (2 if has_stock else 0) + f)
            row_w = top_n * cw + max(0, top_n - 1) * gap
            left_x = (bw - row_w) * 0.5
            if has_stock:
                env.poses[0] = ZonePose(0, left_x, pad_top, 0.0, 10)
                if meta["stock_deal_mode"] in ("waste_draw_1", "waste_draw_3", "custom"):
                    env.poses[1] = ZonePose(1, left_x + (cw + gap), pad_top, 0.0, 11)
            f_left = left_x + row_w - (f * cw + max(0, f - 1) * gap)
            for i in range(f):
                env.poses[2 + i] = ZonePose(2 + i, f_left + i * (cw + gap), pad_top, 0.0, 20 + i)
        else:
            per = (top1_cols + 1) // 2
            rem = top1_cols - per
            r0x = (bw - (per * cw + max(0, per - 1) * gap)) * 0.5
            r1x = (bw - (rem * cw + max(0, rem - 1) * gap)) * 0.5
            if has_stock:
                env.poses[0] = ZonePose(0, r0x, pad_top, 0.0, 10)
                env.poses[1] = ZonePose(1, r0x + (cw + gap), pad_top, 0.0, 11)
            f_off = 2 if has_stock else 0
            for i in range(f):
                slot = f_off + i
                sec = slot >= per
                c = (slot - per) if sec else slot
                env.poses[2 + i] = ZonePose(2 + i, (r1x if sec else r0x) + c * (cw + gap), pad_top + (ch + top_gap_y if sec else 0.0), 0.0, 20 + i)
        tab_start = 2 + f

    t_y = pad_top + best_tr * ch + max(0, best_tr - 1) * top_gap_y + row_gap
    tab_per = ((t + 1) // 2) if best_tab_r == 2 else t
    tier_step_y = max(ch * 1.25, (bh - pad_bot - t_y) * 0.50)
    for i in range(t):
        tr = 1 if (best_tab_r == 2 and i >= tab_per) else 0
        tc = (i - tab_per) if tr == 1 else i
        rc = (t - tab_per) if tr == 1 else min(t, tab_per)
        rw = rc * cw + max(0, rc - 1) * gap
        rx0 = (bw - rw) * 0.5
        env.poses[tab_start + i] = ZonePose(tab_start + i, rx0 + tc * (cw + gap), t_y + tr * tier_step_y, 0.0, 30 + i, 0.0, 1.0, ch * 0.22)
    return env


def evaluate_layout(meta: dict[str, Any], bw: float, bh: float) -> EatscriptLayoutEnv:
    on_layout = meta["on_layout"]
    total = meta["foundations"] + meta["tableaus"] + (meta["freecells"] if meta["freecells"] > 0 else 2)
    if not on_layout:
        return compute_standard_layout(meta, bw, bh)

    active_fn = None
    # Dynamic deal-to-row ribbon games (e.g. Betrothal): show representative single row of 7 cards + top bar
    if meta.get("ribbon_rule") == "sandwich_1_2":
        active_fn = lambda z: 1 if (z == 0 or z == 53 or (1 <= z <= 7)) else 0

    try:
        env = EatscriptLayoutEnv(bw, bh, total, active_zone_fn=active_fn)
        ns = env.globals_dict()
        exec(compile(meta["code_prefix"], f"{meta['id']}.eats", "exec"), ns)
        fn = ns[on_layout]
        fn(float(bw), float(bh))
        if env.poses:
            return env
    except Exception:
        pass
    return compute_standard_layout(meta, bw, bh)


def resolve_zone_tooltip(meta: dict[str, Any], zone_idx: int, role: str) -> tuple[str, str]:
    """Find best (name, desc) for a zone from doc.zones (supporting range starts like index: 6 -> Wings 1-8)."""
    labels = meta.get("zone_labels", {})
    descs = meta.get("zone_descs", {})
    if zone_idx in labels:
        return labels[zone_idx], descs.get(zone_idx, "")
    # Fall back to nearest lower declared doc zone index if it looks like a grouped range
    lower = [k for k in labels if k <= zone_idx]
    if lower:
        best = max(lower)
        # Only inherit group label if same broad role or group-named (contains '(' or plural)
        lname = labels[best]
        if "(" in lname or lname.endswith("s") or "ribbon" in lname.lower():
            return lname, descs.get(best, "")
    return role.title(), ""


def build_card_layout_doc(
    meta: dict[str, Any],
    env: EatscriptLayoutEnv,
    include_ext: bool = False,
) -> dict[str, Any] | None:
    """Convert evaluated Eatscript zone poses into a compact `card-layout/1` template doc."""
    roles = classify_zones(meta)
    cw = max(1.0, float(env.cw))
    ch = max(1.0, float(env.ch))
    aspect = round(ch / cw, 3)

    visible = [
        p for p in sorted(env.poses.values(), key=lambda p: (p.z_order, p.zone))
        if p.x >= -cw * 0.5 and p.y >= -ch * 0.5 and p.show_slot
    ]
    if not visible:
        return None

    # Compute center of visible piles in pixel space, then express in card-width units (cw)
    xs = [p.x + cw * 0.5 for p in visible]
    ys = [p.y + ch * 0.5 for p in visible]
    mid_x = 0.5 * (min(xs) + max(xs))
    mid_y = 0.5 * (min(ys) + max(ys))

    piles: list[dict[str, Any]] = []
    zone_meta: list[dict[str, Any]] = []
    for p in visible:
        role, short_lbl = roles.get(p.zone, ("tableau", f"Z{p.zone}"))
        px = round(((p.x + cw * 0.5) - mid_x) / cw, 2)
        py = round(((p.y + ch * 0.5) - mid_y) / cw, 2)
        entry: dict[str, Any] = {"id": f"z{p.zone}", "role": role, "x": px, "y": py}
        if abs(p.rot) > 0.1:
            entry["rot"] = round(p.rot, 1)
        if p.z_order != 0:
            entry["z"] = int(p.z_order)
        if abs(p.fan_x) > 0.5 or abs(p.fan_y) > 0.5:
            entry["fan"] = [round(p.fan_x / cw, 2), round(p.fan_y / cw, 2)]
        piles.append(entry)
        if include_ext:
            zname, zdesc = resolve_zone_tooltip(meta, p.zone, role)
            zone_meta.append({
                "id": f"z{p.zone}",
                "index": p.zone,
                "label": short_lbl,
                "role": role,
                "name": zname,
                "desc": zdesc,
            })

    doc: dict[str, Any] = {
        "spec": "card-layout/1",
        "name": meta["name"],
        "mode": "template",
        "fit": "uniform",
        "origin": "center",
        "card_aspect": aspect,
        "decks": meta.get("decks", 1),
        "piles": piles,
    }
    if include_ext:
        cl1_clean = encode_cl1({k: v for k, v in doc.items() if k != "ext"})
        doc["ext"] = {
            "solengine": {
                "game_id": meta["id"],
                "family": meta.get("family", ""),
                "cl1": cl1_clean,
                "zones": zone_meta,
            }
        }
    return doc


def encode_cl1(doc: dict[str, Any]) -> str:
    raw = json.dumps(doc, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
    b64 = base64.urlsafe_b64encode(raw).decode("ascii").rstrip("=")
    return f"CL1:{b64}"


def _fmt_num(val: float, decimals: int = 1) -> str:
    s = f"{val:.{decimals}f}"
    if "." in s:
        s = s.rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


def encode_il1(doc: dict[str, Any]) -> str:
    """Encode a card-layout/1 doc into ultra-compact IL1 icon format (~8x smaller than CL1)."""
    role_map = {"foundation": "f", "stock": "s", "reserve": "r", "freecell": "r"}
    piles = sorted(doc.get("piles", []), key=lambda p: p.get("z", 0))
    parts: list[str] = []
    for p in piles:
        rc = role_map.get(p.get("role", ""), "t")
        xs = _fmt_num(float(p.get("x", 0.0)), 1)
        ys = _fmt_num(float(p.get("y", 0.0)), 1)
        rot = float(p.get("rot", 0.0))
        fan = p.get("fan") or [0.0, 0.0]
        fx = float(fan[0]) if len(fan) > 0 else 0.0
        fy = float(fan[1]) if len(fan) > 1 else 0.0
        has_fan = abs(fx) > 0.05 or abs(fy) > 0.05
        has_rot = abs(rot) > 0.5
        if has_fan:
            parts.append(f"{rc}{xs},{ys},{_fmt_num(rot, 0)},{_fmt_num(fx, 2)},{_fmt_num(fy, 2)}")
        elif has_rot:
            parts.append(f"{rc}{xs},{ys},{_fmt_num(rot, 0)}")
        else:
            parts.append(f"{rc}{xs},{ys}")
    return "IL1:" + ";".join(parts)


def try_generate_cl1(eats_path: pathlib.Path, game_id: str, bw: float = 1280.0, bh: float = 720.0) -> str | None:
    """Safely evaluate a game's `on_layout` and return a `CL1:` share code, or None if not applicable."""
    try:
        meta = parse_game_meta(eats_path, game_id)
        if not meta.get("on_layout"):
            return None
        env = evaluate_layout(meta, bw, bh)
        doc = build_card_layout_doc(meta, env)
        if not doc or len(doc["piles"]) > 64:
            return None
        return encode_cl1(doc)
    except Exception:
        return None


def try_generate_il1(eats_path: pathlib.Path, game_id: str, bw: float = 1280.0, bh: float = 720.0) -> str | None:
    """Safely evaluate a game's `on_layout` and return a compact `IL1:` icon blueprint, or None."""
    try:
        meta = parse_game_meta(eats_path, game_id)
        if not meta.get("on_layout"):
            return None
        env = evaluate_layout(meta, bw, bh)
        doc = build_card_layout_doc(meta, env)
        if not doc or len(doc["piles"]) > 64:
            return None
        return encode_il1(doc)
    except Exception:
        return None


ROLE_STYLES = {
    "stock": ("#243447", "#6ea8d8", "#cfe7fa"),
    "waste": ("#3a2f1d", "#d9a24c", "#fbe4b4"),
    "foundation": ("#3b2e14", "#f0cc5c", "#fff0ba"),
    "reserve": ("#3d241c", "#e08a57", "#ffd2b8"),
    "tableau": ("#1f3328", "#74c69d", "#e8f7ee"),
}


def render_svg(
    meta: dict[str, Any],
    env: EatscriptLayoutEnv,
    bw: float,
    bh: float,
    qa: bool = False,
    fan_cards: int = 3,
) -> str:
    roles = classify_zones(meta)
    cw, ch = env.cw, env.ch
    rx = max(3.0, cw * 0.08)

    visible_poses = [
        p for p in sorted(env.poses.values(), key=lambda p: (p.z_order, p.zone))
        if p.x >= -cw * 0.5 and p.y >= -ch * 0.5 and p.show_slot
    ]

    parts: list[str] = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {bw:.0f} {bh:.0f}" width="{bw:.0f}" height="{bh:.0f}">',
        "  <defs>",
        '    <radialGradient id="felt" cx="50%" cy="44%" r="65%">',
        '      <stop offset="0%" stop-color="#1c3829"/>',
        '      <stop offset="100%" stop-color="#0f1f17"/>',
        "    </radialGradient>",
        "  </defs>",
        f'  <rect width="{bw:.0f}" height="{bh:.0f}" rx="12" fill="url(#felt)"/>',
    ]

    if qa:
        parts.append(
            f'  <rect x="16" y="44" width="{bw-32:.0f}" height="{bh-76:.0f}" '
            'fill="none" stroke="#f0cc5c" stroke-opacity="0.22" stroke-dasharray="6 4" stroke-width="1.5"/>'
        )

    for p in visible_poses:
        role, short_lbl = roles.get(p.zone, ("tableau", f"Z{p.zone}"))
        fill, stroke, text_col = ROLE_STYLES.get(role, ROLE_STYLES["tableau"])
        cx = p.x + cw * 0.5
        cy = p.y + ch * 0.5
        rot_attr = f' transform="rotate({p.rot:.2f} {cx:.2f} {cy:.2f})"' if abs(p.rot) > 0.01 else ""

        parts.append(f"  <g{rot_attr}>")
        # Base card slot
        parts.append(
            f'    <rect x="{p.x:.2f}" y="{p.y:.2f}" width="{cw:.2f}" height="{ch:.2f}" rx="{rx:.2f}" '
            f'fill="{fill}" stroke="{stroke}" stroke-width="2.0" fill-opacity="0.92"/>'
        )
        # Ghosted fan preview cards if pile fans out
        if (abs(p.fan_x) > 0.5 or abs(p.fan_y) > 0.5) and fan_cards > 1:
            for k in range(1, fan_cards):
                fx = p.x + p.fan_x * k
                fy = p.y + p.fan_y * k
                parts.append(
                    f'    <rect x="{fx:.2f}" y="{fy:.2f}" width="{cw:.2f}" height="{ch:.2f}" rx="{rx:.2f}" '
                    f'fill="{fill}" stroke="{stroke}" stroke-width="1.4" fill-opacity="{0.45 - 0.1*k:.2f}" '
                    f'stroke-opacity="0.72" stroke-dasharray="4 3"/>'
                )

        # Center label
        fs = max(10.0, min(18.0, cw * 0.22))
        lbl = f"{short_lbl}" if not qa else f"{short_lbl} ({p.zone})"
        parts.append(
            f'    <text x="{cx:.2f}" y="{cy + fs*0.35:.2f}" text-anchor="middle" '
            f'font-family="ui-monospace, SFMono-Regular, Menlo, Consolas, monospace" '
            f'font-size="{fs:.1f}" font-weight="600" fill="{text_col}">{html.escape(lbl)}</text>'
        )
        parts.append("  </g>")

    # Footer caption
    if qa:
        cap = f"{meta['name']} ({meta['id']}) — {int(bw)}x{int(bh)} | cw={cw:.1f} ch={ch:.1f} | zones={len(visible_poses)}"
        parts.append(
            f'  <text x="20" y="{bh - 12:.0f}" font-family="ui-monospace, Consolas, monospace" '
            f'font-size="13" fill="#b7d3c2" opacity="0.85">{html.escape(cap)}</text>'
        )
    parts.append("</svg>\n")
    return "\n".join(parts)


def main() -> int:
    parser = argparse.ArgumentParser(description="Render pure-CPU SVG layout wireframes")
    parser.add_argument("games", nargs="*", help="Canonical game IDs to render")
    parser.add_argument("--all", action="store_true", help="Render all active games in catalog.json")
    parser.add_argument("--width", type=float, default=1280.0)
    parser.add_argument("--height", type=float, default=720.0)
    parser.add_argument("--out-dir", default="docs/public/layouts")
    parser.add_argument("--qa", action="store_true", help="Include safe-area frame, zone indices, and metrics")
    parser.add_argument("--html", action="store_true", help="Also generate contact_sheet.html in out-dir")
    parser.add_argument("--sollayout", action="store_true", help="Also write spec-compliant <id>.sollayout.json files")
    parser.add_argument("--no-svg", action="store_true", help="Skip writing .svg files (useful with --sollayout)")
    parser.add_argument("--quiet", action="store_true", help="Suppress per-game progress lines")
    args = parser.parse_args()

    catalog = json.loads((ROOT / "docs" / "games" / "catalog.json").read_text(encoding="utf-8"))
    by_id = {g["id"]: g for g in catalog["games"]}
    out_dir = ROOT / args.out_dir
    out_dir.mkdir(parents=True, exist_ok=True)

    target_ids = (
        [
            g["id"]
            for g in catalog["games"]
            if g.get("solengine", {}).get("status") in {"documented", "implemented", "solver-tuned"}
        ]
        if args.all
        else args.games
    )
    if not target_ids:
        parser.error("Provide one or more game IDs or pass --all")

    rendered: list[tuple[dict[str, Any], dict[str, Any], pathlib.Path]] = []
    skipped = 0
    for gid in target_ids:
        if gid not in by_id:
            if not args.quiet:
                print(f"WARN: {gid!r} not in catalog.json, skipping")
            skipped += 1
            continue
        entry = by_id[gid]
        eats_rel = entry.get("solengine", {}).get("eatscript")
        if not eats_rel:
            skipped += 1
            continue
        try:
            meta = parse_game_meta(ROOT / eats_rel, gid)
            env = evaluate_layout(meta, args.width, args.height)
            out_path = out_dir / f"{gid}.svg"
            if not args.no_svg:
                svg = render_svg(meta, env, args.width, args.height, qa=args.qa)
                out_path.write_text(svg, encoding="utf-8")
            if args.sollayout:
                doc = build_card_layout_doc(meta, env, include_ext=True)
                if doc:
                    (out_dir / f"{gid}.sollayout.json").write_text(
                        json.dumps(doc, indent=2, ensure_ascii=False) + "\n",
                        encoding="utf-8",
                    )
            rendered.append((entry, meta, out_path))
            if not args.quiet:
                print(f"Wrote {out_path.relative_to(ROOT)} ({len(env.poses)} zones, cw={env.cw:.1f})")
        except Exception as exc:
            skipped += 1
            if not args.quiet:
                print(f"WARN: {gid!r} failed: {exc}")
    print(f"Rendered {len(rendered)} layouts into {out_dir.relative_to(ROOT)} (skipped={skipped})")

    if args.html and rendered:
        cards_html = []
        for entry, meta, svg_path in rendered:
            sol = entry.get("solengine", {})
            lstyle = entry.get("layout_style") or "unspecified"
            lstat = sol.get("layout_status") or "unverified"
            svg_inline = svg_path.read_text(encoding="utf-8")
            cards_html.append(
                f"""
                <div class="card">
                  <div class="hdr">
                    <strong>{html.escape(meta['name'])}</strong>
                    <span class="meta">{html.escape(meta['family'])} · {html.escape(lstyle)} · <code>{html.escape(lstat)}</code></span>
                  </div>
                  <div class="svg-wrap">{svg_inline}</div>
                </div>
                """
            )
        sheet = f"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><title>SolEngine Layout Contact Sheet</title>
<style>
  body {{ margin: 0; padding: 24px; background: #0c1110; color: #e6efe9; font-family: system-ui, sans-serif; }}
  h1 {{ margin: 0 0 16px; font-size: 20px; color: #f0cc5c; }}
  .grid {{ display: grid; grid-template-columns: repeat(auto-fill, minmax(460px, 1fr)); gap: 18px; }}
  .card {{ background: #141c19; border: 1px solid #2b3c33; border-radius: 10px; overflow: hidden; }}
  .hdr {{ display: flex; justify-content: space-between; align-items: baseline; padding: 10px 14px; border-bottom: 1px solid #24332b; }}
  .meta {{ font-size: 12px; color: #9cb5a6; }}
  .svg-wrap svg {{ width: 100%; height: auto; display: block; }}
</style></head>
<body>
  <h1>SolEngine Layout Wireframe Contact Sheet ({len(rendered)} games · {int(args.width)}×{int(args.height)})</h1>
  <div class="grid">{''.join(cards_html)}</div>
</body></html>
"""
        sheet_path = out_dir / "contact_sheet.html"
        sheet_path.write_text(sheet, encoding="utf-8")
        print(f"Wrote {sheet_path.relative_to(ROOT)}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())

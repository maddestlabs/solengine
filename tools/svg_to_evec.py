#!/usr/bin/env python3
"""
Convert SVG files (or svgz deck_blob inside .eats) into SolEngine's compact
EVEC / EVECZ binary vector format.

Usage:
  python tools/svg_to_evec.py input.svg -o output.evec
  python tools/svg_to_evec.py input.svg -o output.evecz --compress
  python tools/svg_to_evec.py decks/classic_svg.svg --update-eats decks/classic.eats
"""

import argparse
import base64
import math
import re
import struct
import xml.etree.ElementTree as ET
import zlib
from pathlib import Path
from typing import Dict, List, Optional, Tuple

NAMED_COLORS: Dict[str, Tuple[int, int, int]] = {
    "black": (0, 0, 0),
    "white": (255, 255, 255),
    "red": (255, 0, 0),
    "green": (0, 128, 0),
    "blue": (0, 0, 255),
    "yellow": (255, 255, 0),
    "cyan": (0, 255, 255),
    "magenta": (255, 0, 255),
    "gray": (128, 128, 128),
    "grey": (128, 128, 128),
    "silver": (192, 192, 192),
    "maroon": (128, 0, 0),
    "olive": (128, 128, 0),
    "lime": (0, 255, 0),
    "aqua": (0, 255, 255),
    "teal": (0, 128, 128),
    "navy": (0, 0, 128),
    "fuchsia": (255, 0, 255),
    "purple": (128, 0, 128),
    "orange": (255, 165, 0),
    "gold": (255, 215, 0),
    "transparent": (0, 0, 0),
}

Matrix = Tuple[float, float, float, float, float, float]
IDENTITY: Matrix = (1.0, 0.0, 0.0, 1.0, 0.0, 0.0)


def mul_mat(m1: Matrix, m2: Matrix) -> Matrix:
    a1, b1, c1, d1, e1, f1 = m1
    a2, b2, c2, d2, e2, f2 = m2
    return (
        a1 * a2 + c1 * b2,
        b1 * a2 + d1 * b2,
        a1 * c2 + c1 * d2,
        b1 * c2 + d1 * d2,
        a1 * e2 + c1 * f2 + e1,
        b1 * e2 + d1 * f2 + f1,
    )


def apply_mat(m: Matrix, x: float, y: float) -> Tuple[float, float]:
    return (m[0] * x + m[2] * y + m[4], m[1] * x + m[3] * y + m[5])


def parse_transform(s: Optional[str]) -> Matrix:
    if not s:
        return IDENTITY
    m = IDENTITY
    for kind, args_str in re.findall(r"([a-zA-Z]+)\s*\(([^)]*)\)", s):
        nums = [float(x) for x in re.findall(r"[-+]?(?:\d*\.\d+|\d+)(?:[eE][-+]?\d+)?", args_str)]
        t = IDENTITY
        k = kind.lower()
        if k == "matrix" and len(nums) >= 6:
            t = (nums[0], nums[1], nums[2], nums[3], nums[4], nums[5])
        elif k == "translate" and len(nums) >= 1:
            tx = nums[0]
            ty = nums[1] if len(nums) >= 2 else 0.0
            t = (1.0, 0.0, 0.0, 1.0, tx, ty)
        elif k == "scale" and len(nums) >= 1:
            sx = nums[0]
            sy = nums[1] if len(nums) >= 2 else sx
            t = (sx, 0.0, 0.0, sy, 0.0, 0.0)
        elif k == "rotate" and len(nums) >= 1:
            ang = math.radians(nums[0])
            ca, sa = math.cos(ang), math.sin(ang)
            if len(nums) >= 3:
                cx, cy = nums[1], nums[2]
                t = mul_mat((1.0, 0.0, 0.0, 1.0, cx, cy),
                            mul_mat((ca, sa, -sa, ca, 0.0, 0.0), (1.0, 0.0, 0.0, 1.0, -cx, -cy)))
            else:
                t = (ca, sa, -sa, ca, 0.0, 0.0)
        elif k == "skewx" and len(nums) >= 1:
            t = (1.0, 0.0, math.tan(math.radians(nums[0])), 1.0, 0.0, 0.0)
        elif k == "skewy" and len(nums) >= 1:
            t = (1.0, math.tan(math.radians(nums[0])), 0.0, 1.0, 0.0, 0.0)
        m = mul_mat(m, t)
    return m


def parse_color(val: Optional[str], opacity: float = 1.0) -> Optional[int]:
    if not val:
        return None
    v = val.strip().lower()
    if v in ("none", "transparent"):
        return None
    if v.startswith("url("):
        return 0xFF000000  # Fallback for unsupported paint servers
    r = g = b = 0
    a = 255
    if v.startswith("#"):
        h = v[1:]
        if len(h) == 3:
            r, g, b = int(h[0] * 2, 16), int(h[1] * 2, 16), int(h[2] * 2, 16)
        elif len(h) == 6:
            r, g, b = int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16)
        elif len(h) == 8:
            r, g, b, a = int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), int(h[6:8], 16)
    elif v.startswith("rgb("):
        nums = [float(x) for x in re.findall(r"[-+]?(?:\d*\.\d+|\d+)", v)]
        if len(nums) >= 3:
            r, g, b = int(nums[0]), int(nums[1]), int(nums[2])
    elif v.startswith("rgba("):
        nums = [float(x) for x in re.findall(r"[-+]?(?:\d*\.\d+|\d+)", v)]
        if len(nums) >= 4:
            r, g, b = int(nums[0]), int(nums[1]), int(nums[2])
            a = int(round(max(0.0, min(1.0, nums[3])) * 255.0))
    elif v in NAMED_COLORS:
        r, g, b = NAMED_COLORS[v]
    else:
        return None

    a = int(round(max(0.0, min(255.0, a * opacity))))
    return (a << 24) | ((r & 0xFF) << 16) | ((g & 0xFF) << 8) | (b & 0xFF)


def parse_length(val: Optional[str], default: float = 0.0) -> float:
    if not val:
        return default
    m = re.match(r"^\s*([-+]?(?:\d*\.\d+|\d+)(?:[eE][-+]?\d+)?)", val)
    return float(m.group(1)) if m else default


def parse_style_dict(style_str: Optional[str]) -> Dict[str, str]:
    out: Dict[str, str] = {}
    if not style_str:
        return out
    for part in style_str.split(";"):
        if ":" in part:
            k, v = part.split(":", 1)
            out[k.strip().lower()] = v.strip()
    return out


_PATH_TOKEN_RE = re.compile(r"([a-zA-Z])|([-+]?(?:\d*\.\d+|\d+)(?:[eE][-+]?\d+)?)")


def arc_to_cubics(x1: float, y1: float, rx: float, ry: float, phi_deg: float,
                  large_arc: int, sweep: int, x2: float, y2: float) -> List[Tuple[float, float, float, float, float, float]]:
    if x1 == x2 and y1 == y2:
        return []
    if rx == 0.0 or ry == 0.0:
        return [(x1, y1, x2, y2, x2, y2)]

    rx = abs(rx)
    ry = abs(ry)
    phi = math.radians(phi_deg % 360.0)
    cos_phi = math.cos(phi)
    sin_phi = math.sin(phi)

    dx2 = (x1 - x2) * 0.5
    dy2 = (y1 - y2) * 0.5
    x1p = cos_phi * dx2 + sin_phi * dy2
    y1p = -sin_phi * dx2 + cos_phi * dy2

    rx2 = rx * rx
    ry2 = ry * ry
    x1p2 = x1p * x1p
    y1p2 = y1p * y1p

    lam = x1p2 / rx2 + y1p2 / ry2
    if lam > 1.0:
        s = math.sqrt(lam)
        rx *= s
        ry *= s
        rx2 = rx * rx
        ry2 = ry * ry

    num = max(0.0, rx2 * ry2 - rx2 * y1p2 - ry2 * x1p2)
    den = rx2 * y1p2 + ry2 * x1p2
    factor = math.sqrt(num / den) if den > 1e-12 else 0.0
    if large_arc == sweep:
        factor = -factor

    cxp = factor * (rx * y1p) / ry
    cyp = factor * (-ry * x1p) / rx
    cx = cos_phi * cxp - sin_phi * cyp + (x1 + x2) * 0.5
    cy = sin_phi * cxp + cos_phi * cyp + (y1 + y2) * 0.5

    def vec_angle(ux: float, uy: float, vx: float, vy: float) -> float:
        dot = ux * vx + uy * vy
        mag = math.hypot(ux, uy) * math.hypot(vx, vy)
        if mag < 1e-12:
            return 0.0
        ang = math.acos(max(-1.0, min(1.0, dot / mag)))
        return -ang if (ux * vy - uy * vx) < 0.0 else ang

    theta1 = vec_angle(1.0, 0.0, (x1p - cxp) / rx, (y1p - cyp) / ry)
    dtheta = vec_angle((x1p - cxp) / rx, (y1p - cyp) / ry, (-x1p - cxp) / rx, (-y1p - cyp) / ry)
    if sweep == 0 and dtheta > 0:
        dtheta -= 2.0 * math.pi
    elif sweep == 1 and dtheta < 0:
        dtheta += 2.0 * math.pi

    segs = max(1, int(math.ceil(abs(dtheta) / (math.pi * 0.5))))
    delta = dtheta / segs
    t = (4.0 / 3.0) * math.tan(delta * 0.25)

    out = []
    for i in range(segs):
        t1 = theta1 + i * delta
        t2 = t1 + delta
        c1, s1 = math.cos(t1), math.sin(t1)
        c2, s2 = math.cos(t2), math.sin(t2)

        ep1x = rx * (c1 - t * s1)
        ep1y = ry * (s1 + t * c1)
        ep2x = rx * (c2 + t * s2)
        ep2y = ry * (s2 - t * c2)
        ep3x = rx * c2
        ep3y = ry * s2

        p1x = cos_phi * ep1x - sin_phi * ep1y + cx
        p1y = sin_phi * ep1x + cos_phi * ep1y + cy
        p2x = cos_phi * ep2x - sin_phi * ep2y + cx
        p2y = sin_phi * ep2x + cos_phi * ep2y + cy
        p3x = cos_phi * ep3x - sin_phi * ep3y + cx
        p3y = sin_phi * ep3x + cos_phi * ep3y + cy
        out.append((p1x, p1y, p2x, p2y, p3x, p3y))
    return out


def parse_path_d(d: str) -> List[Tuple[bool, List[Tuple]]]:
    tokens = [m.group(0) for m in _PATH_TOKEN_RE.finditer(d)]
    paths: List[Tuple[bool, List[Tuple]]] = []
    verbs: List[Tuple] = []
    closed = False

    def flush():
        nonlocal verbs, closed
        if verbs:
            paths.append((closed, verbs))
            verbs = []
            closed = False

    i = 0
    n = len(tokens)
    cmd = ""
    cx = cy = sx = sy = 0.0
    last_cx = last_cy = 0.0
    last_cmd = ""

    def next_f() -> float:
        nonlocal i
        v = float(tokens[i])
        i += 1
        return v

    def is_num(idx: int) -> bool:
        return idx < n and not tokens[idx].isalpha()

    while i < n:
        if tokens[i].isalpha():
            cmd = tokens[i]
            i += 1
        if cmd in ("M", "m"):
            rel = (cmd == "m")
            first = True
            while is_num(i):
                x, y = next_f(), next_f()
                if rel and (not first or last_cmd != ""):
                    x += cx
                    y += cy
                elif rel and first and len(paths) > 0:
                    x += cx
                    y += cy
                if first:
                    flush()
                    sx, sy = x, y
                    verbs.append((0, x, y))
                    first = False
                    cmd = "l" if rel else "L"
                else:
                    verbs.append((1, x, y))
                cx, cy = x, y
                last_cmd = "M"
        elif cmd in ("L", "l"):
            rel = (cmd == "l")
            while is_num(i):
                x, y = next_f(), next_f()
                if rel:
                    x += cx
                    y += cy
                verbs.append((1, x, y))
                cx, cy = x, y
                last_cmd = "L"
        elif cmd in ("H", "h"):
            rel = (cmd == "h")
            while is_num(i):
                x = next_f() + (cx if rel else 0.0)
                verbs.append((1, x, cy))
                cx = x
                last_cmd = "H"
        elif cmd in ("V", "v"):
            rel = (cmd == "v")
            while is_num(i):
                y = next_f() + (cy if rel else 0.0)
                verbs.append((1, cx, y))
                cy = y
                last_cmd = "V"
        elif cmd in ("C", "c"):
            rel = (cmd == "c")
            while is_num(i):
                x1, y1, x2, y2, x, y = next_f(), next_f(), next_f(), next_f(), next_f(), next_f()
                if rel:
                    x1 += cx; y1 += cy; x2 += cx; y2 += cy; x += cx; y += cy
                verbs.append((2, x1, y1, x2, y2, x, y))
                last_cx, last_cy = x2, y2
                cx, cy = x, y
                last_cmd = "C"
        elif cmd in ("S", "s"):
            rel = (cmd == "s")
            while is_num(i):
                x2, y2, x, y = next_f(), next_f(), next_f(), next_f()
                if rel:
                    x2 += cx; y2 += cy; x += cx; y += cy
                if last_cmd in ("C", "S"):
                    x1, y1 = 2.0 * cx - last_cx, 2.0 * cy - last_cy
                else:
                    x1, y1 = cx, cy
                verbs.append((2, x1, y1, x2, y2, x, y))
                last_cx, last_cy = x2, y2
                cx, cy = x, y
                last_cmd = "S"
        elif cmd in ("Q", "q"):
            rel = (cmd == "q")
            while is_num(i):
                qx, qy, x, y = next_f(), next_f(), next_f(), next_f()
                if rel:
                    qx += cx; qy += cy; x += cx; y += cy
                x1 = cx + (2.0 / 3.0) * (qx - cx)
                y1 = cy + (2.0 / 3.0) * (qy - cy)
                x2 = x + (2.0 / 3.0) * (qx - x)
                y2 = y + (2.0 / 3.0) * (qy - y)
                verbs.append((2, x1, y1, x2, y2, x, y))
                last_cx, last_cy = qx, qy
                cx, cy = x, y
                last_cmd = "Q"
        elif cmd in ("T", "t"):
            rel = (cmd == "t")
            while is_num(i):
                x, y = next_f(), next_f()
                if rel:
                    x += cx; y += cy
                if last_cmd in ("Q", "T"):
                    qx, qy = 2.0 * cx - last_cx, 2.0 * cy - last_cy
                else:
                    qx, qy = cx, cy
                x1 = cx + (2.0 / 3.0) * (qx - cx)
                y1 = cy + (2.0 / 3.0) * (qy - cy)
                x2 = x + (2.0 / 3.0) * (qx - x)
                y2 = y + (2.0 / 3.0) * (qy - y)
                verbs.append((2, x1, y1, x2, y2, x, y))
                last_cx, last_cy = qx, qy
                cx, cy = x, y
                last_cmd = "T"
        elif cmd in ("A", "a"):
            rel = (cmd == "a")
            while is_num(i):
                rx, ry, rot, large, sweep, x, y = (
                    next_f(), next_f(), next_f(), int(next_f()), int(next_f()), next_f(), next_f()
                )
                if rel:
                    x += cx; y += cy
                for cub in arc_to_cubics(cx, cy, rx, ry, rot, large, sweep, x, y):
                    verbs.append((2, *cub))
                cx, cy = x, y
                last_cmd = "A"
        elif cmd in ("Z", "z"):
            closed = True
            cx, cy = sx, sy
            last_cmd = "Z"
            flush()
        else:
            i += 1
    flush()
    return paths


def svg_to_evec_bytes(svg_text: str) -> bytes:
    root = ET.fromstring(svg_text)
    vb = root.attrib.get("viewBox")
    vx = vy = 0.0
    if vb:
        nums = [float(x) for x in re.findall(r"[-+]?(?:\d*\.\d+|\d+)(?:[eE][-+]?\d+)?", vb)]
        if len(nums) >= 4:
            vx, vy, vw, vh = nums[0], nums[1], nums[2], nums[3]
        else:
            vw = parse_length(root.attrib.get("width"), 100.0)
            vh = parse_length(root.attrib.get("height"), 100.0)
    else:
        vw = parse_length(root.attrib.get("width"), 100.0)
        vh = parse_length(root.attrib.get("height"), 100.0)

    root_mat = (1.0, 0.0, 0.0, 1.0, -vx, -vy) if (vx != 0.0 or vy != 0.0) else IDENTITY
    defs: Dict[str, ET.Element] = {}
    css_classes: Dict[str, Dict[str, str]] = {}

    for elem in root.iter():
        eid = elem.attrib.get("id")
        if eid:
            defs[eid] = elem
        tag = elem.tag.split("}")[-1].lower()
        if tag == "style" and elem.text:
            for cls_name, body in re.findall(r"\.([a-zA-Z0-9_-]+)\s*\{([^}]*)\}", elem.text):
                css_classes[cls_name] = parse_style_dict(body)

    default_style = {
        "fill": "black",
        "stroke": "none",
        "stroke-width": "1",
        "fill-rule": "nonzero",
        "stroke-linecap": "butt",
        "stroke-linejoin": "miter",
        "opacity": "1",
        "fill-opacity": "1",
        "stroke-opacity": "1",
        "display": "inline",
        "visibility": "visible",
    }

    shapes: List[Tuple[int, int, float, int, float, float, float, float, List[Tuple[bool, List[Tuple]]]]] = []

    def merge_style(parent_style: Dict[str, str], elem: ET.Element) -> Dict[str, str]:
        st = dict(parent_style)
        cls_attr = elem.attrib.get("class", "")
        for c in cls_attr.split():
            if c in css_classes:
                st.update(css_classes[c])
        for k in ("fill", "stroke", "stroke-width", "fill-rule", "stroke-linecap",
                  "stroke-linejoin", "opacity", "fill-opacity", "stroke-opacity",
                  "display", "visibility"):
            if k in elem.attrib:
                st[k] = elem.attrib[k]
        st.update(parse_style_dict(elem.attrib.get("style")))
        return st

    def emit_shape(paths: List[Tuple[bool, List[Tuple]]], mat: Matrix, st: Dict[str, str]):
        if st.get("display") == "none" or st.get("visibility") == "hidden":
            return
        op = parse_length(st.get("opacity"), 1.0)
        fop = parse_length(st.get("fill-opacity"), 1.0) * op
        sop = parse_length(st.get("stroke-opacity"), 1.0) * op

        fill_col = parse_color(st.get("fill"), fop)
        stroke_col = parse_color(st.get("stroke"), sop)
        sw = parse_length(st.get("stroke-width"), 1.0)
        mat_scale = math.sqrt(abs(mat[0] * mat[3] - mat[1] * mat[2]))
        sw_scaled = sw * mat_scale

        has_fill = fill_col is not None and ((fill_col >> 24) & 0xFF) > 0
        has_stroke = stroke_col is not None and ((stroke_col >> 24) & 0xFF) > 0 and sw_scaled > 0.0
        if not has_fill and not has_stroke:
            return

        flags = 0
        if has_fill:
            flags |= 1
        if has_stroke:
            flags |= 2
        if st.get("fill-rule", "nonzero").lower() == "evenodd":
            flags |= 4
        cap = st.get("stroke-linecap", "butt").lower()
        if cap == "round":
            flags |= (1 << 3)
        elif cap == "square":
            flags |= (2 << 3)
        join = st.get("stroke-linejoin", "miter").lower()
        if join == "round":
            flags |= (1 << 5)
        elif join == "bevel":
            flags |= (2 << 5)

        min_x = min_y = 1e30
        max_x = max_y = -1e30
        t_paths: List[Tuple[bool, List[Tuple]]] = []

        def upd(px: float, py: float):
            nonlocal min_x, min_y, max_x, max_y
            min_x = min(min_x, px)
            min_y = min(min_y, py)
            max_x = max(max_x, px)
            max_y = max(max_y, py)

        for closed, verbs in paths:
            t_verbs = []
            for v in verbs:
                if v[0] in (0, 1):
                    px, py = apply_mat(mat, v[1], v[2])
                    upd(px, py)
                    t_verbs.append((v[0], px, py))
                elif v[0] == 2:
                    p1x, p1y = apply_mat(mat, v[1], v[2])
                    p2x, p2y = apply_mat(mat, v[3], v[4])
                    p3x, p3y = apply_mat(mat, v[5], v[6])
                    upd(p1x, p1y); upd(p2x, p2y); upd(p3x, p3y)
                    t_verbs.append((2, p1x, p1y, p2x, p2y, p3x, p3y))
            if t_verbs:
                t_paths.append((closed, t_verbs))

        if not t_paths:
            return
        shapes.append((
            fill_col if fill_col is not None else 0,
            stroke_col if stroke_col is not None else 0,
            sw_scaled,
            flags,
            min_x, min_y, max_x, max_y,
            t_paths,
        ))

    def walk(elem: ET.Element, parent_mat: Matrix, parent_style: Dict[str, str]):
        tag = elem.tag.split("}")[-1].lower()
        if tag in ("defs", "style", "title", "desc", "metadata"):
            return
        st = merge_style(parent_style, elem)
        mat = mul_mat(parent_mat, parse_transform(elem.attrib.get("transform")))

        if tag in ("svg", "g", "a"):
            for child in elem:
                walk(child, mat, st)
        elif tag == "use":
            href = elem.attrib.get("href") or elem.attrib.get("{http://www.w3.org/1999/xlink}href") or ""
            if href.startswith("#") and href[1:] in defs:
                tx = parse_length(elem.attrib.get("x"), 0.0)
                ty = parse_length(elem.attrib.get("y"), 0.0)
                umat = mul_mat(mat, (1.0, 0.0, 0.0, 1.0, tx, ty))
                walk(defs[href[1:]], umat, st)
        elif tag == "path":
            d = elem.attrib.get("d", "")
            if d:
                emit_shape(parse_path_d(d), mat, st)
        elif tag == "rect":
            x = parse_length(elem.attrib.get("x"), 0.0)
            y = parse_length(elem.attrib.get("y"), 0.0)
            w = parse_length(elem.attrib.get("width"), 0.0)
            h = parse_length(elem.attrib.get("height"), 0.0)
            rx = parse_length(elem.attrib.get("rx"), -1.0)
            ry = parse_length(elem.attrib.get("ry"), -1.0)
            if rx < 0 and ry >= 0: rx = ry
            if ry < 0 and rx >= 0: ry = rx
            rx = max(0.0, min(rx if rx >= 0 else 0.0, w * 0.5))
            ry = max(0.0, min(ry if ry >= 0 else 0.0, h * 0.5))
            if w > 0 and h > 0:
                if rx == 0.0 and ry == 0.0:
                    verbs = [(0, x, y), (1, x + w, y), (1, x + w, y + h), (1, x, y + h)]
                else:
                    k = 0.5522847498
                    kx, ky = rx * k, ry * k
                    verbs = [
                        (0, x + rx, y),
                        (1, x + w - rx, y),
                        (2, x + w - rx + kx, y, x + w, y + ry - ky, x + w, y + ry),
                        (1, x + w, y + h - ry),
                        (2, x + w, y + h - ry + ky, x + w - rx + kx, y + h, x + w - rx, y + h),
                        (1, x + rx, y + h),
                        (2, x + rx - kx, y + h, x, y + h - ry + ky, x, y + h - ry),
                        (1, x, y + ry),
                        (2, x, y + ry - ky, x + rx - kx, y, x + rx, y),
                    ]
                emit_shape([(True, verbs)], mat, st)
        elif tag in ("circle", "ellipse"):
            cx = parse_length(elem.attrib.get("cx"), 0.0)
            cy = parse_length(elem.attrib.get("cy"), 0.0)
            if tag == "circle":
                rx = ry = parse_length(elem.attrib.get("r"), 0.0)
            else:
                rx = parse_length(elem.attrib.get("rx"), 0.0)
                ry = parse_length(elem.attrib.get("ry"), 0.0)
            if rx > 0 and ry > 0:
                k = 0.5522847498
                kx, ky = rx * k, ry * k
                verbs = [
                    (0, cx + rx, cy),
                    (2, cx + rx, cy + ky, cx + kx, cy + ry, cx, cy + ry),
                    (2, cx - kx, cy + ry, cx - rx, cy + ky, cx - rx, cy),
                    (2, cx - rx, cy - ky, cx - kx, cy - ry, cx, cy - ry),
                    (2, cx + kx, cy - ry, cx + rx, cy - ky, cx + rx, cy),
                ]
                emit_shape([(True, verbs)], mat, st)
        elif tag == "line":
            x1 = parse_length(elem.attrib.get("x1"), 0.0)
            y1 = parse_length(elem.attrib.get("y1"), 0.0)
            x2 = parse_length(elem.attrib.get("x2"), 0.0)
            y2 = parse_length(elem.attrib.get("y2"), 0.0)
            emit_shape([(False, [(0, x1, y1), (1, x2, y2)])], mat, st)
        elif tag in ("polyline", "polygon"):
            pts = [float(x) for x in re.findall(r"[-+]?(?:\d*\.\d+|\d+)(?:[eE][-+]?\d+)?", elem.attrib.get("points", ""))]
            if len(pts) >= 4:
                verbs = [(0, pts[0], pts[1])]
                for idx in range(2, len(pts) - 1, 2):
                    verbs.append((1, pts[idx], pts[idx + 1]))
                emit_shape([(tag == "polygon", verbs)], mat, st)

    walk(root, root_mat, default_style)

    buf = bytearray()
    buf.extend(struct.pack("<4sHHffI", b"EVEC", 1, 0, vw, vh, len(shapes)))
    for fill_col, stroke_col, sw, flags, min_x, min_y, max_x, max_y, t_paths in shapes:
        buf.extend(struct.pack("<IIfB3sffffH",
                               fill_col & 0xFFFFFFFF, stroke_col & 0xFFFFFFFF, sw,
                               flags & 0xFF, b"\x00\x00\x00",
                               min_x, min_y, max_x, max_y, len(t_paths)))
        for closed, verbs in t_paths:
            buf.extend(struct.pack("<BI", 1 if closed else 0, len(verbs)))
            for v in verbs:
                if v[0] in (0, 1):
                    buf.extend(struct.pack("<Bff", v[0], v[1], v[2]))
                else:
                    buf.extend(struct.pack("<Bffffff", 2, v[1], v[2], v[3], v[4], v[5], v[6]))
    return bytes(buf)


def _argb_to_abgr(col: int) -> int:
    a = (col >> 24) & 0xFF
    r = (col >> 16) & 0xFF
    g = (col >> 8) & 0xFF
    b = col & 0xFF
    return (a << 24) | (b << 16) | (g << 8) | r


def _flatten_cubic(x0: float, y0: float, x1: float, y1: float,
                   x2: float, y2: float, x3: float, y3: float,
                   tol_sq: float, depth: int, out_pts: List[Tuple[float, float]]) -> None:
    if depth < 8:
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
            _flatten_cubic(x0, y0, x01, y01, x012, y012, x0123, y0123, tol_sq, depth + 1, out_pts)
            _flatten_cubic(x0123, y0123, x123, y123, x23, y23, x3, y3, tol_sq, depth + 1, out_pts)
            return
    out_pts.append((x3, y3))


def _poly_signed_area(pts: List[Tuple[float, float]]) -> float:
    n = len(pts)
    if n < 3:
        return 0.0
    area = 0.0
    x0, y0 = pts[-1]
    for x1, y1 in pts:
        area += x0 * y1 - x1 * y0
        x0, y0 = x1, y1
    return area * 0.5


def _point_in_poly(px: float, py: float, pts: List[Tuple[float, float]]) -> bool:
    inside = False
    x0, y0 = pts[-1]
    for x1, y1 in pts:
        if ((y1 > py) != (y0 > py)) and (px < (x0 - x1) * (py - y1) / ((y0 - y1) + 1e-12) + x1):
            inside = not inside
        x0, y0 = x1, y1
    return inside


def _extract_subpaths(t_paths) -> List[Tuple[bool, List[Tuple[float, float]]]]:
    subpaths: List[Tuple[bool, List[Tuple[float, float]]]] = []
    tol_sq = 0.25 * 0.25
    for closed, verbs in t_paths:
        pts: List[Tuple[float, float]] = []
        cx = cy = 0.0
        for v in verbs:
            if v[0] == 0:
                if len(pts) >= 2:
                    subpaths.append((closed, pts))
                pts = [(v[1], v[2])]
                cx, cy = v[1], v[2]
            elif v[0] == 1:
                if not pts or abs(v[1] - cx) > 1e-4 or abs(v[2] - cy) > 1e-4:
                    pts.append((v[1], v[2]))
                cx, cy = v[1], v[2]
            elif v[0] == 2:
                _flatten_cubic(cx, cy, v[1], v[2], v[3], v[4], v[5], v[6], tol_sq, 0, pts)
                cx, cy = v[5], v[6]
        if len(pts) >= 2:
            subpaths.append((closed, pts))
    return subpaths


def _parse_evec_shapes(raw_evec: bytes):
    magic, ver, _flags, vw, vh, shape_count = struct.unpack_from("<4sHHffI", raw_evec, 0)
    assert magic == b"EVEC" and ver == 1
    pos = 20
    shapes = []
    for _ in range(shape_count):
        fill_col, stroke_col, sw, sflags, _pad, min_x, min_y, max_x, max_y, path_count = struct.unpack_from(
            "<IIfB3sffffH", raw_evec, pos
        )
        pos += 34
        t_paths = []
        for _p in range(path_count):
            closed_b, verb_count = struct.unpack_from("<BI", raw_evec, pos)
            pos += 5
            verbs = []
            for _v in range(verb_count):
                vt = raw_evec[pos]
                pos += 1
                if vt in (0, 1):
                    x, y = struct.unpack_from("<ff", raw_evec, pos)
                    pos += 8
                    verbs.append((vt, x, y))
                else:
                    x1, y1, x2, y2, x3, y3 = struct.unpack_from("<ffffff", raw_evec, pos)
                    pos += 24
                    verbs.append((2, x1, y1, x2, y2, x3, y3))
            t_paths.append((closed_b != 0, verbs))
        shapes.append((fill_col, stroke_col, sw, sflags, min_x, min_y, max_x, max_y, t_paths))
    return vw, vh, shapes


def svg_to_emsh_bytes(svg_text: str, cols: int = 9, rows: int = 6) -> bytes:
    import numpy as np
    import mapbox_earcut as earcut

    raw_evec = svg_to_evec_bytes(svg_text)
    vw, vh, shapes = _parse_evec_shapes(raw_evec)

    cell_w = vw / float(cols)
    cell_h = vh / float(rows)
    cell_count = cols * rows
    cell_indices: List[List[int]] = [[] for _ in range(cell_count)]
    vertices: List[Tuple[float, float, int]] = []

    def add_fill_triangles(subpaths, fill_abgr: int, target_cells: List[int]) -> None:
        rings = []
        for _closed, pts in subpaths:
            clean = pts[:-1] if (len(pts) >= 2 and abs(pts[0][0] - pts[-1][0]) < 1e-4 and abs(pts[0][1] - pts[-1][1]) < 1e-4) else pts
            if len(clean) >= 3 and abs(_poly_signed_area(clean)) > 1e-4:
                rings.append((abs(_poly_signed_area(clean)), clean))
        if not rings:
            return

        # Sort largest-first so outer rings precede potential holes
        rings.sort(key=lambda item: item[0], reverse=True)
        # Nest rings into outer + direct hole groups using parity of containment depth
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
            base_v = len(vertices)
            for x, y in flat_pts:
                vertices.append((float(x), float(y), fill_abgr))
            tri_list = [base_v + int(idx) for idx in tris]
            for cidx in target_cells:
                cell_indices[cidx].extend(tri_list)

    def add_stroke_triangles(subpaths, sw: float, stroke_abgr: int, target_cells: List[int]) -> None:
        hw = sw * 0.5
        if hw <= 1e-4:
            return
        for closed, pts in subpaths:
            if len(pts) < 2:
                continue
            work = list(pts)
            if closed and (abs(work[0][0] - work[-1][0]) > 1e-4 or abs(work[0][1] - work[-1][1]) > 1e-4):
                work.append(work[0])
            tri_list: List[int] = []
            prev_r = None
            prev_l = None
            for i in range(len(work) - 1):
                x0, y0 = work[i]
                x1, y1 = work[i + 1]
                dx, dy = x1 - x0, y1 - y0
                seg_len = math.hypot(dx, dy)
                if seg_len < 1e-5:
                    continue
                nx = -dy / seg_len * hw
                ny = dx / seg_len * hw
                b = len(vertices)
                vertices.append((x0 + nx, y0 + ny, stroke_abgr))
                vertices.append((x0 - nx, y0 - ny, stroke_abgr))
                vertices.append((x1 + nx, y1 + ny, stroke_abgr))
                vertices.append((x1 - nx, y1 - ny, stroke_abgr))
                tri_list.extend([b, b + 1, b + 2, b + 1, b + 3, b + 2])
                if prev_r is not None:
                    # Simple bevel fill at join
                    tri_list.extend([prev_l, prev_r, b, prev_r, b + 1, b])
                prev_l = b + 2
                prev_r = b + 3
            if tri_list:
                for cidx in target_cells:
                    cell_indices[cidx].extend(tri_list)

    for fill_col, stroke_col, sw, sflags, min_x, min_y, max_x, max_y, t_paths in shapes:
        has_fill = (sflags & 1) != 0 and ((fill_col >> 24) & 0xFF) > 0
        has_stroke = (sflags & 2) != 0 and sw > 0.0 and ((stroke_col >> 24) & 0xFF) > 0
        if not has_fill and not has_stroke:
            continue

        pad = (sw * 0.5) if has_stroke else 0.0
        c0 = max(0, min(cols - 1, int(math.floor((min_x - pad) / cell_w))))
        c1 = max(0, min(cols - 1, int(math.floor((max_x + pad) / cell_w))))
        r0 = max(0, min(rows - 1, int(math.floor((min_y - pad) / cell_h))))
        r1 = max(0, min(rows - 1, int(math.floor((max_y + pad) / cell_h))))
        target_cells = [r * cols + c for r in range(r0, r1 + 1) for c in range(c0, c1 + 1)]
        if not target_cells:
            continue

        subpaths = _extract_subpaths(t_paths)
        if not subpaths:
            continue
        if has_fill:
            add_fill_triangles(subpaths, _argb_to_abgr(fill_col), target_cells)
        if has_stroke:
            add_stroke_triangles(subpaths, sw, _argb_to_abgr(stroke_col), target_cells)

    # Flatten per-cell index buffers into one global index array
    global_indices: List[int] = []
    cell_headers: List[Tuple[float, float, float, float, int, int]] = []
    for r in range(rows):
        for c in range(cols):
            cidx = r * cols + c
            first = len(global_indices)
            idxs = cell_indices[cidx]
            global_indices.extend(idxs)
            cell_headers.append((c * cell_w, r * cell_h, (c + 1) * cell_w, (r + 1) * cell_h, first, len(idxs)))

    out = bytearray()
    out.extend(struct.pack("<4sHHffI", b"EMSH", 1, 0, vw, vh, len(cell_headers)))
    for min_x, min_y, max_x, max_y, first, count in cell_headers:
        out.extend(struct.pack("<ffffII", min_x, min_y, max_x, max_y, first, count))
    out.extend(struct.pack("<I", len(vertices)))
    for x, y, rgba in vertices:
        out.extend(struct.pack("<ffI", x, y, rgba & 0xFFFFFFFF))
    out.extend(struct.pack("<I", len(global_indices)))
    if global_indices:
        out.extend(np.asarray(global_indices, dtype="<u4").tobytes())
    return bytes(out)


def main():
    ap = argparse.ArgumentParser(description="Convert SVG to EVEC/EVECZ or pre-tessellated EMSH/EMSHZ binary format.")
    ap.add_argument("input", help="Input .svg file")
    ap.add_argument("-o", "--output", help="Output .evec/.evecz/.emsh/.emshz file")
    ap.add_argument("--mesh", action="store_true", help="Pre-tessellate SVG into GPU-ready EMSH triangle mesh")
    ap.add_argument("--cols", type=int, default=9, help="Grid columns for --mesh (default: 9)")
    ap.add_argument("--rows", type=int, default=6, help="Grid rows for --mesh (default: 6)")
    ap.add_argument("--compress", action="store_true", help="Zlib-compress output (EVECZ / EMSHZ)")
    ap.add_argument("--update-eats", help="Update deck_blob & format in an .eats file")
    args = ap.parse_args()

    svg_path = Path(args.input)
    svg_text = svg_path.read_text(encoding="utf-8")
    if args.mesh:
        raw_bin = svg_to_emsh_bytes(svg_text, cols=args.cols, rows=args.rows)
        fmt_tag = "emshz"
        kind_label = "EMSH"
    else:
        raw_bin = svg_to_evec_bytes(svg_text)
        fmt_tag = "evecz"
        kind_label = "EVEC"
    payload = zlib.compress(raw_bin, level=9) if (args.compress or args.update_eats) else raw_bin

    if args.output:
        Path(args.output).write_bytes(payload)
        print(f"Wrote {args.output}: SVG={len(svg_text)} B -> {kind_label}={len(raw_bin)} B -> out={len(payload)} B")

    if args.update_eats:
        eats_path = Path(args.update_eats)
        eats_text = eats_path.read_text(encoding="utf-8")
        b64 = base64.b64encode(payload).decode("ascii")
        eats_text = re.sub(r'deck_blob\s*=\s*"""[\s\S]*?"""', f'deck_blob = """{b64}"""', eats_text, count=1)
        eats_text = re.sub(r'format\s*:\s*"[^"]+"', f'format: "{fmt_tag}"', eats_text, count=1)
        eats_path.write_text(eats_text, encoding="utf-8")
        print(f"Updated {eats_path}: {kind_label}={len(raw_bin)} B, {fmt_tag.upper()}={len(payload)} B, B64={len(b64)} B")


if __name__ == "__main__":
    main()

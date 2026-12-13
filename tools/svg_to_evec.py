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
import shutil
import struct
import subprocess
import tempfile
import xml.etree.ElementTree as ET
import zlib
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

NAMED_COLORS: Dict[str, Tuple[int, int, int]] = {
    "aliceblue": (240, 248, 255), "antiquewhite": (250, 235, 215), "aqua": (0, 255, 255),
    "aquamarine": (127, 255, 212), "azure": (240, 255, 255), "beige": (245, 245, 220),
    "bisque": (255, 228, 196), "black": (0, 0, 0), "blanchedalmond": (255, 235, 205),
    "blue": (0, 0, 255), "blueviolet": (138, 43, 226), "brown": (165, 42, 42),
    "burlywood": (222, 184, 135), "cadetblue": (95, 158, 160), "chartreuse": (127, 255, 0),
    "chocolate": (210, 105, 30), "coral": (255, 127, 80), "cornflowerblue": (100, 149, 237),
    "cornsilk": (255, 248, 220), "crimson": (220, 20, 60), "cyan": (0, 255, 255),
    "darkblue": (0, 0, 139), "darkcyan": (0, 139, 139), "darkgoldenrod": (184, 134, 11),
    "darkgray": (169, 169, 169), "darkgreen": (0, 100, 0), "darkgrey": (169, 169, 169),
    "darkkhaki": (189, 183, 107), "darkmagenta": (139, 0, 139), "darkolivegreen": (85, 107, 47),
    "darkorange": (255, 140, 0), "darkorchid": (153, 50, 204), "darkred": (139, 0, 0),
    "darksalmon": (233, 150, 122), "darkseagreen": (143, 188, 143), "darkslateblue": (72, 61, 139),
    "darkslategray": (47, 79, 79), "darkslategrey": (47, 79, 79), "darkturquoise": (0, 206, 209),
    "darkviolet": (148, 0, 211), "deeppink": (255, 20, 147), "deepskyblue": (0, 191, 255),
    "dimgray": (105, 105, 105), "dimgrey": (105, 105, 105), "dodgerblue": (30, 144, 255),
    "firebrick": (178, 34, 34), "floralwhite": (255, 250, 240), "forestgreen": (34, 139, 34),
    "fuchsia": (255, 0, 255), "gainsboro": (220, 220, 220), "ghostwhite": (248, 248, 255),
    "gold": (255, 215, 0), "goldenrod": (218, 165, 32), "gray": (128, 128, 128),
    "green": (0, 128, 0), "greenyellow": (173, 255, 47), "grey": (128, 128, 128),
    "honeydew": (240, 255, 240), "hotpink": (255, 105, 180), "indianred": (205, 92, 92),
    "indigo": (75, 0, 130), "ivory": (255, 255, 240), "khaki": (240, 230, 140),
    "lavender": (230, 230, 250), "lavenderblush": (255, 240, 245), "lawngreen": (124, 252, 0),
    "lemonchiffon": (255, 250, 205), "lightblue": (173, 216, 230), "lightcoral": (240, 128, 128),
    "lightcyan": (224, 255, 255), "lightgoldenrodyellow": (250, 250, 210), "lightgray": (211, 211, 211),
    "lightgreen": (144, 238, 144), "lightgrey": (211, 211, 211), "lightpink": (255, 182, 193),
    "lightsalmon": (255, 160, 122), "lightseagreen": (32, 178, 170), "lightskyblue": (135, 206, 250),
    "lightslategray": (119, 136, 153), "lightslategrey": (119, 136, 153), "lightsteelblue": (176, 196, 222),
    "lightyellow": (255, 255, 224), "lime": (0, 255, 0), "limegreen": (50, 205, 50),
    "linen": (250, 240, 230), "magenta": (255, 0, 255), "maroon": (128, 0, 0),
    "mediumaquamarine": (102, 205, 170), "mediumblue": (0, 0, 205), "mediumorchid": (186, 85, 211),
    "mediumpurple": (147, 112, 219), "mediumseagreen": (60, 179, 113), "mediumslateblue": (123, 104, 238),
    "mediumspringgreen": (0, 250, 154), "mediumturquoise": (72, 209, 204), "mediumvioletred": (199, 21, 133),
    "midnightblue": (25, 25, 112), "mintcream": (245, 255, 250), "mistyrose": (255, 228, 225),
    "moccasin": (255, 228, 181), "navajowhite": (255, 222, 173), "navy": (0, 0, 128),
    "oldlace": (253, 245, 230), "olive": (128, 128, 0), "olivedrab": (107, 142, 35),
    "orange": (255, 165, 0), "orangered": (255, 69, 0), "orchid": (218, 112, 214),
    "palegoldenrod": (238, 232, 170), "palegreen": (152, 251, 152), "paleturquoise": (175, 238, 238),
    "palevioletred": (219, 112, 147), "papayawhip": (255, 239, 213), "peachpuff": (255, 218, 185),
    "peru": (205, 133, 63), "pink": (255, 192, 203), "plum": (221, 160, 221),
    "powderblue": (176, 224, 230), "purple": (128, 0, 128), "rebeccapurple": (102, 51, 153),
    "red": (255, 0, 0), "rosybrown": (188, 143, 143), "royalblue": (65, 105, 225),
    "saddlebrown": (139, 69, 19), "salmon": (250, 128, 114), "sandybrown": (244, 164, 96),
    "seagreen": (46, 139, 87), "seashell": (255, 245, 238), "sienna": (160, 82, 45),
    "silver": (192, 192, 192), "skyblue": (135, 206, 235), "slateblue": (106, 90, 205),
    "slategray": (112, 128, 144), "slategrey": (112, 128, 144), "snow": (255, 250, 250),
    "springgreen": (0, 255, 127), "steelblue": (70, 130, 180), "tan": (210, 180, 140),
    "teal": (0, 128, 128), "thistle": (216, 191, 216), "tomato": (255, 99, 71),
    "transparent": (0, 0, 0), "turquoise": (64, 224, 208), "violet": (238, 130, 238),
    "wheat": (245, 222, 179), "white": (255, 255, 255), "whitesmoke": (245, 245, 245),
    "yellow": (255, 255, 0), "yellowgreen": (154, 205, 50),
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


def invert_mat(m: Matrix) -> Matrix:
    a, b, c, d, e, f = m
    det = a * d - b * c
    if abs(det) < 1e-12:
        return IDENTITY
    inv_det = 1.0 / det
    ia = d * inv_det
    ib = -b * inv_det
    ic = -c * inv_det
    id_ = a * inv_det
    ie = -(ia * e + ic * f)
    if_ = -(ib * e + id_ * f)
    return (ia, ib, ic, id_, ie, if_)


def parse_url_id(val: Optional[str]) -> Optional[str]:
    if not val:
        return None
    m = re.search(r"url\(\s*['\"]?#([^)'\"\s]+)['\"]?\s*\)", val)
    return m.group(1) if m else None


def parse_pct_or_float(val: Optional[str], default: float, ref_size: float = 1.0) -> float:
    if not val:
        return default
    s = val.strip()
    if s.endswith("%"):
        try:
            return (float(s[:-1]) / 100.0) * ref_size
        except ValueError:
            return default
    return parse_length(s, default)


def lint_svg(svg_text: str) -> Dict[str, Any]:
    """Inspect SVG for unsupported or noteworthy features before EVEC/EMSH compilation."""
    root = ET.fromstring(svg_text)
    counts = {
        "image": 0, "text": 0, "filter": 0, "mask": 0, "pattern": 0,
        "clipPath": 0, "foreignObject": 0, "linearGradient": 0, "radialGradient": 0,
        "shapes": 0,
    }
    for elem in root.iter():
        tag = elem.tag.split("}")[-1]
        tl = tag.lower()
        if tl == "image": counts["image"] += 1
        elif tl == "text": counts["text"] += 1
        elif tl == "filter": counts["filter"] += 1
        elif tl == "mask": counts["mask"] += 1
        elif tl == "pattern": counts["pattern"] += 1
        elif tl == "clippath": counts["clipPath"] += 1
        elif tl == "foreignobject": counts["foreignObject"] += 1
        elif tl == "lineargradient": counts["linearGradient"] += 1
        elif tl == "radialgradient": counts["radialGradient"] += 1
        elif tl in ("path", "rect", "circle", "ellipse", "line", "polyline", "polygon"):
            counts["shapes"] += 1
    warnings = []
    if counts["image"] > 0:
        warnings.append(f"Contains {counts['image']} embedded <image> raster tag(s) (unsupported in EVEC/EMSH).")
    if counts["text"] > 0:
        warnings.append(f"Contains {counts['text']} live <text> tag(s) (run --normalize with usvg/inkscape or stamp vector indices).")
    if counts["filter"] > 0:
        warnings.append(f"Contains {counts['filter']} <filter> tag(s) (drop shadows/blurs are ignored).")
    if counts["mask"] > 0 or counts["pattern"] > 0:
        warnings.append(f"Contains {counts['mask']} <mask> and {counts['pattern']} <pattern> tag(s) (ignored).")
    if counts["foreignObject"] > 0:
        warnings.append(f"Contains {counts['foreignObject']} <foreignObject> tag(s) (ignored).")
    return {"counts": counts, "warnings": warnings}


def normalize_svg_external(svg_text: str) -> str:
    """Optionally normalize SVG using `usvg` or `inkscape` on PATH (inlines CSS, outlines text)."""
    usvg_bin = shutil.which("usvg")
    if usvg_bin:
        with tempfile.TemporaryDirectory() as td:
            inp = Path(td) / "in.svg"
            outp = Path(td) / "out.svg"
            inp.write_text(svg_text, encoding="utf-8")
            res = subprocess.run([usvg_bin, str(inp), str(outp)], capture_output=True, text=True)
            if res.returncode == 0 and outp.exists():
                return outp.read_text(encoding="utf-8")
    inkscape_bin = shutil.which("inkscape")
    if inkscape_bin:
        with tempfile.TemporaryDirectory() as td:
            inp = Path(td) / "in.svg"
            outp = Path(td) / "out.svg"
            inp.write_text(svg_text, encoding="utf-8")
            res = subprocess.run(
                [inkscape_bin, str(inp), "--export-text-to-path", "--export-plain-svg", f"--export-filename={outp}"],
                capture_output=True, text=True
            )
            if res.returncode == 0 and outp.exists():
                return outp.read_text(encoding="utf-8")
    return svg_text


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


def parse_color(val: Optional[str], opacity: float = 1.0, current_color: Optional[str] = None) -> Optional[int]:
    if not val:
        return None
    v = val.strip().lower()
    if v in ("none", "transparent"):
        return None
    if v == "currentcolor":
        return parse_color(current_color or "black", opacity, None)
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
    css_ids: Dict[str, Dict[str, str]] = {}
    css_tags: Dict[str, Dict[str, str]] = {}

    for elem in root.iter():
        eid = elem.attrib.get("id")
        if eid:
            defs[eid] = elem
        tag = elem.tag.split("}")[-1].lower()
        if tag == "style" and elem.text:
            clean_css = re.sub(r"/\*[\s\S]*?\*/", "", elem.text)
            for sel_group, body in re.findall(r"([^{]+)\{([^}]*)\}", clean_css):
                style_map = parse_style_dict(body)
                if not style_map:
                    continue
                for raw_sel in sel_group.split(","):
                    sel = raw_sel.strip()
                    if not sel:
                        continue
                    if sel.startswith(".") and " " not in sel:
                        css_classes.setdefault(sel[1:], {}).update(style_map)
                    elif sel.startswith("#") and " " not in sel:
                        css_ids.setdefault(sel[1:], {}).update(style_map)
                    elif re.match(r"^[a-zA-Z][a-zA-Z0-9_-]*$", sel):
                        css_tags.setdefault(sel.lower(), {}).update(style_map)

    def resolve_gradient_def(grad_id: str, visited=None) -> Optional[Dict[str, Any]]:
        if visited is None:
            visited = set()
        if grad_id in visited or grad_id not in defs:
            return None
        visited.add(grad_id)
        elem = defs[grad_id]
        tag = elem.tag.split("}")[-1].lower()
        if tag not in ("lineargradient", "radialgradient"):
            return None

        base: Dict[str, Any] = {}
        href = elem.attrib.get("href") or elem.attrib.get("{http://www.w3.org/1999/xlink}href") or ""
        if href.startswith("#"):
            parent = resolve_gradient_def(href[1:], visited)
            if parent:
                base = dict(parent)
                base["stops"] = list(parent.get("stops", []))

        res = dict(base)
        res["type"] = 0 if tag == "lineargradient" else 1
        for attr in ("gradientUnits", "spreadMethod", "gradientTransform",
                     "x1", "y1", "x2", "y2", "cx", "cy", "r", "fx", "fy"):
            if attr in elem.attrib:
                res[attr] = elem.attrib[attr]

        stops: List[Tuple[float, int]] = []
        for child in elem:
            ctag = child.tag.split("}")[-1].lower()
            if ctag == "stop":
                cst = parse_style_dict(child.attrib.get("style"))
                sc = cst.get("stop-color") or child.attrib.get("stop-color") or "black"
                so = parse_length(cst.get("stop-opacity") or child.attrib.get("stop-opacity"), 1.0)
                off_raw = child.attrib.get("offset", "0")
                off = parse_pct_or_float(off_raw, 0.0, 1.0)
                off = max(0.0, min(1.0, off))
                col = parse_color(sc, so)
                if col is None:
                    col = 0xFF000000
                stops.append((off, col))
        if stops:
            stops.sort(key=lambda item: item[0])
            res["stops"] = stops
        return res

    gradients: List[Tuple[int, int, Matrix, float, float, List[Tuple[float, int]]]] = []

    def build_shape_gradient(grad_id: str, shape_mat: Matrix,
                             local_bbox: Tuple[float, float, float, float],
                             opacity_mul: float) -> int:
        gdef = resolve_gradient_def(grad_id)
        if not gdef or not gdef.get("stops"):
            return -1

        gtype = gdef["type"]
        spread_str = str(gdef.get("spreadMethod", "pad")).strip().lower()
        spread = 1 if spread_str == "reflect" else (2 if spread_str == "repeat" else 0)
        units = str(gdef.get("gradientUnits", "objectBoundingBox")).strip()
        gtrans = parse_transform(gdef.get("gradientTransform"))

        lmin_x, lmin_y, lmax_x, lmax_y = local_bbox
        bw = max(lmax_x - lmin_x, 1e-6)
        bh = max(lmax_y - lmin_y, 1e-6)

        if units == "userSpaceOnUse":
            # Gradient coordinates live in shape's local user space
            base_mat = mul_mat(shape_mat, gtrans)
            ref_w, ref_h = vw, vh
        else:
            # objectBoundingBox: [0,1]x[0,1] maps to shape's local bbox
            bbox_mat = (bw, 0.0, 0.0, bh, lmin_x, lmin_y)
            base_mat = mul_mat(shape_mat, mul_mat(bbox_mat, gtrans))
            ref_w, ref_h = 1.0, 1.0

        fx_unit = 0.0
        fy_unit = 0.0
        if gtype == 0:
            x1 = parse_pct_or_float(gdef.get("x1"), 0.0, ref_w)
            y1 = parse_pct_or_float(gdef.get("y1"), 0.0, ref_h)
            x2 = parse_pct_or_float(gdef.get("x2"), ref_w, ref_w)
            y2 = parse_pct_or_float(gdef.get("y2"), 0.0, ref_h)
            dx, dy = x2 - x1, y2 - y1
            length = math.hypot(dx, dy)
            if length < 1e-6:
                dx, dy = 1.0, 0.0
            # Matrix mapping canonical (0,0)->(x1,y1) and (1,0)->(x2,y2)
            grad_to_local: Matrix = (dx, dy, -dy, dx, x1, y1)
            grad_to_img = mul_mat(base_mat, grad_to_local)
            inv_m = invert_mat(grad_to_img)
        else:
            cx = parse_pct_or_float(gdef.get("cx"), 0.5 * ref_w, ref_w)
            cy = parse_pct_or_float(gdef.get("cy"), 0.5 * ref_h, ref_h)
            r = max(parse_pct_or_float(gdef.get("r"), 0.5 * ref_w, ref_w), 1e-6)
            fx = parse_pct_or_float(gdef.get("fx"), cx, ref_w)
            fy = parse_pct_or_float(gdef.get("fy"), cy, ref_h)
            grad_to_local = (r, 0.0, 0.0, r, cx, cy)
            grad_to_img = mul_mat(base_mat, grad_to_local)
            inv_m = invert_mat(grad_to_img)
            fx_unit = (fx - cx) / r
            fy_unit = (fy - cy) / r
            flen = math.hypot(fx_unit, fy_unit)
            if flen >= 0.99:
                fx_unit *= 0.99 / flen
                fy_unit *= 0.99 / flen

        stops_out: List[Tuple[float, int]] = []
        for off, col in gdef["stops"]:
            if opacity_mul < 0.999:
                ca = int(round(((col >> 24) & 0xFF) * opacity_mul))
                col = ((max(0, min(255, ca)) & 0xFF) << 24) | (col & 0x00FFFFFF)
            stops_out.append((off, col))

        idx = len(gradients)
        gradients.append((gtype, spread, inv_m, fx_unit, fy_unit, stops_out))
        return idx

    default_style = {
        "color": "black",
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

    shapes: List[Tuple[int, int, float, int, int, int, float, float, float, float, List[Tuple[bool, List[Tuple]]]]] = []

    def merge_style(parent_style: Dict[str, str], elem: ET.Element) -> Dict[str, str]:
        st = dict(parent_style)
        tag = elem.tag.split("}")[-1].lower()
        if tag in css_tags:
            st.update(css_tags[tag])
        cls_attr = elem.attrib.get("class", "")
        for c in cls_attr.split():
            if c in css_classes:
                st.update(css_classes[c])
        eid = elem.attrib.get("id")
        if eid and eid in css_ids:
            st.update(css_ids[eid])
        for k in ("color", "fill", "stroke", "stroke-width", "fill-rule", "stroke-linecap",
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
        cur_col = st.get("color", "black")

        # Compute local bbox first (needed for objectBoundingBox gradients)
        lmin_x = lmin_y = 1e30
        lmax_x = lmax_y = -1e30
        for _closed, verbs in paths:
            for v in verbs:
                if v[0] in (0, 1):
                    lmin_x = min(lmin_x, v[1]); lmax_x = max(lmax_x, v[1])
                    lmin_y = min(lmin_y, v[2]); lmax_y = max(lmax_y, v[2])
                elif v[0] == 2:
                    for kx, ky in ((v[1], v[2]), (v[3], v[4]), (v[5], v[6])):
                        lmin_x = min(lmin_x, kx); lmax_x = max(lmax_x, kx)
                        lmin_y = min(lmin_y, ky); lmax_y = max(lmax_y, ky)
        if lmin_x > lmax_x:
            return
        local_bbox = (lmin_x, lmin_y, lmax_x, lmax_y)

        fill_val = st.get("fill")
        stroke_val = st.get("stroke")
        fill_grad_idx = -1
        stroke_grad_idx = -1

        fill_url = parse_url_id(fill_val)
        if fill_url:
            fill_grad_idx = build_shape_gradient(fill_url, mat, local_bbox, fop)
            fill_col = 0xFF000000 if fill_grad_idx < 0 else 0
        else:
            fill_col = parse_color(fill_val, fop, cur_col)

        stroke_url = parse_url_id(stroke_val)
        if stroke_url:
            stroke_grad_idx = build_shape_gradient(stroke_url, mat, local_bbox, sop)
            stroke_col = 0xFF000000 if stroke_grad_idx < 0 else 0
        else:
            stroke_col = parse_color(stroke_val, sop, cur_col)

        sw = parse_length(st.get("stroke-width"), 1.0)
        mat_scale = math.sqrt(abs(mat[0] * mat[3] - mat[1] * mat[2]))
        sw_scaled = sw * mat_scale

        has_fill = (fill_grad_idx >= 0) or (fill_col is not None and ((fill_col >> 24) & 0xFF) > 0)
        has_stroke = ((stroke_grad_idx >= 0) or (stroke_col is not None and ((stroke_col >> 24) & 0xFF) > 0)) and sw_scaled > 0.0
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
            fill_grad_idx,
            stroke_grad_idx,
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

    use_v2 = len(gradients) > 0
    buf = bytearray()
    buf.extend(struct.pack("<4sHHffI", b"EVEC", 2 if use_v2 else 1, 0, vw, vh, len(shapes)))
    if use_v2:
        buf.extend(struct.pack("<H", len(gradients)))
        for gtype, spread, inv_m, fx_u, fy_u, stops_out in gradients:
            buf.extend(struct.pack("<BBH6fff", gtype, spread, len(stops_out),
                                   inv_m[0], inv_m[1], inv_m[2], inv_m[3], inv_m[4], inv_m[5],
                                   fx_u, fy_u))
            for off, col in stops_out:
                buf.extend(struct.pack("<fI", off, col & 0xFFFFFFFF))
    for fill_col, stroke_col, sw, flags, fgi, sgi, min_x, min_y, max_x, max_y, t_paths in shapes:
        buf.extend(struct.pack("<IIfB3sffffH",
                               fill_col & 0xFFFFFFFF, stroke_col & 0xFFFFFFFF, sw,
                               flags & 0xFF, b"\x00\x00\x00",
                               min_x, min_y, max_x, max_y, len(t_paths)))
        if use_v2:
            buf.extend(struct.pack("<hh", fgi, sgi))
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


def _eval_gradient_argb(grad, x: float, y: float) -> int:
    gtype, spread, inv_m, fx, fy, stops = grad
    if not stops:
        return 0
    if len(stops) == 1:
        return stops[0][1]

    ux = inv_m[0] * x + inv_m[2] * y + inv_m[4]
    uy = inv_m[1] * x + inv_m[3] * y + inv_m[5]

    if gtype == 0:
        t = ux
    else:
        flen_sq = fx * fx + fy * fy
        if flen_sq < 1e-6:
            t = math.hypot(ux, uy)
        else:
            dx = ux - fx
            dy = uy - fy
            a = dx * dx + dy * dy
            if a < 1e-10:
                t = 0.0
            else:
                b = fx * dx + fy * dy
                c = flen_sq - 1.0
                disc = max(0.0, b * b - a * c)
                s = (-b + math.sqrt(disc)) / a
                t = (1.0 / s) if s > 1e-6 else 1.0

    if spread == 2:
        t = t - math.floor(t)
    elif spread == 1:
        t = abs(t)
        ip = int(math.floor(t))
        frac = t - ip
        t = (1.0 - frac) if (ip & 1) else frac
    else:
        t = max(0.0, min(1.0, t))

    if t <= stops[0][0]:
        return stops[0][1]
    if t >= stops[-1][0]:
        return stops[-1][1]

    for i in range(len(stops) - 1):
        o0, c0 = stops[i]
        o1, c1 = stops[i + 1]
        if t <= o1:
            span = o1 - o0
            f = max(0.0, min(1.0, (t - o0) / span)) if span > 1e-6 else 0.0
            inv = 1.0 - f
            a = int(round(((c0 >> 24) & 0xFF) * inv + ((c1 >> 24) & 0xFF) * f))
            r = int(round(((c0 >> 16) & 0xFF) * inv + ((c1 >> 16) & 0xFF) * f))
            g = int(round(((c0 >> 8) & 0xFF) * inv + ((c1 >> 8) & 0xFF) * f))
            b = int(round((c0 & 0xFF) * inv + (c1 & 0xFF) * f))
            return ((a & 0xFF) << 24) | ((r & 0xFF) << 16) | ((g & 0xFF) << 8) | (b & 0xFF)
    return stops[-1][1]


def _color_max_diff(c0: int, c1: int) -> int:
    return max(
        abs(((c0 >> 24) & 0xFF) - ((c1 >> 24) & 0xFF)),
        abs(((c0 >> 16) & 0xFF) - ((c1 >> 16) & 0xFF)),
        abs(((c0 >> 8) & 0xFF) - ((c1 >> 8) & 0xFF)),
        abs((c0 & 0xFF) - (c1 & 0xFF)),
    )


def _avg_argb(c0: int, c1: int) -> int:
    a = (((c0 >> 24) & 0xFF) + ((c1 >> 24) & 0xFF)) >> 1
    r = (((c0 >> 16) & 0xFF) + ((c1 >> 16) & 0xFF)) >> 1
    g = (((c0 >> 8) & 0xFF) + ((c1 >> 8) & 0xFF)) >> 1
    b = ((c0 & 0xFF) + (c1 & 0xFF)) >> 1
    return (a << 24) | (r << 16) | (g << 8) | b


def _parse_evec_shapes(raw_evec: bytes):
    magic, ver, _flags, vw, vh, shape_count = struct.unpack_from("<4sHHffI", raw_evec, 0)
    assert magic == b"EVEC" and ver in (1, 2)
    pos = 20
    gradients = []
    if ver == 2:
        (grad_count,) = struct.unpack_from("<H", raw_evec, pos)
        pos += 2
        for _ in range(grad_count):
            gtype, spread, stop_count, m0, m1, m2, m3, m4, m5, fx, fy = struct.unpack_from("<BBH6fff", raw_evec, pos)
            pos += 36
            stops = []
            for _s in range(stop_count):
                off, col = struct.unpack_from("<fI", raw_evec, pos)
                pos += 8
                stops.append((off, col))
            gradients.append((gtype, spread, (m0, m1, m2, m3, m4, m5), fx, fy, stops))

    shapes = []
    for _ in range(shape_count):
        fill_col, stroke_col, sw, sflags, _pad, min_x, min_y, max_x, max_y, path_count = struct.unpack_from(
            "<IIfB3sffffH", raw_evec, pos
        )
        pos += 34
        fgi = sgi = -1
        if ver == 2:
            fgi, sgi = struct.unpack_from("<hh", raw_evec, pos)
            pos += 4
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
        shapes.append((fill_col, stroke_col, sw, sflags, fgi, sgi, min_x, min_y, max_x, max_y, t_paths))
    return vw, vh, gradients, shapes


def svg_to_emsh_bytes(svg_text: str, cols: int = 9, rows: int = 6) -> bytes:
    import numpy as np
    import mapbox_earcut as earcut

    raw_evec = svg_to_evec_bytes(svg_text)
    vw, vh, gradients, shapes = _parse_evec_shapes(raw_evec)

    cell_w = vw / float(cols)
    cell_h = vh / float(rows)
    cell_count = cols * rows
    cell_indices: List[List[int]] = [[] for _ in range(cell_count)]
    vertices: List[Tuple[float, float, int]] = []

    def emit_grad_tri(p0, c0, p1, c1, p2, c2, grad, depth: int, out_tris: List[int]) -> None:
        if depth < 4:
            m01 = ((p0[0] + p1[0]) * 0.5, (p0[1] + p1[1]) * 0.5)
            m12 = ((p1[0] + p2[0]) * 0.5, (p1[1] + p2[1]) * 0.5)
            m20 = ((p2[0] + p0[0]) * 0.5, (p2[1] + p0[1]) * 0.5)
            cm01 = _eval_gradient_argb(grad, m01[0], m01[1])
            cm12 = _eval_gradient_argb(grad, m12[0], m12[1])
            cm20 = _eval_gradient_argb(grad, m20[0], m20[1])
            err = max(
                _color_max_diff(cm01, _avg_argb(c0, c1)),
                _color_max_diff(cm12, _avg_argb(c1, c2)),
                _color_max_diff(cm20, _avg_argb(c2, c0)),
            )
            if err > 4:
                emit_grad_tri(p0, c0, m01, cm01, m20, cm20, grad, depth + 1, out_tris)
                emit_grad_tri(m01, cm01, p1, c1, m12, cm12, grad, depth + 1, out_tris)
                emit_grad_tri(m20, cm20, m12, cm12, p2, c2, grad, depth + 1, out_tris)
                emit_grad_tri(m01, cm01, m12, cm12, m20, cm20, grad, depth + 1, out_tris)
                return
        b = len(vertices)
        vertices.append((float(p0[0]), float(p0[1]), _argb_to_abgr(c0)))
        vertices.append((float(p1[0]), float(p1[1]), _argb_to_abgr(c1)))
        vertices.append((float(p2[0]), float(p2[1]), _argb_to_abgr(c2)))
        out_tris.extend([b, b + 1, b + 2])

    def add_fill_triangles(subpaths, fill_abgr: int, fill_grad, target_cells: List[int]) -> None:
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
            if fill_grad is None:
                base_v = len(vertices)
                for x, y in flat_pts:
                    vertices.append((float(x), float(y), fill_abgr))
                tri_list = [base_v + int(idx) for idx in tris]
            else:
                # 2-stop linear gradient is exact without subdivision; multi-stop/radial subdivides adaptively
                needs_subdiv = (fill_grad[0] == 1) or (len(fill_grad[5]) > 2) or (fill_grad[1] != 0)
                if not needs_subdiv:
                    base_v = len(vertices)
                    for x, y in flat_pts:
                        col = _eval_gradient_argb(fill_grad, x, y)
                        vertices.append((float(x), float(y), _argb_to_abgr(col)))
                    tri_list = [base_v + int(idx) for idx in tris]
                else:
                    tri_list = []
                    for ti in range(0, len(tris), 3):
                        p0 = flat_pts[int(tris[ti])]
                        p1 = flat_pts[int(tris[ti + 1])]
                        p2 = flat_pts[int(tris[ti + 2])]
                        c0 = _eval_gradient_argb(fill_grad, p0[0], p0[1])
                        c1 = _eval_gradient_argb(fill_grad, p1[0], p1[1])
                        c2 = _eval_gradient_argb(fill_grad, p2[0], p2[1])
                        emit_grad_tri(p0, c0, p1, c1, p2, c2, fill_grad, 0, tri_list)
            for cidx in target_cells:
                cell_indices[cidx].extend(tri_list)

    def add_stroke_triangles(subpaths, sw: float, stroke_abgr: int, stroke_grad, target_cells: List[int]) -> None:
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
                if stroke_grad is None:
                    c00 = c01 = c10 = c11 = stroke_abgr
                else:
                    c00 = _argb_to_abgr(_eval_gradient_argb(stroke_grad, x0 + nx, y0 + ny))
                    c01 = _argb_to_abgr(_eval_gradient_argb(stroke_grad, x0 - nx, y0 - ny))
                    c10 = _argb_to_abgr(_eval_gradient_argb(stroke_grad, x1 + nx, y1 + ny))
                    c11 = _argb_to_abgr(_eval_gradient_argb(stroke_grad, x1 - nx, y1 - ny))
                vertices.append((x0 + nx, y0 + ny, c00))
                vertices.append((x0 - nx, y0 - ny, c01))
                vertices.append((x1 + nx, y1 + ny, c10))
                vertices.append((x1 - nx, y1 - ny, c11))
                tri_list.extend([b, b + 1, b + 2, b + 1, b + 3, b + 2])
                if prev_r is not None:
                    # Simple bevel fill at join
                    tri_list.extend([prev_l, prev_r, b, prev_r, b + 1, b])
                prev_l = b + 2
                prev_r = b + 3
            if tri_list:
                for cidx in target_cells:
                    cell_indices[cidx].extend(tri_list)

    for fill_col, stroke_col, sw, sflags, fgi, sgi, min_x, min_y, max_x, max_y, t_paths in shapes:
        fill_grad = gradients[fgi] if (0 <= fgi < len(gradients)) else None
        stroke_grad = gradients[sgi] if (0 <= sgi < len(gradients)) else None
        has_fill = (sflags & 1) != 0 and (fill_grad is not None or ((fill_col >> 24) & 0xFF) > 0)
        has_stroke = (sflags & 2) != 0 and sw > 0.0 and (stroke_grad is not None or ((stroke_col >> 24) & 0xFF) > 0)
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
            add_fill_triangles(subpaths, _argb_to_abgr(fill_col), fill_grad, target_cells)
        if has_stroke:
            add_stroke_triangles(subpaths, sw, _argb_to_abgr(stroke_col), stroke_grad, target_cells)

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
    ap.add_argument("--normalize", action="store_true", help="Pre-normalize SVG via usvg or inkscape if available (outlines text, inlines CSS)")
    ap.add_argument("--lint", action="store_true", help="Run SVG preflight linter and report unsupported features")
    ap.add_argument("--update-eats", help="Update deck_blob & format in an .eats file")
    args = ap.parse_args()

    svg_path = Path(args.input)
    svg_text = svg_path.read_text(encoding="utf-8")
    if args.normalize:
        svg_text = normalize_svg_external(svg_text)
    if args.lint:
        report = lint_svg(svg_text)
        c = report["counts"]
        print(f"[svg_to_evec] Lint: shapes={c['shapes']}, linearGrad={c['linearGradient']}, radialGrad={c['radialGradient']}, "
              f"text={c['text']}, image={c['image']}, filter={c['filter']}, clipPath={c['clipPath']}")
        for w in report["warnings"]:
            print(f"  [WARN] {w}")
        if not args.output and not args.update_eats:
            return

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

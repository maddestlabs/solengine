#!/usr/bin/env python3
"""
Generate SolEngine Docs Homepage Clockwork Medallion SVG Icons
==============================================================
Exports crisp SVG versions of the in-game Clockwork Toolbar medallions using the
exact low-poly vector meshes from src/ui/svg_icon_renderer.cpp and ClockworkPalette
from include/solengine/ui/clockwork_theme.hpp:

  - docs/public/icons/help-medallion.svg       (in-game '?' Help icon)
  - docs/public/icons/library-medallion.svg    (in-game 3-card Game Library icon)
  - docs/public/icons/settings-medallion.svg   (SolEngine 'S' emblem in Clockwork Brass medallion)
  - docs/public/icons/eatscript-medallion.svg  (Eatsbits / Eatscript logo in Clockwork Brass & Furnace Amber)

Usage:
    python tools/generate_doc_icons.py
"""
from __future__ import annotations

import math
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "docs" / "public" / "icons"

# Matches ClockworkPalette brassBright (#f0cc5c) + brassHighlight (#ffeba3)
# shaded via drawLowPolyMesh (shade 0=0.58*base, 1=base, 2=0.45*base+0.55*hi, 3=hi)
BRASS_SHADES = {
    0: "#8b7635",
    1: "#f0cc5c",
    2: "#f8dd83",
    3: "#ffeba3",
}

# Matches ClockworkPalette furnaceAmber / furnaceCore for Eatscript's floating bits
AMBER_SHADES = {
    0: "#b84a0a",
    1: "#f27514",
    2: "#ff9b2e",
    3: "#ffc966",
}


def medallion_shell(grad_id: str, dark_dial: bool = False) -> str:
    """Render the circular Clockwork Medallion bezel, rivets, and domed dial."""
    cx, cy, r, fr = 64.0, 64.0, 56.0, 39.2
    rivets = []
    for i in range(4):
        ang = i * (math.pi / 2.0)
        rx = cx + math.cos(ang) * (r * 0.87)
        ry = cy + math.sin(ang) * (r * 0.87)
        rivets.append(
            f'  <circle cx="{rx:.2f}" cy="{ry:.2f}" r="2.4" fill="#f0cc5c" stroke="#523d15" stroke-width="0.9"/>'
        )

    if dark_dial:
        grad = (
            f'    <radialGradient id="{grad_id}" cx="40%" cy="36%" r="68%">\n'
            f'      <stop offset="0%" stop-color="#322c26"/>\n'
            f'      <stop offset="55%" stop-color="#1d1915"/>\n'
            f'      <stop offset="100%" stop-color="#110e0b"/>\n'
            f'    </radialGradient>'
        )
        ring_dark = "#0a0806"
        ring_hi = "#f0cc5c"
    else:
        grad = (
            f'    <radialGradient id="{grad_id}" cx="38%" cy="36%" r="68%">\n'
            f'      <stop offset="0%" stop-color="#e08a57"/>\n'
            f'      <stop offset="52%" stop-color="#b86638"/>\n'
            f'      <stop offset="100%" stop-color="#6b381f"/>\n'
            f'    </radialGradient>'
        )
        ring_dark = "#6b381f"
        ring_hi = "#ffeba3"

    return (
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 128 128" width="128" height="128">\n'
        "  <defs>\n"
        f"{grad}\n"
        f'    <linearGradient id="{grad_id}_bezel" x1="15%" y1="10%" x2="85%" y2="90%">\n'
        '      <stop offset="0%" stop-color="#f0cc5c"/>\n'
        '      <stop offset="50%" stop-color="#c79e38"/>\n'
        '      <stop offset="100%" stop-color="#75571f"/>\n'
        "    </linearGradient>\n"
        f'    <filter id="{grad_id}_shadow" x="-15%" y="-15%" width="130%" height="130%">\n'
        '      <feDropShadow dx="0" dy="2.5" stdDeviation="2.5" flood-color="#0a0805" flood-opacity="0.55"/>\n'
        "    </filter>\n"
        "  </defs>\n"
        f'  <g filter="url(#{grad_id}_shadow)">\n'
        f'    <circle cx="64" cy="64" r="{r:.1f}" fill="#523d15" stroke="#75571f" stroke-width="2"/>\n'
        f'    <circle cx="64" cy="64" r="{r * 0.92:.2f}" fill="none" stroke="url(#{grad_id}_bezel)" stroke-width="3.2"/>\n'
        f'    <circle cx="64" cy="64" r="{r * 0.82:.2f}" fill="none" stroke="#523d15" stroke-width="1.8"/>\n'
        "  </g>\n"
        + "\n".join(rivets)
        + "\n"
        f'  <circle cx="64" cy="64" r="{fr:.2f}" fill="url(#{grad_id})"/>\n'
        f'  <circle cx="64" cy="64" r="{fr * 0.76:.2f}" fill="none" stroke="{ring_dark}" stroke-opacity="0.38" stroke-width="1.4"/>\n'
        f'  <circle cx="64" cy="64" r="{fr * 0.73:.2f}" fill="none" stroke="{ring_hi}" stroke-opacity="0.22" stroke-width="1.0"/>\n'
    )


def render_tris(
    tris: list[tuple[float, float, float, float, float, float, int]],
    radius: float,
    palette: dict[int, str] = BRASS_SHADES,
    cx: float = 64.0,
    cy: float = 64.0,
) -> str:
    off = max(2.2, radius * 0.11)
    lines = ['  <g opacity="0.82">']
    for x0, y0, x1, y1, x2, y2, _ in tris:
        pts = (
            f"{cx + x0 * radius + off:.2f},{cy + y0 * radius + off:.2f} "
            f"{cx + x1 * radius + off:.2f},{cy + y1 * radius + off:.2f} "
            f"{cx + x2 * radius + off:.2f},{cy + y2 * radius + off:.2f}"
        )
        lines.append(f'    <polygon points="{pts}" fill="#0a0805"/>')
    lines.append("  </g>")
    lines.append("  <g>")
    for x0, y0, x1, y1, x2, y2, sh in tris:
        c = palette[sh]
        pts = (
            f"{cx + x0 * radius:.2f},{cy + y0 * radius:.2f} "
            f"{cx + x1 * radius:.2f},{cy + y1 * radius:.2f} "
            f"{cx + x2 * radius:.2f},{cy + y2 * radius:.2f}"
        )
        lines.append(
            f'    <polygon points="{pts}" fill="{c}" stroke="{c}" stroke-width="0.35" stroke-linejoin="miter"/>'
        )
    lines.append("  </g>")
    return "\n".join(lines)


def main() -> None:
    OUT_DIR.mkdir(parents=True, exist_ok=True)

    # 1. Exact drawHelpIcon mesh from src/ui/svg_icon_renderer.cpp
    help_tris = [
        (-0.46, -0.34, -0.46, -0.66, -0.20, -0.62, 2),
        (-0.46, -0.34, -0.20, -0.62, -0.20, -0.34, 1),
        (-0.46, -0.66, -0.14, -0.92, -0.20, -0.62, 3),
        (-0.14, -0.92, 0.22, -0.92, -0.20, -0.62, 3),
        (0.22, -0.92, 0.16, -0.62, -0.20, -0.62, 2),
        (0.22, -0.92, 0.54, -0.64, 0.16, -0.62, 2),
        (0.54, -0.64, 0.26, -0.48, 0.16, -0.62, 1),
        (0.54, -0.64, 0.54, -0.14, 0.26, -0.48, 1),
        (0.54, -0.14, 0.26, -0.20, 0.26, -0.48, 0),
        (0.54, -0.14, 0.14, 0.20, 0.26, -0.20, 0),
        (0.26, -0.20, 0.14, 0.20, -0.12, 0.04, 1),
        (0.14, 0.20, 0.14, 0.38, -0.12, 0.38, 0),
        (0.14, 0.20, -0.12, 0.38, -0.12, 0.04, 1),
        (0.00, 0.54, 0.20, 0.74, 0.00, 0.94, 0),
        (0.00, 0.54, 0.00, 0.94, -0.20, 0.74, 3),
    ]
    (OUT_DIR / "help-medallion.svg").write_text(
        medallion_shell("help") + render_tris(help_tris, 23.5) + "\n</svg>\n",
        encoding="utf-8",
    )

    # 2. Exact drawGameLibraryIcon mesh from src/ui/svg_icon_renderer.cpp
    lib_tris = [
        (-0.88, -0.42, -0.28, -0.62, -0.08, 0.48, 0),
        (-0.88, -0.42, -0.08, 0.48, -0.68, 0.68, 0),
        (-0.42, -0.78, 0.26, -0.78, 0.26, 0.42, 1),
        (-0.42, -0.78, 0.26, 0.42, -0.42, 0.42, 1),
        (-0.05, -0.52, 0.76, -0.34, 0.52, 0.82, 2),
        (-0.05, -0.52, 0.52, 0.82, -0.29, 0.64, 2),
        (0.28, -0.10, 0.20, 0.40, 0.02, 0.11, 3),
        (0.28, -0.10, 0.46, 0.19, 0.20, 0.40, 0),
    ]
    (OUT_DIR / "library-medallion.svg").write_text(
        medallion_shell("lib") + render_tris(lib_tris, 25.0) + "\n</svg>\n",
        encoding="utf-8",
    )

    # 3. Eatsbits / Eatscript logo adapted to Clockwork Brass & Furnace Amber
    # Blocky creature 'E' facing right with circular eye + two floating bits
    eats_body = [
        # Left vertical spine
        (-0.74, -0.74, -0.18, -0.74, -0.18, 0.10, 3),
        (-0.74, -0.74, -0.18, 0.10, -0.74, 0.10, 2),
        (-0.74, 0.10, -0.18, 0.10, -0.18, 0.74, 1),
        (-0.74, 0.10, -0.18, 0.74, -0.74, 0.74, 1),
        # Upper jaw
        (-0.18, -0.74, 0.44, -0.74, 0.44, -0.14, 2),
        (-0.18, -0.74, 0.44, -0.14, -0.18, -0.14, 1),
        # Lower jaw
        (-0.18, 0.34, 0.44, 0.34, 0.44, 0.74, 1),
        (-0.18, 0.34, 0.44, 0.74, -0.18, 0.74, 0),
    ]
    eats_bits = [
        # Upper larger bit
        (0.54, -0.10, 0.84, -0.10, 0.84, 0.20, 2),
        (0.54, -0.10, 0.84, 0.20, 0.54, 0.20, 1),
        # Lower smaller bit
        (0.54, 0.36, 0.76, 0.36, 0.76, 0.58, 2),
        (0.54, 0.36, 0.76, 0.58, 0.54, 0.58, 0),
    ]
    er = 24.5
    eye_cx = 64.0 + 0.02 * er
    eye_cy = 64.0 - 0.44 * er
    eye_r = 0.165 * er
    eye_svg = (
        f'  <circle cx="{eye_cx:.2f}" cy="{eye_cy:.2f}" r="{eye_r:.2f}" '
        'fill="#1d1915" stroke="#75571f" stroke-width="1.1"/>\n'
        f'  <circle cx="{eye_cx - 0.7:.2f}" cy="{eye_cy - 0.7:.2f}" r="{eye_r * 0.50:.2f}" fill="#f27514"/>'
    )
    (OUT_DIR / "eatscript-medallion.svg").write_text(
        medallion_shell("eats", dark_dial=True)
        + render_tris(eats_body, er, BRASS_SHADES)
        + "\n"
        + render_tris(eats_bits, er, AMBER_SHADES)
        + "\n"
        + eye_svg
        + "\n</svg>\n",
        encoding="utf-8",
    )

    # 4. SolEngine 'S' emblem (exact faceted golden polygons from docs/public/solengine_logo.svg)
    #    placed inside the matching dark-dial Clockwork Brass medallion
    logo_svg = (ROOT / "docs" / "public" / "solengine_logo.svg").read_text(encoding="utf-8")
    s_polys = []
    for line in logo_svg.splitlines():
        stripped = line.strip()
        if "<polygon " not in stripped or 'fill="#' not in stripped:
            continue
        hex_color = stripped.split('fill="#', 1)[1][:6]
        r_c, g_c, b_c = int(hex_color[0:2], 16), int(hex_color[2:4], 16), int(hex_color[4:6], 16)
        # Keep only the warm gold/amber S-emblem facets (exclude neutral steel-gray ring facets)
        if r_c - b_c > 40:
            s_polys.append(stripped)
    # Scale from 512x512 logo space (center 256,256) into 128x128 medallion (center 64,64)
    scale = 0.215
    tx = 64.0 - 256.0 * scale
    ty = 64.0 - 256.0 * scale
    s_shadow_polys = [
        p.split(" fill=")[0] + ' fill="#0a0805"/>'
        for p in s_polys
    ]
    s_group = (
        f'  <g transform="translate({tx + 2.2:.2f},{ty + 2.2:.2f}) scale({scale:.4f})" opacity="0.78">\n'
        + "\n".join(f"    {p}" for p in s_shadow_polys)
        + "\n  </g>\n"
        + f'  <g transform="translate({tx:.2f},{ty:.2f}) scale({scale:.4f})">\n'
        + "\n".join(f"    {p}" for p in s_polys)
        + "\n  </g>"
    )
    (OUT_DIR / "settings-medallion.svg").write_text(
        medallion_shell("sol", dark_dial=True) + s_group + "\n</svg>\n",
        encoding="utf-8",
    )

    print(f"[generate_doc_icons] Wrote 4 SVG medallions to {OUT_DIR.relative_to(ROOT)}")


if __name__ == "__main__":
    main()

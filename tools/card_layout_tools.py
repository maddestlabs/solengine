#!/usr/bin/env python3
"""
Open Card Layout Format (`card-layout/1`) CLI Utility
=====================================================
Zero-dependency Python 3 tool for working with `card-layout/1` layouts:
  1. validate <file.sollayout.json>           — Validate structure, roles, and card tokens
  2. from-mahjong <in.lay> <out.sollayout.json> [--name NAME]
                                              — Convert KMahjongg / Kyodai .lay to card-layout/1
  3. to-svg <in.sollayout.json> <out.svg>     — Render an SVG tabletop diagram (with rotations, z-layers, fans & arcs)
  4. encode <in.sollayout.json>               — Print single-line CL1: share code
  5. decode <CL1:...> [out.sollayout.json]    — Decode CL1: share code back to formatted JSON
"""

import argparse
import base64
import json
import math
import re
import sys
from pathlib import Path

VALID_ROLES = {
    "tableau", "foundation", "stock", "waste", "freecell", "reserve",
    "hand", "trick", "meld", "discard", "kitty", "loose",
}
VALID_VISIBILITY = {"public", "owner", "hidden"}
VALID_DEAL_FACE = {"down", "up", "top_up", "pattern"}
CARD_TOKEN_RE = re.compile(
    r"^[~!]?(?:[A2-9TJQKa2-9tjqk][SHDCshdc]|10[SHDCshdc]|[Jj][BRbr])(?:#[1-9][0-9]*)?$"
)


def validate_doc(doc: dict) -> list[str]:
    errors: list[str] = []
    if not isinstance(doc, dict):
        return ["Root must be a JSON object"]
    if doc.get("spec") != "card-layout/1":
        errors.append(f"Expected spec == 'card-layout/1', got {doc.get('spec')!r}")
    piles = doc.get("piles")
    if not isinstance(piles, list) or len(piles) == 0:
        errors.append("'piles' must be a non-empty array")
        return errors

    seats = doc.get("seats", 1)
    if not isinstance(seats, int) or seats < 1 or seats > 16:
        errors.append(f"'seats' must be an integer in [1, 16], got {seats!r}")

    for idx, p in enumerate(piles):
        prefix = f"piles[{idx}]"
        if not isinstance(p, dict):
            errors.append(f"{prefix}: must be an object")
            continue
        for axis in ("x", "y"):
            if axis not in p or not isinstance(p[axis], (int, float)):
                errors.append(f"{prefix}: missing numeric '{axis}'")
        role = p.get("role", "tableau")
        if role not in VALID_ROLES:
            errors.append(f"{prefix}: invalid role {role!r}")
        vis = p.get("visibility", "public")
        if vis not in VALID_VISIBILITY:
            errors.append(f"{prefix}: invalid visibility {vis!r}")
        owner = p.get("owner")
        if owner is not None:
            if not isinstance(owner, int) or owner < 0 or owner >= seats:
                errors.append(f"{prefix}: owner {owner!r} out of range for seats={seats}")
        for fk in ("fan", "fan_down", "fan_up"):
            if fk in p:
                fv = p[fk]
                if not isinstance(fv, list) or len(fv) != 2 or not all(isinstance(v, (int, float)) for v in fv):
                    errors.append(f"{prefix}.{fk}: must be [dx, dy] numeric array")
        if "deal" in p and p["deal"] is not None:
            d = p["deal"]
            if not isinstance(d, dict) or not isinstance(d.get("count"), int) or d["count"] < 0:
                errors.append(f"{prefix}.deal: must have non-negative integer 'count'")
            elif d.get("face", "down") not in VALID_DEAL_FACE:
                errors.append(f"{prefix}.deal.face: invalid value {d.get('face')!r}")
        if "cards" in p and p["cards"] is not None:
            if not isinstance(p["cards"], list):
                errors.append(f"{prefix}.cards: must be an array")
            else:
                for ci, tok in enumerate(p["cards"]):
                    if not isinstance(tok, str) or not CARD_TOKEN_RE.match(tok):
                        errors.append(f"{prefix}.cards[{ci}]: invalid card token {tok!r}")
    return errors


def convert_mahjong_lay(lay_path: Path, name: str | None = None) -> dict:
    """
    Convert classic KMahjongg / Kyodai .lay text format to `card-layout/1`.
    Each tile occupies a 2x2 half-tile footprint; top-left of a tile is marked '1'
    (with '2','3','4' filling the other three half-cells).
    """
    raw_lines = [line.rstrip("\r\n") for line in lay_path.read_text(encoding="utf-8", errors="replace").splitlines()]
    # Skip header lines like 'kmahjongg-layout-v1.0' or comments starting with '#'
    grid_lines: list[str] = []
    for line in raw_lines:
        s = line.strip()
        if not s or s.startswith("#") or s.lower().startswith("kmahjongg") or s.lower().startswith("kyodai"):
            continue
        if all(ch in ".01234 " for ch in s):
            grid_lines.append(line)

    if not grid_lines:
        raise ValueError(f"No tile grid rows found in {lay_path}")

    # Standard KMahjongg boards are 16 rows per layer (sometimes 16 or 20); infer rows-per-layer.
    rows_per_layer = 16 if len(grid_lines) % 16 == 0 else len(grid_lines)
    num_layers = max(1, len(grid_lines) // rows_per_layer)

    coords: list[tuple[float, float, int]] = []
    for z in range(num_layers):
        layer_rows = grid_lines[z * rows_per_layer : (z + 1) * rows_per_layer]
        for r, row in enumerate(layer_rows):
            for c, ch in enumerate(row):
                if ch == "1":
                    # Half-tile units -> card-width units (1 tile width = 1.0 cw, height = 1.4 cw)
                    ux = (c + 1.0) * 0.52
                    uy = (r + 1.0) * 0.72 - z * 0.08
                    coords.append((ux, uy, z))

    if not coords:
        raise ValueError(f"No tile anchors ('1') found in {lay_path}")

    mid_x = 0.5 * (min(p[0] for p in coords) + max(p[0] for p in coords))
    mid_y = 0.5 * (min(p[1] for p in coords) + max(p[1] for p in coords))

    piles = []
    for idx, (ux, uy, z) in enumerate(coords):
        piles.append({
            "id": f"tile_{idx}",
            "role": "tableau",
            "x": round(ux - mid_x, 4),
            "y": round(uy - mid_y, 4),
            "z": z,
            "slot": False,
            "deal": {"count": 1, "face": "up"},
        })

    return {
        "spec": "card-layout/1",
        "name": name or lay_path.stem.replace("_", " ").title(),
        "description": f"Converted from Mahjong layout {lay_path.name}",
        "tags": ["solitaire", "mahjong", "layered"],
        "mode": "template",
        "fit": "uniform",
        "decks": max(1, (len(piles) + 51) // 52),
        "piles": piles,
    }


def render_svg(doc: dict, scale: float = 64.0) -> str:
    aspect = float(doc.get("card_aspect", 1.4))
    cw = scale
    ch = scale * aspect

    # Collect cards to draw sorted by (z, pile_idx, card_idx)
    draw_items: list[tuple[int, int, float, float, float, bool, str, bool]] = []
    min_x, max_x = 1e9, -1e9
    min_y, max_y = 1e9, -1e9

    def expand_bounds(cx: float, cy: float, deg: float) -> None:
        nonlocal min_x, max_x, min_y, max_y
        rad = math.radians(deg)
        ca, sa = abs(math.cos(rad)), abs(math.sin(rad))
        ex = 0.5 * cw * ca + 0.5 * ch * sa
        ey = 0.5 * cw * sa + 0.5 * ch * ca
        min_x = min(min_x, cx - ex)
        max_x = max(max_x, cx + ex)
        min_y = min(min_y, cy - ey)
        max_y = max(max_y, cy + ey)

    for p_idx, p in enumerate(doc.get("piles", [])):
        px = float(p.get("x", 0.0)) * cw
        py = float(p.get("y", 0.0)) * cw
        rot = float(p.get("rot", 0.0))
        z = int(p.get("z", 0))
        slot = bool(p.get("slot", True))
        arc = float(p.get("arc", 0.0))

        fan = p.get("fan", [0.0, 0.0])
        fan_down = p.get("fan_down", fan)
        fan_up = p.get("fan_up", fan)

        cards = p.get("cards")
        deal = p.get("deal")
        if isinstance(cards, list) and len(cards) > 0:
            entries = [(not tok.startswith(("~", "!")), tok.lstrip("~!")) for tok in cards]
        elif isinstance(deal, dict) and deal.get("count", 0) > 0:
            cnt = int(deal["count"])
            face = deal.get("face", "down")
            pat = deal.get("pattern", "")
            entries = []
            for i in range(cnt):
                if face == "up":
                    up = True
                elif face == "top_up":
                    up = (i == cnt - 1)
                elif face == "pattern" and i < len(pat):
                    up = pat[i].upper() == "U"
                else:
                    up = False
                entries.append((up, ""))
        else:
            entries = []

        if slot or not entries:
            expand_bounds(px, py, rot)
            draw_items.append((z * 1000 - 1, p_idx, px, py, rot, False, p.get("id", ""), True))

        n = len(entries)
        cur_x, cur_y = px, py
        for ci, (is_up, label) in enumerate(entries):
            card_rot = rot
            if n > 1 and abs(arc) > 0.01:
                t = (ci / (n - 1)) - 0.5
                card_rot = rot + t * arc
            expand_bounds(cur_x, cur_y, card_rot)
            draw_items.append((z * 1000 + ci, p_idx, cur_x, cur_y, card_rot, is_up, label, False))
            step = fan_up if is_up else fan_down
            cur_x += float(step[0]) * cw
            cur_y += float(step[1]) * cw

    if min_x > max_x:
        min_x, max_x, min_y, max_y = -cw, cw, -ch, ch

    pad = cw * 0.45
    vx = min_x - pad
    vy = min_y - pad
    vw = (max_x - min_x) + 2 * pad
    vh = (max_y - min_y) + 2 * pad

    draw_items.sort(key=lambda it: (it[0], it[1]))
    lines = [
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{vx:.1f} {vy:.1f} {vw:.1f} {vh:.1f}" '
        f'width="{min(1200, max(400, int(vw)))}" height="{min(900, max(300, int(vh)))}">',
        f'  <rect x="{vx:.1f}" y="{vy:.1f}" width="{vw:.1f}" height="{vh:.1f}" fill="#14452b"/>',
    ]
    title = doc.get("name", "Card Layout")
    lines.append(f'  <title>{title}</title>')

    rx = cw * 0.08
    for _, _, cx, cy, deg, is_up, label, is_slot in draw_items:
        tf = f' transform="rotate({deg:.2f} {cx:.2f} {cy:.2f})"' if abs(deg) > 0.01 else ""
        x0 = cx - cw * 0.5
        y0 = cy - ch * 0.5
        if is_slot:
            lines.append(
                f'  <rect x="{x0:.2f}" y="{y0:.2f}" width="{cw:.2f}" height="{ch:.2f}" rx="{rx:.2f}" '
                f'fill="rgba(0,0,0,0.16)" stroke="rgba(255,255,255,0.28)" stroke-width="1.5" '
                f'stroke-dasharray="5 4"{tf}/>'
            )
        else:
            fill = "#f8f6ef" if is_up else "#234a78"
            stroke = "#222" if is_up else "#d7c49e"
            lines.append(
                f'  <rect x="{x0:.2f}" y="{y0:.2f}" width="{cw:.2f}" height="{ch:.2f}" rx="{rx:.2f}" '
                f'fill="{fill}" stroke="{stroke}" stroke-width="1.4"{tf}/>'
            )
            if is_up and label:
                is_red = label.endswith(("H", "D", "R"))
                color = "#b82222" if is_red else "#1a1a1a"
                lines.append(
                    f'  <text x="{x0 + 6:.2f}" y="{y0 + 18:.2f}" font-family="monospace" '
                    f'font-size="{cw * 0.22:.1f}" font-weight="bold" fill="{color}"{tf}>{label}</text>'
                )

    lines.append("</svg>")
    return "\n".join(lines) + "\n"


def encode_share_code(doc: dict) -> str:
    mini = json.dumps(doc, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
    b64 = base64.urlsafe_b64encode(mini).decode("ascii").rstrip("=")
    return f"CL1:{b64}"


def decode_share_code(code: str) -> dict:
    s = code.strip()
    if s[:4].upper() != "CL1:":
        raise ValueError("Share code must start with 'CL1:'")
    payload = s[4:]
    pad = "=" * ((4 - len(payload) % 4) % 4)
    raw = base64.urlsafe_b64decode(payload + pad).decode("utf-8")
    return json.loads(raw)


def main() -> int:
    parser = argparse.ArgumentParser(description="Open Card Layout Format (card-layout/1) CLI utility")
    sub = parser.add_subparsers(dest="cmd", required=True)

    p_val = sub.add_parser("validate", help="Validate a card-layout/1 JSON file")
    p_val.add_argument("input", type=Path)

    p_mj = sub.add_parser("from-mahjong", help="Convert a KMahjongg/Kyodai .lay file to card-layout/1")
    p_mj.add_argument("input", type=Path)
    p_mj.add_argument("output", type=Path)
    p_mj.add_argument("--name", default=None)

    p_svg = sub.add_parser("to-svg", help="Render a card-layout/1 JSON file to SVG")
    p_svg.add_argument("input", type=Path)
    p_svg.add_argument("output", type=Path)

    p_enc = sub.add_parser("encode", help="Encode a card-layout/1 JSON file to a CL1: share code")
    p_enc.add_argument("input", type=Path)

    p_dec = sub.add_parser("decode", help="Decode a CL1: share code to JSON")
    p_dec.add_argument("code")
    p_dec.add_argument("output", type=Path, nargs="?", default=None)

    args = parser.parse_args()

    if args.cmd == "validate":
        doc = json.loads(args.input.read_text(encoding="utf-8"))
        errs = validate_doc(doc)
        if errs:
            for e in errs:
                print(f"ERROR: {e}", file=sys.stderr)
            return 1
        print(f"OK: {args.input} ({len(doc['piles'])} piles, seats={doc.get('seats', 1)})")
        return 0

    if args.cmd == "from-mahjong":
        doc = convert_mahjong_lay(args.input, args.name)
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(json.dumps(doc, indent=2) + "\n", encoding="utf-8")
        print(f"Converted {args.input} -> {args.output} ({len(doc['piles'])} tiles)")
        return 0

    if args.cmd == "to-svg":
        doc = json.loads(args.input.read_text(encoding="utf-8"))
        errs = validate_doc(doc)
        if errs:
            for e in errs:
                print(f"ERROR: {e}", file=sys.stderr)
            return 1
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(render_svg(doc), encoding="utf-8")
        print(f"Rendered SVG -> {args.output}")
        return 0

    if args.cmd == "encode":
        doc = json.loads(args.input.read_text(encoding="utf-8"))
        print(encode_share_code(doc))
        return 0

    if args.cmd == "decode":
        doc = decode_share_code(args.code)
        text = json.dumps(doc, indent=2) + "\n"
        if args.output:
            args.output.parent.mkdir(parents=True, exist_ok=True)
            args.output.write_text(text, encoding="utf-8")
            print(f"Decoded -> {args.output}")
        else:
            print(text, end="")
        return 0

    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""
tools/convert_meuk_zip.py
Converts individual-card SVG ZIP packages from https://www.me.uk/cards/
(e.g. me.uk-poker-qr.zip, me.uk-poker-ghost-qr.zip) into SolEngine's
9x6 master SVG (6750x6300) and self-contained .eats v2 deck files
ready to upload to GitHub Gist.

Usage:
  python tools/convert_meuk_zip.py me.uk-poker-qr.zip --id meuk_poker --name "RevK Poker" -o meuk_poker.eats
  python tools/convert_meuk_zip.py me.uk-poker-ghost-qr.zip --id meuk_poker_ghost --name "RevK Poker Ghost" -o meuk_poker_ghost.eats
"""

import argparse
import base64
import copy
import os
import re
import sys
import xml.etree.ElementTree as ET
import zipfile
import zlib
from pathlib import Path
from typing import Dict, List, Optional, Tuple

SCRIPT_DIR = Path(__file__).resolve().parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

import svg_to_evec  # noqa: E402

SVG_NS = "http://www.w3.org/2000/svg"
XLINK_NS = "http://www.w3.org/1999/xlink"
ET.register_namespace("", SVG_NS)

# Exact 54-cell order expected by SolEngine's svgCellIndexForCard() + Jokers
SUIT_ORDER = ["S", "H", "C", "D"]
RANK_ORDER = ["A", "2", "3", "4", "5", "6", "7", "8", "9", "T", "J", "Q", "K"]
CARD_CODES: List[str] = [
    f"{r}{s}" for s in SUIT_ORDER for r in RANK_ORDER
] + ["1J", "2J"]

CELL_W = 750.0
CELL_H = 1050.0
GRID_COLS = 9
GRID_ROWS = 6
SHEET_W = CELL_W * GRID_COLS  # 6750
SHEET_H = CELL_H * GRID_ROWS  # 6300

INHERITED_ATTRS = (
    "fill", "fill-opacity", "fill-rule",
    "stroke", "stroke-width", "stroke-opacity",
    "stroke-linecap", "stroke-linejoin", "stroke-miterlimit",
    "opacity", "color", "style",
)


def local_tag(tag: str) -> str:
    return tag.split("}", 1)[-1].lower() if "}" in tag else tag.lower()


def parse_float(val: Optional[str], default: float = 0.0) -> float:
    if not val:
        return default
    m = re.match(r"^\s*([-+]?(?:\d*\.\d+|\d+)(?:[eE][-+]?\d+)?)", val)
    return float(m.group(1)) if m else default


def parse_viewbox(vb: Optional[str]) -> Optional[Tuple[float, float, float, float]]:
    if not vb:
        return None
    nums = [float(x) for x in re.findall(r"[-+]?(?:\d*\.\d+|\d+)(?:[eE][-+]?\d+)?", vb)]
    if len(nums) >= 4 and nums[2] > 0 and nums[3] > 0:
        return (nums[0], nums[1], nums[2], nums[3])
    return None


def compute_symbol_transform(
    vx: float, vy: float, vw: float, vh: float,
    ux: float, uy: float, uw: float, uh: float,
    par: str,
) -> str:
    par_tok = (par or "xMidYMid").strip().split()[0]
    if par_tok.lower() == "none":
        sx = uw / vw
        sy = uh / vh
        ox = ux - vx * sx
        oy = uy - vy * sy
        return f"translate({ox:.4f},{oy:.4f}) scale({sx:.6f},{sy:.6f})"

    s = min(uw / vw, uh / vh)
    rem_w = uw - vw * s
    rem_h = uh - vh * s

    low = par_tok.lower()
    if low.startswith("xmin"):
        dx = 0.0
    elif low.startswith("xmax"):
        dx = rem_w
    else:
        dx = rem_w * 0.5

    if "ymin" in low:
        dy = 0.0
    elif "ymax" in low:
        dy = rem_h
    else:
        dy = rem_h * 0.5

    ox = ux + dx - vx * s
    oy = uy + dy - vy * s
    return f"translate({ox:.4f},{oy:.4f}) scale({s:.6f})"


def expand_element(elem: ET.Element, symbols: Dict[str, ET.Element], depth: int = 0) -> Optional[ET.Element]:
    if depth > 12:
        return None
    tag = local_tag(elem.tag)
    if tag in ("defs", "style", "title", "desc", "metadata", "text"):
        return None

    if tag == "use":
        href = elem.attrib.get(f"{{{XLINK_NS}}}href") or elem.attrib.get("href") or ""
        if not href.startswith("#"):
            return None
        sym_id = href[1:]
        sym = symbols.get(sym_id)
        if sym is None:
            return None

        ux = parse_float(elem.attrib.get("x"), 0.0)
        uy = parse_float(elem.attrib.get("y"), 0.0)
        uw = parse_float(elem.attrib.get("width"), 0.0)
        uh = parse_float(elem.attrib.get("height"), 0.0)

        vb = parse_viewbox(sym.attrib.get("viewBox"))
        par = sym.attrib.get("preserveAspectRatio", "xMidYMid")

        transforms: List[str] = []
        if elem.attrib.get("transform"):
            transforms.append(elem.attrib["transform"])

        if vb is not None and uw > 0.0 and uh > 0.0:
            transforms.append(compute_symbol_transform(vb[0], vb[1], vb[2], vb[3], ux, uy, uw, uh, par))
        elif ux != 0.0 or uy != 0.0:
            transforms.append(f"translate({ux:.4f},{uy:.4f})")

        g = ET.Element(f"{{{SVG_NS}}}g")
        if transforms:
            g.set("transform", " ".join(transforms))
        for attr in INHERITED_ATTRS:
            if attr in elem.attrib:
                g.set(attr, elem.attrib[attr])

        for child in sym:
            expanded = expand_element(child, symbols, depth + 1)
            if expanded is not None:
                g.append(expanded)
        return g

    # Clone element without id and recursively expand children
    out = ET.Element(f"{{{SVG_NS}}}{tag}")
    for k, v in elem.attrib.items():
        if k == "id" or k.startswith("{"):
            continue
        out.set(k, v)

    # For outer full-card background rect, make it full-bleed without dark hairline border
    if tag == "rect":
        rw = parse_float(out.attrib.get("width"), 0.0)
        rh = parse_float(out.attrib.get("height"), 0.0)
        if rw >= 235.0 and rh >= 330.0:
            out.set("x", "-120")
            out.set("y", "-168")
            out.set("width", "240")
            out.set("height", "336")
            out.attrib.pop("rx", None)
            out.attrib.pop("ry", None)
            out.attrib.pop("stroke", None)
            out.attrib.pop("stroke-width", None)

    for child in elem:
        expanded = expand_element(child, symbols, depth + 1)
        if expanded is not None:
            out.append(expanded)
    return out


def flatten_card_svg(svg_bytes: bytes, col: int, row: int) -> ET.Element:
    root = ET.fromstring(svg_bytes)
    vb = parse_viewbox(root.attrib.get("viewBox")) or (-120.0, -168.0, 240.0, 336.0)
    vx, vy, vw, vh = vb

    symbols: Dict[str, ET.Element] = {}
    for el in root.iter():
        if "id" in el.attrib and local_tag(el.tag) in ("symbol", "g", "path", "rect"):
            symbols[el.attrib["id"]] = el

    sx = CELL_W / vw
    sy = CELL_H / vh
    tx = col * CELL_W - vx * sx
    ty = row * CELL_H - vy * sy

    cell_g = ET.Element(f"{{{SVG_NS}}}g")
    cell_g.set("transform", f"translate({tx:.4f},{ty:.4f}) scale({sx:.6f},{sy:.6f})")

    for child in root:
        expanded = expand_element(child, symbols, 0)
        if expanded is not None:
            cell_g.append(expanded)

    return cell_g


def build_master_svg_from_zip(zip_path: Path) -> bytes:
    sheet = ET.Element(
        f"{{{SVG_NS}}}svg",
        {
            "version": "1.1",
            "width": f"{int(SHEET_W)}",
            "height": f"{int(SHEET_H)}",
            "viewBox": f"0 0 {int(SHEET_W)} {int(SHEET_H)}",
        },
    )

    with zipfile.ZipFile(zip_path, "r") as zf:
        by_stem: Dict[str, str] = {}
        for name in zf.namelist():
            if not name.lower().endswith(".svg"):
                continue
            stem = Path(name).stem.upper()
            by_stem[stem] = name

        missing: List[str] = []
        for idx, code in enumerate(CARD_CODES):
            col = idx % GRID_COLS
            row = idx // GRID_COLS
            member = by_stem.get(code)
            if member is None:
                missing.append(code)
                continue
            cell_g = flatten_card_svg(zf.read(member), col, row)
            sheet.append(cell_g)

        if missing:
            print(f"[warn] {zip_path.name}: missing cards: {', '.join(missing)}")

    return ET.tostring(sheet, encoding="utf-8", xml_declaration=True)


def write_eats_deck(
    out_eats: Path,
    deck_id: str,
    deck_name: str,
    author: str,
    description: str,
    fmt: str,
    payload_bytes: bytes,
) -> None:
    b64 = base64.b64encode(payload_bytes).decode("ascii")
    # Wrap base64 lines at 120 chars for readable Gists
    wrapped = "\n".join(b64[i : i + 120] for i in range(0, len(b64), 120))
    content = (
        f"# SolEngine Deck Package — {deck_name}\n"
        f"# Converted from me.uk/cards SVG deck into SolEngine {fmt.upper()} format.\n\n"
        f"deck_blob = \"\"\"\n{wrapped}\n\"\"\"\n\n"
        f"sol.define_deck({{\n"
        f"    id: \"{deck_id}\",\n"
        f"    name: \"{deck_name}\",\n"
        f"    author: \"{author}\",\n"
        f"    description: \"{description}\",\n"
        f"    format: \"{fmt}\",\n"
        f"    blob: deck_blob,\n"
        f"    version: 1\n"
        f"}})\n"
    )
    out_eats.write_text(content, encoding="utf-8")


def main() -> None:
    ap = argparse.ArgumentParser(description="Convert me.uk/cards SVG ZIP into SolEngine .eats deck.")
    ap.add_argument("zip_file", help="Path to me.uk SVG zip (e.g. me.uk-poker-qr.zip)")
    ap.add_argument("--id", required=True, help="Deck ID slug (e.g. meuk_poker)")
    ap.add_argument("--name", required=True, help="Display name (e.g. 'RevK Poker')")
    ap.add_argument("--author", default="Adrian Kennard (me.uk/cards, CC0)", help="Author attribution")
    ap.add_argument("--description", default="Vector playing card deck from me.uk/cards.", help="Deck description")
    ap.add_argument("--format", choices=["evecz", "svgz"], default="evecz", help="Embedded vector format (default: evecz)")
    ap.add_argument("--save-svg", help="Optional path to also save the flattened 9x6 master SVG")
    ap.add_argument("-o", "--output", required=True, help="Output .eats path")
    args = ap.parse_args()

    zip_path = Path(args.zip_file)
    master_svg = build_master_svg_from_zip(zip_path)
    if args.save_svg:
        Path(args.save_svg).write_bytes(master_svg)

    if args.format == "evecz":
        raw_evec = svg_to_evec.svg_to_evec_bytes(master_svg.decode("utf-8"))
        payload = zlib.compress(raw_evec, level=9)
        print(f"[{args.id}] Master SVG={len(master_svg):,} B -> EVEC={len(raw_evec):,} B -> EVECZ={len(payload):,} B")
    else:
        payload = zlib.compress(master_svg, level=9)
        print(f"[{args.id}] Master SVG={len(master_svg):,} B -> SVGZ={len(payload):,} B")

    out_path = Path(args.output)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    write_eats_deck(out_path, args.id, args.name, args.author, args.description, args.format, payload)
    print(f"[{args.id}] Wrote {out_path} ({out_path.stat().st_size:,} bytes)")


if __name__ == "__main__":
    main()

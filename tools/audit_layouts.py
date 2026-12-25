#!/usr/bin/env python3
"""
SolEngine Layout Audit & Stage-1 Triage Tool
=============================================
1. Inspects all active games in docs/games/catalog.json alongside their
   games/*.eats definitions (`layout` and `on_layout` hook).
2. `--populate`: populates `solengine.layout_status` cleanly for:
     - Games with `on_layout` or dedicated non-columnar native layouts -> "authentic"
     - Confirmed standard core families & SolEngine originals (Klondike, FreeCell,
       Spider, Golf, Pyramid, Black Hole, Grandfather's Clock, Memory, Infinite
       series, Peradventure, Scoundrel, 52 Pickup/Sort) -> "standard" or "authentic"
       (never auto-confirming games flagged by figurative/non-columnar cues)
     - Remaining unaudited active games -> "unverified"
3. `--triage`: runs Stage-1 triage over active games to surface candidates likely
   needing a custom `on_layout` (sorted by priority: known `layout_style` mismatch,
   high-signal figurative/geometric cues, and Wikipedia/PySolFC availability).

Usage:
    python tools/audit_layouts.py --summary
    python tools/audit_layouts.py --populate --apply
    python tools/audit_layouts.py --triage
"""
import argparse
import json
import pathlib
import re
from collections import Counter

ACTIVE_STATUSES = {"documented", "implemented", "solver-tuned"}
NON_COLUMN_STYLES = {"fans", "grid", "triangle", "radial", "figurative"}

# Native layouts in SolEngine C++ that already render a dedicated non-columnar geometry
NATIVE_AUTHENTIC_LAYOUTS = {
    "pyramid",
    "tripeaks",
    "clock",
    "grid",
    "memory",
    "mahjong",
    "accordion",
    "golf",
    "black_hole",
    "bowling",
    "fan",
    "flower_garden",
    "beleaguered_castle",
    "bakers_dozen",
    "canfield",
    "freecell",
    "spider",
    "klondike",
    "yukon",
    "forty_thieves",
    "custom",
}

# Families whose exact-layout derivatives use standard SolEngine layouts (when not flagged)
CONFIRMED_STANDARD_FAMILIES = {
    "Klondike",
    "FreeCell",
    "Spider",
    "Golf",
    "Pyramid",
    "Black Hole",
    "Memory",
    "Scoundrel",
}

# Specific game IDs / prefixes explicitly confirmed by the author
CONFIRMED_CUSTOM_IDS = {
    "grandfathers_clock",
    "peradventure",
    "scoundrel",
    "scoundrel_in_training",
    "fifty_two_pickup",
    "fifty_two_sort",
}

# High-signal figurative / non-columnar spatial keywords
FIGURATIVE_NAME_RE = re.compile(
    r"\b("
    r"wing|wings|cross|clock|wheel|star|fan|fans|arch|archway|pyramid|triangle|"
    r"circle|ring|diamond|castle|carpet|windmill|crescent|flower|bouquet|"
    r"braid|spiral|ladder|beehive|octogon|octagon|hexagon|clover|shamrock|"
    r"compass|maze|grid|square|quadrangle|fortress|citadel|turret|bridge|"
    r"rainbow|sun|moon|crown|harp|lyre|bowtie|hourglass|anchor|arrow|kite|"
    r"nest|web|spiderweb|wheelbarrow|carousel|merry|ferris|tower|monolith|"
    r"labyrinth|garden|courtyard|terrace|balcony|pavilion|pagoda|temple|"
    r"accordion|mahjong|bowling|golf|tripeaks|tri-peaks|tri_peaks"
    r")\b",
    re.IGNORECASE,
)

FIGURATIVE_DESC_RE = re.compile(
    r"\b("
    r"depicts|shaped like|in the shape of|arranged in a (circle|ring|cross|star|grid|square|triangle|arch|fan|crescent|wheel|diamond|pyramid)|"
    r"fanned|radial|clock face|wings|wing columns|trunk reserve|cross-shaped|"
    r"four corners|circular|semicircle|semi-circle|concentric|diagonal|"
    r"overlapping pyramid|overlapping rows|layered|brick wall|"
    r"3x3|4x4|5x5|4x3|3x4|4x5|5x4|6x6|8x8|grid of"
    r")\b",
    re.IGNORECASE,
)


def parse_eats_layouts(repo_root: pathlib.Path) -> dict[str, dict]:
    info: dict[str, dict] = {}
    game_def_re = re.compile(r"sol\.define_game\s*\(\s*\{(.*?)\n\}\s*\)", re.S)
    id_re = re.compile(r'\bid\s*:\s*"([^"]+)"')
    layout_re = re.compile(r'\blayout\s*:\s*"([^"]+)"')
    desc_re = re.compile(r'\bdescription\s*:\s*"([^"]*)"')
    on_layout_re = re.compile(r"\bon_layout\s*:")

    for p in sorted((repo_root / "games").glob("*.eats")):
        txt = p.read_text(encoding="utf-8", errors="ignore")
        for m in game_def_re.finditer(txt):
            body = m.group(1)
            im = id_re.search(body)
            if not im:
                continue
            gid = im.group(1)
            lm = layout_re.search(body)
            dm = desc_re.search(body)
            info[gid] = {
                "file": p.name,
                "layout": lm.group(1) if lm else None,
                "has_on_layout": bool(on_layout_re.search(body)),
                "description": dm.group(1) if dm else "",
            }
    return info


def detect_spatial_cues(g: dict, eats: dict, docs_root: pathlib.Path) -> list[str]:
    cues: list[str] = []
    gid = g["id"]
    name = g.get("name", "")
    aliases = " ".join(g.get("aliases", []))
    desc = eats.get("description", "")

    name_hits = sorted({m.group(1).lower() for m in FIGURATIVE_NAME_RE.finditer(f"{name} {aliases}")})
    if name_hits:
        cues.append(f"name:{','.join(name_hits)}")

    desc_hits = sorted({m.group(0).lower() for m in FIGURATIVE_DESC_RE.finditer(desc)})
    if desc_hits:
        cues.append(f"desc:{','.join(desc_hits)}")

    doc_rel = g.get("solengine", {}).get("doc")
    if doc_rel:
        doc_path = docs_root / doc_rel
        if doc_path.exists():
            dtxt = doc_path.read_text(encoding="utf-8", errors="ignore")
            doc_hits = sorted({m.group(0).lower() for m in FIGURATIVE_DESC_RE.finditer(dtxt)})
            if doc_hits:
                cues.append(f"doc:{','.join(doc_hits[:3])}")

    return cues


def is_core_confirmed(g: dict, eats: dict) -> tuple[bool, str]:
    """Return (confirmed, status) for games the user explicitly confirmed."""
    gid = g["id"]
    fam = g.get("family", "")
    elayout = eats.get("layout")
    has_on = eats.get("has_on_layout", False)

    # 1. Explicit custom on_layout already implemented in .eats
    if has_on:
        return True, "authentic"

    # 2. Explicit custom IDs / Infinite series
    if gid in CONFIRMED_CUSTOM_IDS or "infinite" in gid:
        if elayout and elayout != "columns":
            return True, "authentic"
        return True, "standard"

    # 3. Native non-columnar layouts that are inherently geometric
    if elayout in {"pyramid", "tripeaks", "clock", "radial_clock", "fan_grid", "scatter", "sandbox", "memory", "mahjong", "accordion", "golf", "black_hole", "bowling"}:
        return True, "authentic"

    # 4. Core confirmed families (exact-layout derivatives)
    if fam in CONFIRMED_STANDARD_FAMILIES:
        if elayout in {"grid", "fan"}:
            return True, "authentic"
        return True, "standard"

    return False, "unverified"


def main() -> int:
    parser = argparse.ArgumentParser(description="SolEngine Layout Audit & Triage")
    parser.add_argument("--catalog", default="docs/games/catalog.json")
    parser.add_argument("--summary", action="store_true")
    parser.add_argument("--populate", action="store_true", help="Compute layout_status updates")
    parser.add_argument("--confirm-standard", action="store_true", help="Phase B sweep: confirm remaining standard/native-grid families and flag figurative holdouts")
    parser.add_argument("--apply", action="store_true", help="Write changes to catalog.json (with --populate or --confirm-standard)")
    parser.add_argument("--triage", action="store_true", help="Print Stage-1 triage candidates")
    parser.add_argument("--limit", type=int, default=80, help="Max triage rows to display")
    args = parser.parse_args()

    catalog_path = pathlib.Path(args.catalog)
    docs_root = catalog_path.parent
    repo_root = docs_root.parent.parent

    catalog = json.loads(catalog_path.read_text(encoding="utf-8"))
    eats_info = parse_eats_layouts(repo_root)

    active = [
        g for g in catalog.get("games", [])
        if g.get("solengine", {}).get("status") in ACTIVE_STATUSES
    ]

    if args.summary:
        print(f"Active games: {len(active)}")
        print("on_layout count:", sum(1 for g in active if eats_info.get(g["id"], {}).get("has_on_layout")))
        print("eats layout breakdown:", Counter(eats_info.get(g["id"], {}).get("layout") for g in active))
        print("current layout_status:", Counter(g.get("solengine", {}).get("layout_status") for g in active))
        print("current layout_style:", Counter(g.get("layout_style") for g in active))

    if args.populate:
        proposed = Counter()
        flagged_in_core = []
        changed = 0
        for g in active:
            gid = g["id"]
            sol = g["solengine"]
            eats = eats_info.get(gid, {})
            existing = sol.get("layout_status")
            lstyle = g.get("layout_style")
            cues = detect_spatial_cues(g, eats, docs_root)

            # Respect already-authentic games, unless they fail the on_layout cross-check
            if existing == "authentic":
                if lstyle in NON_COLUMN_STYLES and eats.get("layout") == "columns" and not eats.get("has_on_layout"):
                    new_status = "needs_custom_layout"
                else:
                    new_status = "authentic"
            elif existing in {"standard", "needs_custom_layout"}:
                new_status = existing
            else:
                ok, st = is_core_confirmed(g, eats)
                # Guard: if in a confirmed family but uses plain columns with no on_layout AND has strong figurative cues, keep unverified for review
                if ok and st == "standard" and not eats.get("has_on_layout") and cues:
                    # Exclude family-name self-matches like "golf", "pyramid", "spider", "clock"
                    real_cues = [c for c in cues if not any(w in c for w in ("golf", "pyramid", "tripeaks", "tri-peaks", "tri_peaks", "accordion"))]
                    if real_cues and g.get("family") not in {"Memory", "Scoundrel"} and gid not in CONFIRMED_CUSTOM_IDS and "infinite" not in gid:
                        flagged_in_core.append((g["family"], gid, g["name"], real_cues))
                        new_status = "unverified"
                    else:
                        new_status = st
                else:
                    new_status = st

            proposed[new_status] += 1
            if sol.get("layout_status") != new_status:
                changed += 1
                if args.apply:
                    sol["layout_status"] = new_status

        print("\nProposed layout_status distribution:", dict(proposed.most_common()))
        print(f"Entries updated: {changed}")
        if flagged_in_core:
            print(f"\nHeld back from auto-confirm in core families ({len(flagged_in_core)}):")
            for fam, gid, name, rc in flagged_in_core:
                print(f"  [{fam}] {gid} ({name}) -> {'; '.join(rc)}")

        if args.apply:
            catalog_path.write_text(
                json.dumps(catalog, indent=2, ensure_ascii=False) + "\n",
                encoding="utf-8",
            )
            print(f"\nWrote updated {catalog_path}")
        else:
            print("\n(Dry run — pass --apply to write catalog.json)")

    if args.confirm_standard:
        needs_custom = {
            "s_patience": ("figurative", "Cards arranged in the shape of an S"),
            "la_croix_dhonneur": ("figurative", "French Cross of Honor 5-arm cross layout"),
        }
        authentic_styles = {
            "fort": "figurative",
            "streets_and_alleys": "figurative",
            "unusual": "fans",
            "little_windmill": "figurative",
        }
        counts = Counter()
        for g in active:
            gid = g["id"]
            sol = g["solengine"]
            eats = eats_info.get(gid, {})
            elayout = eats.get("layout") or "columns"
            has_on = bool(eats.get("has_on_layout"))

            if gid in needs_custom:
                g["layout_style"] = needs_custom[gid][0]
                sol["layout_status"] = "needs_custom_layout"
                sol["layout_note"] = needs_custom[gid][1]
            elif gid in authentic_styles:
                g["layout_style"] = authentic_styles[gid]
                sol["layout_status"] = "authentic"
            elif has_on:
                sol["layout_status"] = "authentic"
                if not g.get("layout_style"):
                    g["layout_style"] = "grid" if elayout == "grid" else "figurative"
            elif sol.get("layout_status") == "unverified":
                if elayout == "grid":
                    g["layout_style"] = g.get("layout_style") or "grid"
                    sol["layout_status"] = "authentic"
                elif elayout == "fan_grid":
                    g["layout_style"] = "fans"
                    sol["layout_status"] = "authentic"
                else:
                    g["layout_style"] = g.get("layout_style") or "columns"
                    sol["layout_status"] = "standard"
            counts[sol.get("layout_status")] += 1

        print("\nPhase B layout_status counts:", dict(counts.most_common()))
        if args.apply:
            catalog_path.write_text(
                json.dumps(catalog, indent=2, ensure_ascii=False) + "\n",
                encoding="utf-8",
            )
            print(f"Wrote updated {catalog_path}")

    if args.triage:
        candidates = []
        for g in active:
            gid = g["id"]
            sol = g["solengine"]
            eats = eats_info.get(gid, {})
            lstatus = sol.get("layout_status")
            lstyle = g.get("layout_style")
            if lstatus in {"authentic", "standard"}:
                continue
            if eats.get("has_on_layout"):
                continue

            cues = detect_spatial_cues(g, eats, docs_root)
            score = 0
            reasons = []

            if lstatus == "needs_custom_layout":
                score += 100
                reasons.append("marked:needs_custom_layout")
            if lstyle in NON_COLUMN_STYLES and eats.get("layout") == "columns":
                score += 50
                reasons.append(f"style_mismatch:{lstyle}")
            if cues:
                score += 10 * len(cues)
                reasons.extend(cues)

            if score > 0:
                refs = []
                if g.get("wikipedia_url"):
                    refs.append("wiki")
                if g.get("other_engines", {}).get("pysolfc"):
                    refs.append("pysol")
                candidates.append((score, g["family"], gid, g["name"], eats.get("file", ""), refs, reasons))

        candidates.sort(key=lambda x: (-x[0], x[1], x[2]))
        print(f"\n=== Stage-1 Layout Triage Candidates ({len(candidates)} total, showing top {args.limit}) ===")
        for score, fam, gid, name, efile, refs, reasons in candidates[: args.limit]:
            ref_s = ",".join(refs) if refs else "none"
            print(f"  [{score:3d}] [{fam}] {gid} ({name}) | {efile} | refs:{ref_s} | {' ; '.join(reasons)}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())

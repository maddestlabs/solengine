#!/usr/bin/env python3
"""
SolEngine Multi-Source Game Implementation Backlog Generator
============================================================
Aggregates verified, non-proprietary game candidates across multiple reference
sources (SolSuite non-originals + PySolFC rules & alternates + Politaire)
against docs/games/catalog.json, producing a unified implementation backlog at
docs/design/GAME_IMPLEMENTATION_BACKLOG.md.

- Permanently excludes all SolSuite-claimed originals (`original_solitaire.htm`).
- Flags/excludes PySolFC non-standard deck games (Mahjongg, Tarock, Hanafuda,
  Ganjifa, Hex A Deck, Matrix, Shisen-Sho, Ishido, Dashavatara, Mughal, etc.).
- Contains ONLY bare mechanical metadata and reference links (zero prose).

Usage:
    python tools/generate_backlog.py
"""
from __future__ import annotations

import html
import json
import pathlib
import re
from collections import defaultdict

ROOT = pathlib.Path(__file__).resolve().parent.parent
CATALOG_PATH = ROOT / "docs" / "games" / "catalog.json"
SOLSUITE_CACHE_PATH = ROOT / "tools" / "data" / "solsuite_audit_cache.json"
PYSOL_CACHE_PATH = ROOT / "tools" / "data" / "pysolfc_index.json"
POLITAIRE_CACHE_PATH = ROOT / "tools" / "data" / "politaire_index.json"
WIKI_CACHE_PATH = ROOT / "tools" / "data" / "wikipedia_patience_index.json"
GOODSOL_CACHE_PATH = ROOT / "tools" / "data" / "goodsol_index.json"
OUT_PATH = ROOT / "docs" / "design" / "GAME_IMPLEMENTATION_BACKLOG.md"

NON_STANDARD_RE = re.compile(
    r"\b("
    r"mahjongg|mahjong|shisen|tarock|tarot|hanafuda|koikoi|koi koi|oicho|"
    r"ganjifa|dashavatara|mughal|hex a deck|hexadeck|matrix|ishido|pegged|"
    r"peg solitaire|memory|lights out|puzzle|hawaiian|pagat|skats|trumps|"
    r"chess|domino|dice"
    r")\b",
    re.IGNORECASE,
)


def norm(s: str) -> str:
    s = html.unescape(s or "")
    s = re.sub(r"['’`]", "", s)
    return re.sub(r"[^a-z0-9]+", " ", s.lower()).strip()


def norm_variants(s: str) -> list[str]:
    base = norm(s)
    out = [base] if base else []
    stripped = re.sub(r"\s+(solitaire|patience)$", "", base).strip()
    if stripped and stripped != base:
        out.append(stripped)
    return out


def normalize_family(raw: str) -> str:
    if not raw:
        return "Other / Unclassified"
    low = raw.lower().strip()
    if "forty thieves" in low:
        return "Forty Thieves"
    if "klondike" in low:
        return "Klondike"
    if "spider" in low:
        return "Spider"
    if "canfield" in low:
        return "Canfield"
    if "fan" in low:
        return "Fan"
    if "beleaguered" in low:
        return "Beleaguered Castle"
    if "queen of italy" in low:
        return "Queen of Italy"
    if "yukon" in low:
        return "Yukon"
    if "sir tommy" in low:
        return "Sir Tommy"
    if "sly fox" in low:
        return "Sly Fox"
    if "baker" in low:
        return "Baker's Dozen"
    if "adding" in low or "pairing" in low or "mathematical" in low:
        return "Adding / Pairing / Mathematical"
    if "row" in low:
        return "Row / Accordion"
    if "puzzle" in low or "memory" in low or "non-builder" in low:
        return "Puzzle / Memory / Non-Builders"
    if "simple" in low:
        return "Simple"
    if "three-deck" in low:
        return "Three-Deck"
    if "two-deck" in low:
        return "Two-Deck"
    if "one-deck" in low:
        return "One-Deck"
    return raw.strip()


def fmt_zones(spec: dict) -> str:
    zones = spec.get("zones") or {}
    parts = []
    for k in ("foundations", "tableau", "reserve", "cells", "free cells", "stock", "waste"):
        if k in zones:
            z = zones[k]
            bits = []
            if "count" in z:
                bits.append(f"{z['count']}")
            if "cards_each" in z:
                bits.append(f"x{z['cards_each']}")
            if "direction" in z:
                bits.append(z["direction"])
            if "match" in z:
                bits.append(z["match"])
            if "empty_fill" in z:
                bits.append(f"empty:{z['empty_fill']}")
            if "deal" in z:
                bits.append(z["deal"])
            parts.append(f"{k[0].upper()}:{' '.join(bits)}" if bits else k)
    return " · ".join(parts) if parts else "—"


def lookup_source(name: str, index_by_norm: dict[str, dict[str, str]]) -> dict[str, str] | None:
    for nv in norm_variants(name):
        if nv in index_by_norm:
            return index_by_norm[nv]
    for paren in re.findall(r"\(([^)]+)\)", name):
        for nv in norm_variants(paren):
            if nv in index_by_norm:
                return index_by_norm[nv]
    return None


def main() -> int:
    catalog = json.loads(CATALOG_PATH.read_text(encoding="utf-8"))
    ss_cache = json.loads(SOLSUITE_CACHE_PATH.read_text(encoding="utf-8")) if SOLSUITE_CACHE_PATH.exists() else {"games": {}}
    ps_cache = json.loads(PYSOL_CACHE_PATH.read_text(encoding="utf-8")) if PYSOL_CACHE_PATH.exists() else {"games": [], "alternates": []}
    po_cache = json.loads(POLITAIRE_CACHE_PATH.read_text(encoding="utf-8")) if POLITAIRE_CACHE_PATH.exists() else {"games": []}
    wk_cache = json.loads(WIKI_CACHE_PATH.read_text(encoding="utf-8")) if WIKI_CACHE_PATH.exists() else {"games": []}
    gs_cache = json.loads(GOODSOL_CACHE_PATH.read_text(encoding="utf-8")) if GOODSOL_CACHE_PATH.exists() else {"games": []}

    active_games = [g for g in catalog.get("games", []) if (g.get("solengine") or {}).get("status") != "superseded"]

    linked_ss_urls: set[str] = set()
    linked_ps_urls: set[str] = set()
    linked_po_urls: set[str] = set()
    implemented_norms: set[str] = set()
    for g in active_games:
        for lbl in [g.get("name", "")] + list(g.get("aliases") or []):
            for nv in norm_variants(lbl):
                implemented_norms.add(nv)
        oe = g.get("other_engines") or {}
        if isinstance(oe.get("solsuite"), dict) and oe["solsuite"].get("url"):
            linked_ss_urls.add(oe["solsuite"]["url"])
        if isinstance(oe.get("pysolfc"), dict) and oe["pysolfc"].get("url"):
            linked_ps_urls.add(oe["pysolfc"]["url"])
        if isinstance(oe.get("politaire"), dict) and oe["politaire"].get("url"):
            linked_po_urls.add(oe["politaire"]["url"])

    pysol_by_norm: dict[str, dict[str, str]] = {}
    for rec in ps_cache.get("games", []):
        for nv in norm_variants(rec["name"]):
            pysol_by_norm.setdefault(nv, rec)
    for rec in ps_cache.get("alternates", []):
        for nv in norm_variants(rec["name"]):
            pysol_by_norm.setdefault(nv, rec)

    politaire_by_norm: dict[str, dict[str, str]] = {}
    for rec in po_cache.get("games", []):
        for nv in norm_variants(rec["name"]):
            politaire_by_norm.setdefault(nv, rec)

    wiki_by_norm: dict[str, dict[str, str]] = {}
    for rec in wk_cache.get("games", []):
        for nv in norm_variants(rec["name"]):
            wiki_by_norm.setdefault(nv, rec)

    goodsol_by_norm: dict[str, dict[str, str]] = {}
    for rec in gs_cache.get("games", []):
        for nv in norm_variants(rec["name"]):
            goodsol_by_norm.setdefault(nv, rec)

    ss_originals_count = sum(1 for r in ss_cache.get("games", {}).values() if r.get("is_original") is True)
    ss_backlog: list[dict] = []
    for r in ss_cache.get("games", {}).values():
        if r.get("is_original") is not False:
            continue
        if r["url"] in linked_ss_urls:
            continue
        if any(nv in implemented_norms for nv in norm_variants(r["name"])):
            continue
        ps_match = lookup_source(r["name"], pysol_by_norm)
        po_match = lookup_source(r["name"], politaire_by_norm)
        wk_match = lookup_source(r["name"], wiki_by_norm)
        gs_match = lookup_source(r["name"], goodsol_by_norm)
        corroborations = (
            1
            + (1 if ps_match else 0)
            + (1 if po_match else 0)
            + (1 if wk_match else 0)
            + (1 if gs_match else 0)
        )
        ss_backlog.append({
            "name": r["name"],
            "family": normalize_family((r.get("spec") or {}).get("family_type", "")),
            "decks": (r.get("spec") or {}).get("decks", "?"),
            "redeals": (r.get("spec") or {}).get("redeals", "?"),
            "zones": fmt_zones(r.get("spec") or {}),
            "solsuite_url": r["url"],
            "pysol_url": ps_match["url"] if ps_match else None,
            "pysol_name": ps_match["name"] if ps_match else None,
            "politaire_url": po_match["url"] if po_match else None,
            "politaire_name": po_match["name"] if po_match else None,
            "wiki_url": wk_match["url"] if wk_match else None,
            "goodsol_name": gs_match["name"] if gs_match else None,
            "goodsol_url": gs_match.get("url") if gs_match else None,
            "source_count": corroborations,
        })

    high_corr = [e for e in ss_backlog if e["source_count"] >= 3]
    double = [e for e in ss_backlog if e["source_count"] == 2]
    single = [e for e in ss_backlog if e["source_count"] == 1]

    # Also find Politaire ∩ PySolFC games not in SolEngine and not in SolSuite backlog
    seen_ps_urls = linked_ps_urls | {e["pysol_url"] for e in ss_backlog if e["pysol_url"]}
    seen_po_urls = linked_po_urls | {e["politaire_url"] for e in ss_backlog if e["politaire_url"]}
    po_ps_overlap: list[dict] = []
    for rec in po_cache.get("games", []):
        if rec["url"] in seen_po_urls:
            continue
        if any(nv in implemented_norms for nv in norm_variants(rec["name"])):
            continue
        ps_match = lookup_source(rec["name"], pysol_by_norm)
        if ps_match and ps_match["url"] not in seen_ps_urls:
            clean_name = re.sub(r"\s+Solitaire$", "", rec["name"]).strip() or rec["name"]
            gs_match = lookup_source(clean_name, goodsol_by_norm) or lookup_source(ps_match["name"], goodsol_by_norm)
            po_ps_overlap.append({
                "name": clean_name,
                "politaire_url": rec["url"],
                "pysol_url": ps_match["url"],
                "goodsol_name": gs_match["name"] if gs_match else None,
                "goodsol_url": gs_match.get("url") if gs_match else None,
            })
            seen_ps_urls.add(ps_match["url"])
            seen_po_urls.add(rec["url"])

    # Also find Goodsol ∩ PySolFC standard games not already in SolEngine / SolSuite / Tier 1C
    gs_ps_overlap: list[dict] = []
    pysol_nonstd_excluded = 0
    pysol_only_standard = 0
    for rec in ps_cache.get("games", []):
        if rec["url"] in seen_ps_urls or any(nv in implemented_norms for nv in norm_variants(rec["name"])):
            continue
        if NON_STANDARD_RE.search(rec["name"]) or NON_STANDARD_RE.search(rec["url"]):
            pysol_nonstd_excluded += 1
            continue
        gs_match = lookup_source(rec["name"], goodsol_by_norm)
        if gs_match:
            gs_ps_overlap.append({
                "name": rec["name"],
                "pysol_url": rec["url"],
                "goodsol_name": gs_match["name"],
                "goodsol_url": gs_match.get("url"),
            })
            seen_ps_urls.add(rec["url"])
        else:
            pysol_only_standard += 1

    grouped = defaultdict(list)
    for e in ss_backlog:
        grouped[e["family"]].append(e)

    # Collect solver / seed refinement queue from catalog.json
    seed_verified_count = sum(1 for g in active_games if g.get("solengine", {}).get("seed_status") == "verified")
    seed_na_count = sum(1 for g in active_games if g.get("solengine", {}).get("seed_status") == "not_applicable")
    seed_needs_refinement = [
        g for g in active_games
        if g.get("solengine", {}).get("seed_status") in ("placeholder", "unverified")
        or g.get("solengine", {}).get("seed_notes")
    ]

    lines: list[str] = [
        "# SolEngine Multi-Source Game Implementation Backlog",
        "",
        "> Auto-generated via `python tools/generate_backlog.py` from `docs/games/catalog.json`, `tools/data/solsuite_audit_cache.json`, `tools/data/pysolfc_index.json`, `tools/data/politaire_index.json`, and `tools/data/goodsol_index.json`.",
        "> **Ethics & Clean-Room Policy:**",
        f"> - All **{ss_originals_count} SolSuite-claimed originals** (`original_solitaire.htm`) are permanently excluded.",
        "> - Contains only bare mechanical metadata and reference links (never copies copyrighted or GPLv3 prose).",
        "> - Always cross-check primary/scholarly sources (Parlett, Morehead & Mott-Smith, Lady Cadogan, Dick, Politaire, Wikipedia) and credit true inventors in `docs/games/inventors.json`.",
        "",
        "## Cross-Source Coverage Summary",
        "",
        "| Source / Bucket | Count | Notes |",
        "| :--- | :---: | :--- |",
        f"| **SolEngine Active Library** | {len(active_games)} | Canonical implemented games in `catalog.json` |",
        f"| **Solver Seeds: Verified** | {seed_verified_count} | Replay-verified solvable seeds via `solcli.exe` |",
        f"| **Solver Seeds: Not Applicable** | {seed_na_count} | Pure-luck / zero-branching / non-solver games (`supports_solver: false`) |",
        f"| **Solver Seeds: Needs Refinement** | {len(seed_needs_refinement)} | Games with `placeholder` / `unverified` seeds or `seed_notes` logged in `catalog.json` |",
        f"| **Linked to SolSuite** | {len(linked_ss_urls)} | Verified `other_engines.solsuite` links |",
        f"| **Linked to PySolFC** | {len(linked_ps_urls)} | Verified `other_engines.pysolfc` links |",
        f"| **Linked to Politaire** | {len(linked_po_urls)} | Verified `other_engines.politaire` links |",
        f"| **SolSuite Originals (Excluded)** | {ss_originals_count} | Permanently blocklisted (`original_solitaire.htm`) |",
        f"| **Tier 1A: 3–5 Sources Corroborated** | {len(high_corr)} | Present in SolSuite (non-orig) + ≥2 of PySolFC / Politaire / Wikipedia / Goodsol |",
        f"| **Tier 1B: 2 Sources Corroborated (SolSuite + 1)** | {len(double)} | Present in SolSuite (non-orig) + 1 of PySolFC / Politaire / Wikipedia / Goodsol |",
        f"| **Tier 1C: Politaire + PySolFC Classics** | {len(po_ps_overlap)} | Present in **both** Politaire and PySolFC ({sum(1 for e in po_ps_overlap if e['goodsol_name'])} also in Goodsol!) |",
        f"| **Tier 1D: Goodsol + PySolFC Classics** | {len(gs_ps_overlap)} | Present in **both** Goodsol and PySolFC (not on SolSuite or Politaire) |",
        f"| **Tier 2: SolSuite-Only (Uncorroborated)** | {len(single)} | Not in PySolFC, Politaire, Wikipedia, or Goodsol — treat with caution |",
        f"| **PySolFC Non-Standard Excluded (name filter)** | {pysol_nonstd_excluded} | Mahjongg, Tarock, Hanafuda, Ganjifa, Hex A Deck, Matrix, etc. |",
        f"| **PySolFC-Only Standard Candidates** | {pysol_only_standard} | Unvetted PySolFC titles (verify `French type` before implementing) |",
    ]

    if seed_needs_refinement:
        lines.extend([
            "",
            "---",
            "",
            f"## Solver & Seed Refinement Queue ({len(seed_needs_refinement)})",
            "",
            "Active games in `docs/games/catalog.json` with `placeholder` / `unverified` seeds or logged `solengine.seed_notes` requiring solver refinement:",
            "",
            "| Game | ID | Family | Decks | Seed Status | Eatscript | Solver / Seed Notes |",
            "| :--- | :--- | :--- | :---: | :--- | :--- | :--- |",
        ])
        for g in sorted(seed_needs_refinement, key=lambda x: (x.get("family", ""), x.get("name", "").lower())):
            sol = g.get("solengine", {})
            notes = sol.get("seed_notes") or "Awaiting `solcli` seed verification."
            eat = sol.get("eatscript") or "—"
            lines.append(
                f"| **{g['name']}** | `{g['id']}` | {g.get('family', '—')} | {g.get('decks', '—')} | `{sol.get('seed_status', 'unknown')}` | `{eat}` | {notes} |"
            )

    lines.extend([
        "",
        "---",
        "",
        f"## Tier 1A: 3–4 Source Corroborated Classics ({len(high_corr)})",
        "",
        "Verified across **3 or 4** independent sources (SolSuite non-original + PySolFC / Politaire / Wikipedia). Highest-priority classic candidates:",
        "",
        "| Game | Family | Decks | Redeals | Sources | Bare Mechanical Summary |",
        "| :--- | :--- | :---: | :---: | :--- | :--- |",
    ])

    for e in sorted(high_corr, key=lambda x: (-x["source_count"], x["family"], x["name"].lower())):
        src_parts = [f"[SolSuite]({e['solsuite_url']})"]
        if e["pysol_url"]:
            src_parts.append(f"[PySolFC]({e['pysol_url']})")
        if e["politaire_url"]:
            src_parts.append(f"[Politaire]({e['politaire_url']})")
        if e["wiki_url"]:
            src_parts.append(f"[Wiki]({e['wiki_url']})")
        if e["goodsol_name"]:
            src_parts.append(f"[Goodsol]({e['goodsol_url']})" if e["goodsol_url"] else "Goodsol")
        sources = " · ".join(src_parts)
        lines.append(f"| **{e['name']}** | {e['family']} | {e['decks']} | {e['redeals']} | {sources} | {e['zones']} |")

    if double:
        lines.extend([
            "",
            "---",
            "",
            f"## Tier 1B: 2-Source Corroborated (SolSuite + 1) ({len(double)})",
            "",
            "Present in SolSuite (non-original) plus 1 independent source (Goodsol / PySolFC / Politaire / Wikipedia):",
            "",
            "| Game | Family | Decks | Redeals | Sources | Bare Mechanical Summary |",
            "| :--- | :--- | :---: | :---: | :--- | :--- |",
        ])
        for e in sorted(double, key=lambda x: (x["family"], x["name"].lower())):
            src_parts = [f"[SolSuite]({e['solsuite_url']})"]
            if e["pysol_url"]:
                src_parts.append(f"[PySolFC]({e['pysol_url']})")
            if e["politaire_url"]:
                src_parts.append(f"[Politaire]({e['politaire_url']})")
            if e["wiki_url"]:
                src_parts.append(f"[Wiki]({e['wiki_url']})")
            if e["goodsol_name"]:
                src_parts.append(f"[Goodsol]({e['goodsol_url']})" if e["goodsol_url"] else "Goodsol")
            lines.append(f"| **{e['name']}** | {e['family']} | {e['decks']} | {e['redeals']} | {' · '.join(src_parts)} | {e['zones']} |")

    if po_ps_overlap:
        lines.extend([
            "",
            "---",
            "",
            f"## Tier 1C: Politaire + PySolFC Classics ({len(po_ps_overlap)})",
            "",
            "Corroborated by **both** Politaire and PySolFC (absent from SolSuite's non-original list), annotated with Goodsol PGS overlap:",
            "",
            "| Game | Politaire | PySolFC | Goodsol |",
            "| :--- | :---: | :---: | :---: |",
        ])
        for e in sorted(po_ps_overlap, key=lambda x: (0 if x["goodsol_name"] else 1, x["name"].lower())):
            gs_cell = f"[Rules]({e['goodsol_url']})" if e["goodsol_url"] else ("Listed" if e["goodsol_name"] else "—")
            lines.append(f"| **{e['name']}** | [Rules]({e['politaire_url']}) | [Rules]({e['pysol_url']}) | {gs_cell} |")

    if gs_ps_overlap:
        lines.extend([
            "",
            "---",
            "",
            f"## Tier 1D: Goodsol + PySolFC Classics ({len(gs_ps_overlap)})",
            "",
            "Corroborated by **both** Goodsol Pretty Good Solitaire and PySolFC (absent from SolSuite and Politaire):",
            "",
            "| Game | PySolFC | Goodsol |",
            "| :--- | :---: | :---: |",
        ])
        for e in sorted(gs_ps_overlap, key=lambda x: x["name"].lower()):
            gs_cell = f"[Rules]({e['goodsol_url']})" if e["goodsol_url"] else "Listed"
            lines.append(f"| **{e['name']}** | [Rules]({e['pysol_url']}) | {gs_cell} |")

    lines.extend([
        "",
        "---",
        "",
        f"## Full Vetted SolSuite Non-Original Backlog by Family ({len(ss_backlog)} Games)",
        "",
        "| Family Bucket | Total | 3/3 Sources | 2/3 Sources |",
        "| :--- | :---: | :---: | :---: |",
    ])
    for fam, items in sorted(grouped.items(), key=lambda kv: (-len(kv[1]), kv[0])):
        c3 = sum(1 for x in items if x["source_count"] == 3)
        c2 = sum(1 for x in items if x["source_count"] == 2)
        lines.append(f"| **{fam}** | {len(items)} | {c3} | {c2} |")

    lines.append("")

    for fam, items in sorted(grouped.items(), key=lambda kv: (-len(kv[1]), kv[0])):
        lines.append(f"### {fam} ({len(items)})")
        lines.append("")
        lines.append("| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |")
        lines.append("| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |")
        for e in sorted(items, key=lambda x: (-x["source_count"], x["name"].lower())):
            ps_cell = f"[Rules]({e['pysol_url']})" if e["pysol_url"] else "—"
            po_cell = f"[Rules]({e['politaire_url']})" if e["politaire_url"] else "—"
            wk_cell = f"[Wiki]({e['wiki_url']})" if e["wiki_url"] else "—"
            gs_cell = f"[Rules]({e['goodsol_url']})" if e["goodsol_url"] else ("Listed" if e["goodsol_name"] else "—")
            lines.append(
                f"| {e['name']} | {e['decks']} | {e['redeals']} | [Rules]({e['solsuite_url']}) | {ps_cell} | {po_cell} | {wk_cell} | {gs_cell} | {e['zones']} |"
            )
        lines.append("")

    OUT_PATH.write_text("\n".join(lines), encoding="utf-8")
    print(
        f"[generate_backlog] Wrote {OUT_PATH.relative_to(ROOT)} "
        f"(3+src={len(high_corr)}, 2src={len(double)}, Politaire+PySolFC={len(po_ps_overlap)}, "
        f"Goodsol+PySolFC={len(gs_ps_overlap)}, SolSuite-only={len(single)})."
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

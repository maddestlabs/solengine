#!/usr/bin/env python3
"""
SolSuite Index Matcher & Original-Badge Filter
==============================================
Clean-room catalog utility that:
  1. Fetches ONLY the public A-Z game title index (features/solitaires.htm)
     and matches titles against docs/games/catalog.json (name + aliases).
  2. Optionally writes verified `other_engines.solsuite` links into catalog.json
     for unambiguous exact matches (--apply-links).
  3. Incrementally & politely checks individual game pages ONLY for the
     `original_solitaire.htm` badge (--check-originals) with caching and rate
     limiting, so SolSuite-claimed originals are permanently blocklisted.

Never stores or copies rulebook prose.

Usage:
    python tools/audit_solsuite.py                              # Step A: index match + gap summary
    python tools/audit_solsuite.py --apply-links                # Write verified solsuite URLs to catalog.json
    python tools/audit_solsuite.py --check-originals --limit 30 # Step B: politely check 30 uncached pages
    python tools/audit_solsuite.py --check-originals --letter A # Step B: check all 'A' games
"""
from __future__ import annotations

import argparse
import html
import json
import pathlib
import re
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
from collections import defaultdict

ROOT = pathlib.Path(__file__).resolve().parent.parent
CATALOG_PATH = ROOT / "docs" / "games" / "catalog.json"
CACHE_PATH = ROOT / "tools" / "data" / "solsuite_audit_cache.json"

INDEX_URL = "https://www.solsuite.com/features/solitaires.htm"
BASE_URL = "https://www.solsuite.com/features/"
USER_AGENT = "SolEngine-CatalogAudit/1.0 (https://solitaireengine.org/; index check)"

LINK_RE = re.compile(
    r'<a[^>]+href=["\']([^"\']*games/[^"\']+\.htm)["\'][^>]*>(.*?)</a>',
    re.IGNORECASE | re.DOTALL,
)
TAG_RE = re.compile(r"<[^>]+>")


def norm(s: str) -> str:
    s = html.unescape(s or "")
    s = re.sub(r"['’`]", "", s)
    s = re.sub(r"[^a-z0-9]+", " ", s.lower()).strip()
    return s


def fetch_index() -> list[dict[str, str]]:
    req = urllib.request.Request(INDEX_URL, headers={"User-Agent": USER_AGENT})
    raw = urllib.request.urlopen(req, timeout=20).read().decode("utf-8", errors="replace")
    seen: set[str] = set()
    entries: list[dict[str, str]] = []
    for href, inner in LINK_RE.findall(raw):
        title = html.unescape(re.sub(r"\s+", " ", TAG_RE.sub("", inner)).strip())
        full_url = urllib.parse.urljoin(BASE_URL, href.strip())
        if not title or full_url in seen or full_url.endswith("original_solitaire.htm"):
            continue
        seen.add(full_url)
        entries.append({"name": title, "url": full_url})
    return entries


def load_cache() -> dict:
    if CACHE_PATH.exists():
        return json.loads(CACHE_PATH.read_text(encoding="utf-8"))
    return {"index_fetched_at": None, "games": {}}


def save_cache(cache: dict) -> None:
    CACHE_PATH.parent.mkdir(parents=True, exist_ok=True)
    CACHE_PATH.write_text(json.dumps(cache, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


def build_catalog_lookup(catalog: dict) -> tuple[dict[str, list[str]], dict[str, dict]]:
    by_norm: dict[str, list[str]] = defaultdict(list)
    by_id: dict[str, dict] = {}
    for g in catalog.get("games", []):
        if (g.get("solengine") or {}).get("status") == "superseded":
            continue
        gid = g["id"]
        by_id[gid] = g
        labels = [g.get("name", "")] + list(g.get("aliases") or [])
        for lbl in labels:
            n = norm(lbl)
            if n and gid not in by_norm[n]:
                by_norm[n].append(gid)
    return by_norm, by_id


def extract_bare_spec(raw_html: str) -> dict:
    """Extract only structured mechanical facts (decks, type, redeals, zone counts, build flags, similar games).
    Never stores raw rulebook prose."""
    text = html.unescape(re.sub(r"<[^>]+>", "\n", raw_html))
    lines = [re.sub(r"\s+", " ", ln).strip() for ln in text.splitlines() if ln.strip()]
    joined = "\n".join(lines)

    spec: dict = {}

    # 1. Game info line: "<Type> type; <N> deck(s) (<C> cards); <redeal>"
    m_info = re.search(r"Game info:\s*\n(.+?)(?:\nGame time|\nDifficulty|\nObject)", joined, re.I | re.S)
    if m_info:
        info_flat = re.sub(r"\s+", " ", m_info.group(1)).strip()
        m_type = re.search(r"^([^;]+?)\s+type\b", info_flat, re.I)
        if m_type:
            spec["family_type"] = m_type.group(1).strip()
        m_decks = re.search(r"(\d+)\s+decks?\b", info_flat, re.I)
        if m_decks:
            spec["decks"] = int(m_decks.group(1))
        m_redeal = re.search(r";\s*([^;]*redeal[^;]*)", info_flat, re.I)
        if m_redeal:
            rtxt = m_redeal.group(1).strip().lower()
            if "no redeal" in rtxt:
                spec["redeals"] = 0
            elif "unlimited" in rtxt:
                spec["redeals"] = "unlimited"
            else:
                m_num = re.search(r"(\d+|one|two|three|four)", rtxt)
                word_map = {"one": 1, "two": 2, "three": 3, "four": 4}
                if m_num:
                    tok = m_num.group(1)
                    spec["redeals"] = int(tok) if tok.isdigit() else word_map.get(tok, rtxt)
                else:
                    spec["redeals"] = rtxt

    # 2. Chance of winning %
    m_win = re.search(r"Chance of winning\s*:?\s*\n?:?\s*([^\n]+)", joined, re.I)
    if m_win:
        m_pct = re.search(r"(\d+)\s*%", m_win.group(1))
        if m_pct:
            spec["win_rate_pct"] = int(m_pct.group(1))

    # 3. Parse zone sections between "Solitaire Rules" and "Similar games" / "Game Rules Index"
    m_rules = re.search(
        r"Solitaire Rules\s*\n(.*?)(?:\nSimilar games|\nGame Rules Index|\nPrevious solitaire)",
        joined,
        re.I | re.S,
    )
    if m_rules:
        zone_headers = {
            "foundations", "foundation", "tableau", "stock", "waste",
            "reserve", "reserves", "cells", "free cells", "freecells",
            "pyramid", "fan", "fans", "discard", "talon", "stock and waste",
        }
        sections: dict[str, list[str]] = {}
        cur_zone: str | None = None
        for ln in m_rules.group(1).splitlines():
            low = ln.lower().strip(":")
            if low in zone_headers:
                cur_zone = low.rstrip("s") if low in ("foundation", "reserves", "freecells", "fans") else low
                sections.setdefault(cur_zone, [])
            elif cur_zone:
                sections[cur_zone].append(ln)

        zones_summary: dict[str, dict] = {}
        for zname, zlines in sections.items():
            ztext = " ".join(zlines)
            zlow = ztext.lower()
            zinfo: dict = {}

            # Counts & deal counts from parenthetical headers like "(10 columns of 4 cards each)" or "(4 piles...)"
            m_cnt = re.search(r"\b(\d+|one|two|three|four|six|eight|ten|twelve)\s+(?:piles?|columns?|piles|stacks?|cells?|fans?|rows?)\b", zlow)
            if m_cnt:
                wmap = {"one": 1, "two": 2, "three": 3, "four": 4, "six": 6, "eight": 8, "ten": 10, "twelve": 12}
                tok = m_cnt.group(1)
                zinfo["count"] = int(tok) if tok.isdigit() else wmap.get(tok, tok)
            m_each = re.search(r"of\s+(\d+)\s+cards?\s+each", zlow)
            if m_each:
                zinfo["cards_each"] = int(m_each.group(1))

            # Build direction & suit rule
            dirs = []
            if "build up or down" in zlow or "up or down" in zlow:
                dirs.append("up_or_down")
            else:
                if "build up" in zlow:
                    dirs.append("up")
                if "build down" in zlow:
                    dirs.append("down")
            if dirs:
                zinfo["direction"] = "+".join(dirs)

            if "alternating color" in zlow or "alternate color" in zlow:
                zinfo["match"] = "alt_color"
            elif "same color" in zlow:
                zinfo["match"] = "same_color"
            elif "in suit" in zlow or "by suit" in zlow or "same suit" in zlow:
                zinfo["match"] = "suit"
            elif "regardless of suit" in zlow or "any suit" in zlow:
                zinfo["match"] = "any_suit"
            elif "except the same suit" in zlow or "other than" in zlow:
                zinfo["match"] = "other_suit"

            # Wrapping
            if "wrapping" in zlow or "wrap" in zlow or "king on an ace" in zlow or "ace on a king" in zlow:
                zinfo["wrap"] = True

            # Group movement
            if "group of cards" in zlow or "sequences can be moved" in zlow or "moved as a unit" in zlow:
                zinfo["group_move"] = True
            elif "one card at a time" in zlow or "only the top card" in zlow:
                zinfo["single_card_only"] = True

            # Empty space fill
            if "spaces may be filled with any" in zlow or "empty" in zlow and "any card" in zlow:
                zinfo["empty_fill"] = "any"
            elif "only kings" in zlow or "filled with a king" in zlow or "filled only by a king" in zlow:
                zinfo["empty_fill"] = "king_only"
            elif "automatically filled" in zlow or "auto-filled" in zlow:
                zinfo["empty_fill"] = "auto"
            elif "cannot be filled" in zlow or "not be filled" in zlow or "no card may be placed" in zlow:
                zinfo["empty_fill"] = "none"

            # Stock deal count
            if zname == "stock":
                if "three cards at a time" in zlow or "3 cards at a time" in zlow:
                    zinfo["deal"] = "3_to_waste"
                elif "one card at a time" in zlow or "1 card at a time" in zlow:
                    zinfo["deal"] = "1_to_waste"
                elif "row of" in zlow or "each tableau" in zlow or "one card to each" in zlow:
                    zinfo["deal"] = "to_tableau"

            if zinfo:
                zones_summary[zname] = zinfo

        if zones_summary:
            spec["zones"] = zones_summary

    # 4. Similar games list
    m_sim = re.search(r"Similar games\s*\n(.*?)(?:\nGame Rules Index|\nPrevious solitaire)", joined, re.I | re.S)
    if m_sim:
        sims = [ln for ln in m_sim.group(1).splitlines() if ln and ln != "|"]
        if sims:
            spec["similar_games"] = sims

    return spec


def check_page_is_original(url: str) -> tuple[bool | None, dict | None, str]:
    """Fetch a single SolSuite game page to detect original_solitaire.htm and extract bare mechanical spec if non-original."""
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    try:
        with urllib.request.urlopen(req, timeout=15) as resp:
            raw = resp.read().decode("utf-8", errors="replace")
            is_orig = "original_solitaire.htm" in raw.lower()
            spec = None if is_orig else extract_bare_spec(raw)
            return is_orig, spec, f"HTTP {resp.status}"
    except urllib.error.HTTPError as e:
        return None, None, f"HTTP {e.code}"
    except Exception as e:
        return None, None, str(e)


def main() -> int:
    parser = argparse.ArgumentParser(description="Match SolSuite index against catalog.json and filter originals.")
    parser.add_argument("--offline", action="store_true", help="Use cached index instead of fetching solitaires.htm")
    parser.add_argument("--apply-links", action="store_true", help="Write verified unambiguous solsuite URLs to catalog.json")
    parser.add_argument("--check-originals", action="store_true", help="Politely check uncached game pages for original_solitaire.htm + bare spec")
    parser.add_argument("--backfill-specs", action="store_true", help="Also populate bare specs for already-checked non-original games missing `spec`")
    parser.add_argument("--letter", help="Restrict --check-originals to titles starting with this letter (e.g. A)")
    parser.add_argument("--only-unmatched", action="store_true", help="With --check-originals, only check games not yet in SolEngine")
    parser.add_argument("--limit", type=int, default=25, help="Max pages to fetch in one --check-originals run (default: 25)")
    parser.add_argument("--delay", type=float, default=0.6, help="Seconds to wait between page checks (default: 0.6)")
    args = parser.parse_args()

    cache = load_cache()
    if not args.offline or not cache.get("games"):
        print(f"[audit_solsuite] Fetching index from {INDEX_URL}...")
        entries = fetch_index()
        cache["index_fetched_at"] = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
        for e in entries:
            url = e["url"]
            existing = cache["games"].get(url, {})
            existing["name"] = e["name"]
            existing["url"] = url
            existing.setdefault("is_original", None)
            cache["games"][url] = existing
        save_cache(cache)

    catalog = json.loads(CATALOG_PATH.read_text(encoding="utf-8"))
    by_norm, by_id = build_catalog_lookup(catalog)

    matched_unique: list[tuple[str, dict]] = []
    matched_ambiguous: list[tuple[list[str], dict]] = []
    unmatched: list[dict] = []

    for rec in sorted(cache["games"].values(), key=lambda r: r["name"].lower()):
        n = norm(rec["name"])
        hits = by_norm.get(n, [])
        if len(hits) == 1:
            matched_unique.append((hits[0], rec))
        elif len(hits) > 1:
            matched_ambiguous.append((hits, rec))
        else:
            unmatched.append(rec)

    orig_known_true = sum(1 for r in cache["games"].values() if r.get("is_original") is True)
    orig_known_false = sum(1 for r in cache["games"].values() if r.get("is_original") is False)
    orig_unchecked = sum(1 for r in cache["games"].values() if r.get("is_original") is None)

    print(f"[audit_solsuite] SolSuite index entries: {len(cache['games'])}")
    print(f"  - Exact unique matches in SolEngine:  {len(matched_unique)}")
    print(f"  - Ambiguous matches (disambig/alias): {len(matched_ambiguous)}")
    print(f"  - Unmatched (potential gap):          {len(unmatched)}")
    print(
        f"  - Original-badge cache: {orig_known_true} SolSuite originals (excluded), "
        f"{orig_known_false} non-originals, {orig_unchecked} unchecked"
    )

    if args.apply_links:
        added = 0
        updated = 0
        for gid, rec in matched_unique:
            if rec.get("is_original") is True:
                continue  # never link or promote SolSuite-claimed originals
            g = by_id[gid]
            oe = g.setdefault("other_engines", {})
            new_val = {"name": rec["name"], "url": rec["url"]}
            if "solsuite" not in oe:
                oe["solsuite"] = new_val
                added += 1
            elif oe["solsuite"] != new_val:
                oe["solsuite"] = new_val
                updated += 1
        if added or updated:
            CATALOG_PATH.write_text(json.dumps(catalog, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        print(f"[audit_solsuite] catalog.json solsuite links: +{added} added, {updated} updated.")

    if args.check_originals or args.backfill_specs:
        pool = unmatched if args.only_unmatched else list(cache["games"].values())
        if args.backfill_specs and not args.check_originals:
            pool = [r for r in pool if r.get("is_original") is False and not r.get("spec")]
        elif args.backfill_specs:
            pool = [r for r in pool if r.get("is_original") is None or (r.get("is_original") is False and not r.get("spec"))]
        else:
            pool = [r for r in pool if r.get("is_original") is None]
        if args.letter:
            ltr = args.letter.strip().lower()
            pool = [r for r in pool if r["name"].lower().startswith(ltr)]
        pool.sort(key=lambda r: r["name"].lower())
        batch = pool[: max(0, args.limit)]
        print(f"[audit_solsuite] Checking {len(batch)} page(s) (delay={args.delay}s)...")
        checked = 0
        found_orig = 0
        for rec in batch:
            is_orig, spec, status = check_page_is_original(rec["url"])
            rec["is_original"] = is_orig
            if spec:
                rec["spec"] = spec
            elif is_orig:
                rec.pop("spec", None)
            rec["checked_at"] = time.strftime("%Y-%m-%d", time.gmtime())
            rec["check_status"] = status
            checked += 1
            if is_orig:
                found_orig += 1
            if is_orig:
                tag = "ORIGINAL (SKIP)"
            elif is_orig is False:
                ft = (spec or {}).get("family_type", "?")
                dk = (spec or {}).get("decks", "?")
                rd = (spec or {}).get("redeals", "?")
                tag = f"non-original [{ft} | {dk}d | redeals={rd}]"
            else:
                tag = f"ERROR ({status})"
            print(f"  [{checked}/{len(batch)}] {rec['name']}: {tag}")
            if checked < len(batch) and args.delay > 0:
                time.sleep(args.delay)
        save_cache(cache)
        print(f"[audit_solsuite] Done. Checked {checked}, flagged {found_orig} SolSuite original(s). Cache saved to {CACHE_PATH.relative_to(ROOT)}.")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())

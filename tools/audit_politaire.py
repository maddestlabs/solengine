#!/usr/bin/env python3
"""
Politaire Rules Index Matcher & Catalog Linker
==============================================
Clean-room catalog utility that:
  1. Fetches ONLY the public Politaire index (https://politaire.com/) in a
     single HTTP request and caches `(name, url)` entries (pointing to each
     game's `help/<slug>` rules page) to tools/data/politaire_index.json.
  2. Matches Politaire titles against docs/games/catalog.json (name + aliases)
     and optionally writes verified `other_engines.politaire` links (--apply-links).

Never copies rulebook prose.

Usage:
    python tools/audit_politaire.py                  # fetch index + summary
    python tools/audit_politaire.py --apply-links    # write verified politaire URLs to catalog.json
"""
from __future__ import annotations

import argparse
import html
import json
import pathlib
import re
import time
import urllib.parse
import urllib.request
from collections import defaultdict

ROOT = pathlib.Path(__file__).resolve().parent.parent
CATALOG_PATH = ROOT / "docs" / "games" / "catalog.json"
CACHE_PATH = ROOT / "tools" / "data" / "politaire_index.json"

INDEX_URL = "https://politaire.com/"
USER_AGENT = "SolEngine-CatalogAudit/1.0 (https://solitaireengine.org/; index check)"

DT_RE = re.compile(
    r'<dt>\s*<a\s+name="g_[^"]+">\s*<b>(.*?)</b>\s*</a>.*?<a\s+href="(help/[^"]+)"',
    re.IGNORECASE | re.DOTALL,
)
TAG_RE = re.compile(r"<[^>]+>")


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


def fetch_index() -> list[dict[str, str]]:
    req = urllib.request.Request(INDEX_URL, headers={"User-Agent": USER_AGENT})
    raw = urllib.request.urlopen(req, timeout=20).read().decode("utf-8", errors="replace")
    seen: set[str] = set()
    entries: list[dict[str, str]] = []
    for raw_title, rel_help in DT_RE.findall(raw):
        title = html.unescape(re.sub(r"\s+", " ", TAG_RE.sub("", raw_title)).strip())
        # Clean display name (keep original in name, matching strips trailing "Solitaire" too)
        full_url = urllib.parse.urljoin(INDEX_URL, rel_help.strip())
        if not title or full_url in seen:
            continue
        seen.add(full_url)
        entries.append({"name": title, "url": full_url})
    return entries


def main() -> int:
    parser = argparse.ArgumentParser(description="Match Politaire index against SolEngine catalog.json.")
    parser.add_argument("--offline", action="store_true", help="Use cached tools/data/politaire_index.json")
    parser.add_argument("--apply-links", action="store_true", help="Write verified politaire URLs to catalog.json")
    args = parser.parse_args()

    if args.offline and CACHE_PATH.exists():
        cache = json.loads(CACHE_PATH.read_text(encoding="utf-8"))
        entries = cache.get("games", [])
    else:
        print(f"[audit_politaire] Fetching index from {INDEX_URL}...")
        entries = fetch_index()
        cache = {
            "index_fetched_at": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            "count": len(entries),
            "games": entries,
        }
        CACHE_PATH.parent.mkdir(parents=True, exist_ok=True)
        CACHE_PATH.write_text(json.dumps(cache, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")

    catalog = json.loads(CATALOG_PATH.read_text(encoding="utf-8"))
    by_norm: dict[str, list[str]] = defaultdict(list)
    by_id: dict[str, dict] = {}
    for g in catalog.get("games", []):
        if (g.get("solengine") or {}).get("status") == "superseded":
            continue
        gid = g["id"]
        by_id[gid] = g
        for lbl in [g.get("name", "")] + list(g.get("aliases") or []):
            for nv in norm_variants(lbl):
                if gid not in by_norm[nv]:
                    by_norm[nv].append(gid)

    matched_unique: list[tuple[str, dict]] = []
    matched_ambiguous: list[tuple[list[str], dict]] = []
    unmatched: list[dict] = []

    for rec in entries:
        hits: list[str] = []
        for nv in norm_variants(rec["name"]):
            for gid in by_norm.get(nv, []):
                if gid not in hits:
                    hits.append(gid)
        if len(hits) == 1:
            matched_unique.append((hits[0], rec))
        elif len(hits) > 1:
            matched_ambiguous.append((hits, rec))
        else:
            unmatched.append(rec)

    print(f"[audit_politaire] Politaire index entries: {len(entries)}")
    print(f"  - Exact unique matches in SolEngine:  {len(matched_unique)}")
    print(f"  - Ambiguous matches (disambig/alias): {len(matched_ambiguous)}")
    print(f"  - Unmatched in Politaire:             {len(unmatched)}")

    if args.apply_links:
        added = 0
        updated = 0
        for gid, rec in matched_unique:
            g = by_id[gid]
            oe = g.setdefault("other_engines", {})
            clean_name = re.sub(r"\s+Solitaire$", "", rec["name"]).strip() or rec["name"]
            new_val = {"name": clean_name, "url": rec["url"]}
            if "politaire" not in oe:
                oe["politaire"] = new_val
                added += 1
            elif oe["politaire"] != new_val:
                oe["politaire"] = new_val
                updated += 1
        if added or updated:
            CATALOG_PATH.write_text(json.dumps(catalog, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        print(f"[audit_politaire] catalog.json politaire links: +{added} added, {updated} updated.")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())

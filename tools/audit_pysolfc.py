#!/usr/bin/env python3
"""
PySolFC Rules Index Matcher & Cross-Reference Tool
==================================================
Clean-room catalog utility that:
  1. Fetches ONLY the public PySolFC rules index (doc/rules.html) in a single
     HTTP request and caches `(name, url)` entries to tools/data/pysolfc_index.json.
  2. Matches PySolFC titles against docs/games/catalog.json (name + aliases) and
     optionally writes verified `other_engines.pysolfc` links (--apply-links).
  3. Cross-references the SolSuite non-original backlog in
     tools/data/solsuite_audit_cache.json to identify games corroborated by BOTH
     PySolFC and SolSuite.

Never copies GPLv3 code or prose verbatim.

Usage:
    python tools/audit_pysolfc.py                  # fetch index + summary
    python tools/audit_pysolfc.py --apply-links    # write verified pysolfc URLs to catalog.json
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
CACHE_PATH = ROOT / "tools" / "data" / "pysolfc_index.json"
SOLSUITE_CACHE_PATH = ROOT / "tools" / "data" / "solsuite_audit_cache.json"

INDEX_URL = "https://pysolfc.sourceforge.io/doc/rules.html"
ALT_INDEX_URL = "https://pysolfc.sourceforge.io/doc/rules_alternate.html"
BASE_URL = "https://pysolfc.sourceforge.io/doc/"
USER_AGENT = "SolEngine-CatalogAudit/1.0 (https://solitaireengine.org/; index check)"

LINK_RE = re.compile(
    r'<a[^>]+href=["\']([^"\']*rules/[^"\']+\.html)["\'][^>]*>(.*?)</a>',
    re.IGNORECASE | re.DOTALL,
)
TAG_RE = re.compile(r"<[^>]+>")


def norm(s: str) -> str:
    s = html.unescape(s or "")
    s = re.sub(r"['’`]", "", s)
    s = re.sub(r"[^a-z0-9]+", " ", s.lower()).strip()
    return s


def fetch_index() -> tuple[list[dict[str, str]], list[dict[str, str]]]:
    def grab(url: str) -> list[dict[str, str]]:
        req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
        raw = urllib.request.urlopen(req, timeout=20).read().decode("utf-8", errors="replace")
        seen_pairs: set[tuple[str, str]] = set()
        out: list[dict[str, str]] = []
        for href, inner in LINK_RE.findall(raw):
            title = html.unescape(re.sub(r"\s+", " ", TAG_RE.sub("", inner)).strip())
            full_url = urllib.parse.urljoin(BASE_URL, href.strip())
            key = (norm(title), full_url)
            if not title or key in seen_pairs:
                continue
            seen_pairs.add(key)
            out.append({"name": title, "url": full_url})
        return out

    primary_raw = grab(INDEX_URL)
    seen_urls: set[str] = set()
    primary: list[dict[str, str]] = []
    for e in primary_raw:
        if e["url"] not in seen_urls:
            seen_urls.add(e["url"])
            primary.append(e)
    alternates = grab(ALT_INDEX_URL)
    return primary, alternates


def main() -> int:
    parser = argparse.ArgumentParser(description="Match PySolFC rules index against SolEngine catalog.json.")
    parser.add_argument("--offline", action="store_true", help="Use cached tools/data/pysolfc_index.json")
    parser.add_argument("--apply-links", action="store_true", help="Write verified pysolfc URLs to catalog.json")
    args = parser.parse_args()

    if args.offline and CACHE_PATH.exists():
        cache = json.loads(CACHE_PATH.read_text(encoding="utf-8"))
        entries = cache.get("games", [])
    else:
        print(f"[audit_pysolfc] Fetching index from {INDEX_URL} and {ALT_INDEX_URL}...")
        entries, alternates = fetch_index()
        cache = {
            "index_fetched_at": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            "count": len(entries),
            "alternate_count": len(alternates),
            "games": entries,
            "alternates": alternates,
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
            n = norm(lbl)
            if n and gid not in by_norm[n]:
                by_norm[n].append(gid)

    matched_unique: list[tuple[str, dict]] = []
    matched_ambiguous: list[tuple[list[str], dict]] = []
    unmatched: list[dict] = []
    pysol_by_norm: dict[str, dict] = {}

    for rec in entries:
        n = norm(rec["name"])
        pysol_by_norm.setdefault(n, rec)
        hits = by_norm.get(n, [])
        if len(hits) == 1:
            matched_unique.append((hits[0], rec))
        elif len(hits) > 1:
            matched_ambiguous.append((hits, rec))
        else:
            unmatched.append(rec)

    print(f"[audit_pysolfc] PySolFC rules index entries: {len(entries)}")
    print(f"  - Exact unique matches in SolEngine:  {len(matched_unique)}")
    print(f"  - Ambiguous matches (disambig/alias): {len(matched_ambiguous)}")
    print(f"  - Unmatched in PySolFC:               {len(unmatched)}")

    if args.apply_links:
        added = 0
        updated = 0
        for gid, rec in matched_unique:
            g = by_id[gid]
            oe = g.setdefault("other_engines", {})
            new_val = {"name": rec["name"], "url": rec["url"]}
            if "pysolfc" not in oe:
                oe["pysolfc"] = new_val
                added += 1
            elif oe["pysolfc"] != new_val:
                oe["pysolfc"] = new_val
                updated += 1
        if added or updated:
            CATALOG_PATH.write_text(json.dumps(catalog, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        print(f"[audit_pysolfc] catalog.json pysolfc links: +{added} added, {updated} updated.")

    # Cross-reference with SolSuite non-original backlog
    if SOLSUITE_CACHE_PATH.exists():
        ss_cache = json.loads(SOLSUITE_CACHE_PATH.read_text(encoding="utf-8"))
        linked_ss_urls = {
            (g.get("other_engines") or {}).get("solsuite", {}).get("url")
            for g in by_id.values()
        }
        ss_backlog = [
            r for r in ss_cache.get("games", {}).values()
            if r.get("is_original") is False and r["url"] not in linked_ss_urls
        ]
        corroborated = [r for r in ss_backlog if norm(r["name"]) in pysol_by_norm]
        print(
            f"[audit_pysolfc] Cross-check with SolSuite non-original backlog: "
            f"{len(corroborated)}/{len(ss_backlog)} games also exist in PySolFC!"
        )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())

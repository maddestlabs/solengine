#!/usr/bin/env python3
"""
Wikipedia List of Patience Games Indexer
========================================
Fetches the official Wikipedia `List of patience games` article via the
MediaWiki `action=parse` API (1 single JSON request) and caches all linked
patience game titles and URLs to tools/data/wikipedia_patience_index.json.

Usage:
    python tools/audit_wikipedia.py
"""
from __future__ import annotations

import html
import json
import pathlib
import re
import time
import urllib.parse
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parent.parent
CACHE_PATH = ROOT / "tools" / "data" / "wikipedia_patience_index.json"
USER_AGENT = "SolEngine-CatalogAudit/1.0 (https://solitaireengine.org/; index check)"

API_URL = (
    "https://en.wikipedia.org/w/api.php?"
    "action=parse&page=List_of_patience_games&redirects=1&prop=links&format=json"
)


def norm(s: str) -> str:
    s = html.unescape(s or "")
    s = re.sub(r"['’`]", "", s)
    return re.sub(r"[^a-z0-9]+", " ", s.lower()).strip()


def fetch_wikipedia_list() -> list[dict[str, str]]:
    req = urllib.request.Request(API_URL, headers={"User-Agent": USER_AGENT, "Accept": "application/json"})
    payload = json.loads(urllib.request.urlopen(req, timeout=20).read().decode("utf-8", errors="replace"))
    links = (payload.get("parse") or {}).get("links") or []

    # Skip meta/non-game Wikipedia articles linked from the intro/footer of the list page
    skip_titles = {
        "Patience (game)", "Card game", "Playing card", "Standard 52-card deck",
        "Solitaire", "Klondike", "David Parlett", "Albert H. Morehead",
        "Geoffrey Mott-Smith", "Mary Whitmore Jones", "Lady Adelaide Cadogan",
        "William Brisbane Dick", "List of card games", "Glossary of patience terms",
        "French-suited playing cards", "German-suited playing cards", "Tarot",
        "Mahjong", "Mahjong solitaire", "Peg solitaire", "Piquet pack",
        "International Standard Book Number", "Wayback Machine",
    }

    entries: list[dict[str, str]] = []
    seen: set[str] = set()
    for item in links:
        # Namespace 0 = main articles only; 'exists' present means non-redlink
        if item.get("ns") != 0 or "exists" not in item:
            continue
        title = (item.get("*") or "").strip()
        if not title or title in skip_titles:
            continue
        # Clean display name (strip trailing "(solitaire)" / "(patience)" / "(card game)" / "(game)")
        display = re.sub(r"\s*\((?:solitaire|patience|card game|game)\)$", "", title, flags=re.I).strip()
        slug = urllib.parse.quote(title.replace(" ", "_"), safe="()':,")
        url = f"https://en.wikipedia.org/wiki/{slug}"
        if url in seen:
            continue
        seen.add(url)
        entries.append({"name": display, "wiki_title": title, "url": url})
    return entries


def main() -> int:
    print("[audit_wikipedia] Fetching List_of_patience_games via MediaWiki API...")
    entries = fetch_wikipedia_list()
    cache = {
        "index_fetched_at": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "count": len(entries),
        "games": entries,
    }
    CACHE_PATH.parent.mkdir(parents=True, exist_ok=True)
    CACHE_PATH.write_text(json.dumps(cache, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"[audit_wikipedia] Cached {len(entries)} Wikipedia patience links to {CACHE_PATH.relative_to(ROOT)}.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

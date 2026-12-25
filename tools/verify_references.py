#!/usr/bin/env python3
"""
SolEngine Reference & External URL Verifier
===========================================
Mechanically audits external URLs in docs/games/catalog.json and
docs/games/REFERENCES.md to catch hallucinated slugs, 404s, soft-404s,
homepage redirects, Wikipedia disambiguation pages, and title mismatches.

Usage:
    python tools/verify_references.py                   # full audit
    python tools/verify_references.py --game archway    # audit one game
    python tools/verify_references.py --only-non-wiki   # skip Wikipedia URLs
    python tools/verify_references.py --json-out report.json
"""
from __future__ import annotations

import argparse
import concurrent.futures
import html
import json
import pathlib
import re
import sys
import urllib.error
import urllib.parse
import urllib.request
from dataclasses import asdict, dataclass

ROOT = pathlib.Path(__file__).resolve().parent.parent
CATALOG_PATH = ROOT / "docs" / "games" / "catalog.json"
REFERENCES_PATH = ROOT / "docs" / "games" / "REFERENCES.md"

USER_AGENT = "SolEngine-ReferenceVerifier/1.0 (https://solitaireengine.org/; docs audit)"
TIMEOUT_SEC = 12

STOPWORDS = {
    "solitaire", "patience", "card", "cards", "game", "games", "the", "of",
    "and", "in", "a", "an", "by", "or", "to", "for", "with", "draw", "turn",
    "suit", "suits", "deck", "decks", "wikipedia", "pretty", "good", "solsuite",
    "rules", "help", "how", "play", "open", "relaxed", "double", "single",
}

TITLE_RE = re.compile(r"<title[^>]*>(.*?)</title>", re.IGNORECASE | re.DOTALL)
H1_RE = re.compile(r"<h1[^>]*>(.*?)</h1>", re.IGNORECASE | re.DOTALL)
TAG_RE = re.compile(r"<[^>]+>")
URL_RE = re.compile(r"https?://[^\s\)\]>\"']+")


@dataclass
class CheckResult:
    source: str          # game_id or "REFERENCES.md"
    field: str           # wikipedia_url | other_engines.<k> | external_sources | REFERENCES.md
    url: str
    status: str          # ok | broken | disambiguation | mismatch | homepage_redirect | error
    http_code: int | None = None
    resolved_title: str = ""
    detail: str = ""


def tokenize(text: str) -> set[str]:
    clean = re.sub(r"[^a-z0-9]+", " ", text.lower()).strip()
    return {t for t in clean.split() if len(t) >= 2 and t not in STOPWORDS}


def title_matches_game(resolved_title: str, game_name: str, aliases: list[str], family: str) -> bool:
    if not resolved_title:
        return True  # cannot prove mismatch without a title
    t_norm = re.sub(r"[^a-z0-9]+", " ", resolved_title.lower()).strip()
    candidates = [game_name, *(aliases or [])]
    if family:
        candidates.append(family)

    # Exact substring check on normalized names first (handles short titles like "Gaps", "Up")
    for cand in candidates:
        c_norm = re.sub(r"\([^)]*\)", "", cand or "").strip()
        c_norm = re.sub(r"[^a-z0-9]+", " ", c_norm.lower()).strip()
        if c_norm and (c_norm in t_norm or t_norm in c_norm):
            return True

    t_tokens = tokenize(resolved_title)
    if not t_tokens:
        return True
    for cand in candidates:
        c_tokens = tokenize(cand or "")
        if c_tokens and (c_tokens & t_tokens):
            return True
    return False


def check_wikipedia_batch(
    wiki_tasks: list[tuple[str, str, str, str, list[str], str]],
) -> list[CheckResult]:
    """Verify Wikipedia URLs in batches of 50 via the MediaWiki action=query API (avoids 429 rate limits)."""
    results: list[CheckResult] = []
    batch_size = 50
    for i in range(0, len(wiki_tasks), batch_size):
        chunk = wiki_tasks[i : i + batch_size]
        slug_to_items: dict[str, list[tuple[str, str, str, str, list[str], str]]] = {}
        titles_param: list[str] = []

        for item in chunk:
            src, fld, url, name, aliases, fam = item
            parsed = urllib.parse.urlparse(url)
            if "/wiki/" not in parsed.path:
                results.append(CheckResult(src, fld, url, "broken", None, "", "Not a /wiki/ URL"))
                continue
            raw_slug = parsed.path.split("/wiki/", 1)[1].split("#", 1)[0]
            decoded = urllib.parse.unquote(raw_slug).replace("_", " ").strip()
            if decoded not in slug_to_items:
                titles_param.append(decoded)
            slug_to_items.setdefault(decoded, []).append(item)

        if not titles_param:
            continue

        qs = urllib.parse.urlencode({
            "action": "query",
            "format": "json",
            "redirects": "1",
            "prop": "pageprops",
            "ppprop": "disambiguation",
            "titles": "|".join(titles_param),
        })
        api_url = f"https://en.wikipedia.org/w/api.php?{qs}"
        req = urllib.request.Request(api_url, headers={"User-Agent": USER_AGENT, "Accept": "application/json"})
        try:
            with urllib.request.urlopen(req, timeout=TIMEOUT_SEC) as resp:
                code = resp.status
                payload = json.loads(resp.read().decode("utf-8", errors="replace"))
        except urllib.error.HTTPError as e:
            for decoded, items in slug_to_items.items():
                for src, fld, url, *_ in items:
                    results.append(CheckResult(src, fld, url, "error", e.code, "", f"HTTP {e.code}"))
            continue
        except Exception as e:
            for decoded, items in slug_to_items.items():
                for src, fld, url, *_ in items:
                    results.append(CheckResult(src, fld, url, "error", None, "", str(e)))
            continue

        query = payload.get("query") or {}
        norm_map = {n["from"]: n["to"] for n in query.get("normalized") or []}
        redir_map = {r["from"]: r["to"] for r in query.get("redirects") or []}
        pages_by_title: dict[str, dict] = {}
        for page in (query.get("pages") or {}).values():
            if "title" in page:
                pages_by_title[page["title"]] = page

        for decoded, items in slug_to_items.items():
            resolved = norm_map.get(decoded, decoded)
            # Follow redirect chain (usually 1 hop)
            hops = 0
            while resolved in redir_map and hops < 5:
                resolved = redir_map[resolved]
                hops += 1
            page = pages_by_title.get(resolved)
            for src, fld, url, name, aliases, fam in items:
                if not page or "missing" in page:
                    results.append(CheckResult(src, fld, url, "broken", 404, resolved, "Wikipedia page does not exist"))
                elif "pageprops" in page and "disambiguation" in (page.get("pageprops") or {}):
                    results.append(CheckResult(src, fld, url, "disambiguation", code, resolved, "Wikipedia disambiguation page"))
                else:
                    # Redirects to a valid parent article (e.g. Big Forty -> Napoleon at St Helena) are valid Wikipedia links;
                    # flag mismatch only when the original requested slug wasn't a redirect and doesn't match the game.
                    was_redirect = decoded in redir_map or norm_map.get(decoded, decoded) in redir_map
                    if not was_redirect and not title_matches_game(resolved, name, aliases, fam):
                        results.append(
                            CheckResult(
                                src, fld, url, "mismatch", code, resolved,
                                f"Page title {resolved!r} does not match {name!r} or aliases",
                            )
                        )
                    else:
                        results.append(CheckResult(src, fld, url, "ok", code, resolved))

    return results


def check_generic_url(
    source: str,
    field: str,
    url: str,
    name: str | None = None,
    aliases: list[str] | None = None,
    family: str = "",
) -> CheckResult:
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    try:
        with urllib.request.urlopen(req, timeout=TIMEOUT_SEC) as resp:
            code = resp.status
            final_url = resp.geturl()
            raw = resp.read(65536).decode("utf-8", errors="replace")
    except urllib.error.HTTPError as e:
        return CheckResult(source, field, url, "broken", e.code, "", f"HTTP {e.code}")
    except Exception as e:
        return CheckResult(source, field, url, "error", None, "", str(e))

    orig_path = urllib.parse.urlparse(url).path.rstrip("/")
    final_path = urllib.parse.urlparse(final_url).path.rstrip("/")
    if orig_path and not final_path:
        return CheckResult(source, field, url, "homepage_redirect", code, "", f"Redirected to homepage {final_url}")

    title = ""
    m = TITLE_RE.search(raw)
    if m:
        title = html.unescape(re.sub(r"\s+", " ", TAG_RE.sub("", m.group(1))).strip())
    h1 = ""
    m1 = H1_RE.search(raw)
    if m1:
        h1 = html.unescape(re.sub(r"\s+", " ", TAG_RE.sub("", m1.group(1))).strip())

    combined_title = f"{title} {h1}".strip()
    if name and combined_title and not title_matches_game(combined_title, name, aliases or [], family):
        return CheckResult(
            source, field, url, "mismatch", code, title or h1,
            f"Resolved title {title or h1!r} does not match {name!r}"
        )

    return CheckResult(source, field, url, "ok", code, title or h1)


def main() -> int:
    parser = argparse.ArgumentParser(description="Verify external reference URLs in catalog.json and REFERENCES.md.")
    parser.add_argument("--game", help="Only verify URLs for a specific game ID")
    parser.add_argument("--only-non-wiki", action="store_true", help="Skip wikipedia_url checks")
    parser.add_argument("--skip-refs-md", action="store_true", help="Skip docs/games/REFERENCES.md URLs")
    parser.add_argument("--limit", type=int, default=0, help="Max number of URLs to check (0 = all)")
    parser.add_argument("--workers", type=int, default=6, help="Concurrent HTTP workers (default: 6)")
    parser.add_argument("--json-out", help="Write full results to a JSON file")
    args = parser.parse_args()

    catalog = json.loads(CATALOG_PATH.read_text(encoding="utf-8"))
    tasks: list[tuple] = []

    for g in catalog.get("games", []):
        gid = g.get("id", "")
        if args.game and gid != args.game:
            continue
        name = g.get("name", gid)
        aliases = g.get("aliases") or []
        family = g.get("family") or ""

        wiki = g.get("wikipedia_url")
        if wiki and not args.only_non_wiki:
            tasks.append(("wiki", gid, "wikipedia_url", wiki, name, aliases, family))

        for eng_key, eng_val in (g.get("other_engines") or {}).items():
            if isinstance(eng_val, dict) and eng_val.get("url"):
                eng_name = eng_val.get("name") or name
                tasks.append(("generic", gid, f"other_engines.{eng_key}", eng_val["url"], eng_name, aliases, family))

        for idx, ext in enumerate(g.get("external_sources") or []):
            if isinstance(ext, dict) and ext.get("url"):
                tasks.append(("generic", gid, f"external_sources[{idx}]", ext["url"], name, aliases, family))

    if not args.game and not args.skip_refs_md and REFERENCES_PATH.exists():
        refs_text = REFERENCES_PATH.read_text(encoding="utf-8", errors="ignore")
        seen_ref_urls: set[str] = set()
        for raw_url in URL_RE.findall(refs_text):
            clean_url = raw_url.rstrip(".,;:")
            if clean_url not in seen_ref_urls:
                seen_ref_urls.add(clean_url)
                tasks.append(("generic", "REFERENCES.md", "REFERENCES.md", clean_url, None, None, ""))

    if args.limit > 0:
        tasks = tasks[: args.limit]

    print(f"[verify_references] Checking {len(tasks)} URL(s)...")

    wiki_tasks = [(src, fld, url, name, aliases, fam) for kind, src, fld, url, name, aliases, fam in tasks if kind == "wiki"]
    generic_tasks = [(src, fld, url, name, aliases, fam) for kind, src, fld, url, name, aliases, fam in tasks if kind != "wiki"]

    results: list[CheckResult] = []
    if wiki_tasks:
        results.extend(check_wikipedia_batch(wiki_tasks))

    if generic_tasks:
        with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, args.workers)) as ex:
            futs = [
                ex.submit(check_generic_url, src, fld, url, name, aliases, fam)
                for src, fld, url, name, aliases, fam in generic_tasks
            ]
            for fut in futs:
                results.append(fut.result())

    by_status: dict[str, list[CheckResult]] = {}
    for r in results:
        by_status.setdefault(r.status, []).append(r)

    summary = {k: len(v) for k, v in sorted(by_status.items())}
    print(f"[verify_references] Summary: {summary}")

    problem_statuses = ("broken", "disambiguation", "mismatch", "homepage_redirect", "error")
    problems = [r for r in results if r.status in problem_statuses]
    if problems:
        print(f"\nIssues found ({len(problems)}):")
        for r in problems:
            print(f"  [{r.status.upper()}] {r.source} ({r.field}): {r.url}")
            if r.detail or r.resolved_title:
                print(f"      -> {r.detail} (title={r.resolved_title!r}, http={r.http_code})")

    if args.json_out:
        out_path = pathlib.Path(args.json_out)
        out_path.write_text(json.dumps([asdict(r) for r in results], indent=2), encoding="utf-8")
        print(f"[verify_references] Wrote full report to {out_path}")

    hard_failures = [r for r in results if r.status in ("broken", "disambiguation", "homepage_redirect", "mismatch")]
    return 1 if hard_failures else 0


if __name__ == "__main__":
    raise SystemExit(main())

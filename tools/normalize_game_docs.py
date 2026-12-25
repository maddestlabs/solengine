#!/usr/bin/env python3
"""
Normalize all SolEngine game documentation pages under docs/games/ so every
game doc has a consistent `Formal Rules` section with `<GameLayoutDiagram />`
positioned immediately at the top of that section.

Usage:
    python tools/normalize_game_docs.py          # dry run
    python tools/normalize_game_docs.py --apply  # write changes
"""
from __future__ import annotations

import argparse
import json
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parent.parent
GAMES_DIR = ROOT / "docs" / "games"

SKIP_NAMES = {"README.md", "REFERENCES.md", "_TEMPLATE.md", "index.md"}

# Existing rules-equivalent H2 headings to normalize to `## [N. ]Formal Rules`
RULES_HEADING_RE = re.compile(
    r"^(##\s+(?:(\d+)\.\s+)?)(?:Formal Rules|Overview\s*&\s*Rules|Rules\s*&\s*Setup|Rules|Overview\s*&\s*Controls|Gameplay|How to Play)\s*$",
    re.MULTILINE | re.IGNORECASE,
)

# Anchor headings before which we insert `## Formal Rules` if a doc has none
INSERT_BEFORE_RE = re.compile(
    r"^(##\s+(?:\d+\.\s+)?(?:Eatscript|Zone Map|Solver Considerations|References|External).*)$",
    re.MULTILINE | re.IGNORECASE,
)


def normalize_doc(text: str, catalog_id: str | None = None) -> tuple[str, bool]:
    has_frontmatter = text.startswith("---")
    has_id = has_frontmatter and bool(re.search(r"^id\s*:", text[:800], re.MULTILINE))
    if not has_id and not catalog_id:
        return text, False

    orig = text
    # Ensure `id:` is present in frontmatter for SolLiteEmbed / GameLayoutDiagram / GameExternalSources
    if not has_id and catalog_id:
        if has_frontmatter:
            text = re.sub(r"^---\r?\n", f'---\nid: "{catalog_id}"\n', text, count=1)
        else:
            text = f'---\nid: "{catalog_id}"\n---\n\n' + text

    # Strip any stray existing <GameLayoutDiagram ... /> so we place it once cleanly
    text = re.sub(r"\n*<GameLayoutDiagram\s*[^>]*/>\n*", "\n\n", text)

    m = RULES_HEADING_RE.search(text)
    if m:
        prefix = m.group(1)
        replacement = f"{prefix}Formal Rules\n\n<GameLayoutDiagram />"
        text = text[: m.start()] + replacement + text[m.end() :]
    else:
        # Insert a new `## Formal Rules` section before Solver/References (or at end)
        im = INSERT_BEFORE_RE.search(text)
        block = "## Formal Rules\n\n<GameLayoutDiagram />\n\n"
        if im:
            text = text[: im.start()] + block + text[im.start() :]
        else:
            text = text.rstrip() + "\n\n" + block.rstrip() + "\n"

    # Clean up any accidental triple blank lines
    text = re.sub(r"\n{3,}", "\n\n", text)
    return text, (text != orig)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()

    # Map relative doc path -> canonical game id from catalog.json
    cat = json.loads((GAMES_DIR / "catalog.json").read_text(encoding="utf-8"))
    doc_to_id: dict[str, str] = {}
    for g in cat.get("games", []):
        doc_rel = g.get("solengine", {}).get("doc")
        if doc_rel and doc_rel not in doc_to_id:
            doc_to_id[doc_rel] = g["id"]

    total = 0
    changed = 0
    for md in sorted(GAMES_DIR.rglob("*.md")):
        if md.name in SKIP_NAMES or "inventors" in md.parts:
            continue
        rel = md.relative_to(GAMES_DIR).as_posix()
        raw = md.read_text(encoding="utf-8")
        cid = doc_to_id.get(rel)
        new_text, did_change = normalize_doc(raw, catalog_id=cid)
        if not cid and not (raw.startswith("---") and re.search(r"^id\s*:", raw[:800], re.MULTILINE)):
            continue
        total += 1
        if did_change:
            changed += 1
            if args.apply:
                md.write_text(new_text, encoding="utf-8")

    mode = "Updated" if args.apply else "Would update"
    print(f"{mode} {changed} / {total} game docs to unified Formal Rules + <GameLayoutDiagram />")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

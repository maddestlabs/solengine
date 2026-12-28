#!/usr/bin/env python3
"""
SolEngine Documentation Sync & Drift Auditor
============================================
Keeps derived documentation sections in sync with canonical data sources and
reports API / content drift for AI-assisted or manual prose updates.

What it does:
  1. Syncs the Complete Game Tree in docs/games/README.md from docs/games/catalog.json
     (between AUTO-GENERATED:GAME_TREE:START / END markers).
  2. Checks for stale hardcoded game counts in landing & guide pages (enforcing "{{GAMES_PLUS}}" in VitePress docs and rounded hundreds in README.md).
  3. Audits C++ Eatscript native bindings (registerMemberFunction / registerFunction)
     against docs/engine/api-data.json and reports undocumented bindings.

Usage:
    python tools/sync_docs.py               # sync generated sections + print summary
    python tools/sync_docs.py --drift       # also print full C++ -> API doc drift report
    python tools/sync_docs.py --check       # dry-run; exit 1 if generated docs are stale
"""
from __future__ import annotations

import argparse
import hashlib
import json
import pathlib
import re
import shutil
import sys
from collections import defaultdict

ROOT = pathlib.Path(__file__).resolve().parent.parent
CATALOG_PATH = ROOT / "docs" / "games" / "catalog.json"
GAMES_README_PATH = ROOT / "docs" / "games" / "README.md"
API_DATA_PATH = ROOT / "docs" / "engine" / "api-data.json"

ACTIVE_STATUSES = {"documented", "implemented", "solver-tuned"}
START_MARKER = "<!-- AUTO-GENERATED:GAME_TREE:START -->"
END_MARKER = "<!-- AUTO-GENERATED:GAME_TREE:END -->"

# Landing/guide files where exact hardcoded game counts should be avoided in favor of "{{GAMES_PLUS}}" (docs/) or rounded hundreds (README.md)
PROSE_COUNT_FILES = [
    ROOT / "README.md",
    ROOT / "docs" / "index.md",
    ROOT / "docs" / "guide" / "index.md",
    ROOT / "docs" / "guide" / "platforms.md",
    ROOT / "docs" / "games" / "index.md",
    ROOT / "docs" / ".vitepress" / "config.mts",
]
STALE_COUNT_RE = re.compile(
    r"\b(?:[4-9]\d|[1-9]\d{2})\+?\s+(?:playable\s+|classic\s+and\s+modern\s+|SolEngine\s+)?(?:solitaire\s+)?(?:games|solitaires)\b",
    re.IGNORECASE,
)

MEMBER_FN_RE = re.compile(r'register(?:Native)?MemberFunction\(\s*"([a-zA-Z_]\w*)"\s*,\s*"([a-zA-Z_]\w*)"')
GLOBAL_FN_RE = re.compile(r'register(?:Native)?Function\(\s*"([a-zA-Z_]\w*)"')


def natural_key(text: str):
    return [int(tok) if tok.isdigit() else tok.lower() for tok in re.split(r"(\d+)", text)]


def render_game_tree(catalog: dict) -> str:
    games_dir = ROOT / "docs" / "games"
    by_family: dict[str, list[dict]] = defaultdict(list)

    for g in catalog.get("games", []):
        se = g.get("solengine") or {}
        if se.get("status") not in ACTIVE_STATUSES:
            continue
        by_family[g.get("family") or "Other"].append(g)

    active_count = sum(len(v) for v in by_family.values())
    games_plus = f"{(active_count // 100) * 100}+"

    lines: list[str] = [
        START_MARKER,
        f"## Complete Game Tree ({games_plus} Games)",
        "",
        "> _Auto-generated from [catalog.json](catalog.json) via `python tools/sync_docs.py`. Do not hand-edit this section._",
        "",
    ]

    for family in sorted(by_family.keys(), key=natural_key):
        fam_games = sorted(by_family[family], key=lambda g: natural_key(g.get("name", "")))
        # Find representative family directory and eatscript files
        dirs = {
            g["solengine"]["doc"].split("/")[0]
            for g in fam_games
            if (g.get("solengine") or {}).get("doc") and "/" in g["solengine"]["doc"]
        }
        eats_files = sorted(
            {
                g["solengine"]["eatscript"]
                for g in fam_games
                if (g.get("solengine") or {}).get("eatscript")
            }
        )

        fam_readme = None
        if len(dirs) == 1:
            candidate = next(iter(dirs))
            if (games_dir / candidate / "README.md").exists():
                fam_readme = f"{candidate}/README.md"

        fam_label = f"**[{family}]({fam_readme})**" if fam_readme else f"**{family}**"
        eats_links = ", ".join(f"[{p}](../../{p})" for p in eats_files)
        header = f"- {fam_label} ({len(fam_games)})"
        if eats_links:
            header += f" — {eats_links}"
        lines.append(header)

        for g in fam_games:
            se = g.get("solengine") or {}
            name = g.get("name", g.get("id", "unknown"))
            gid = g.get("id", "")
            doc = se.get("doc")
            status = se.get("status", "implemented")
            badges = [f"`{status}`"]
            if se.get("eatscript") and status == "documented":
                badges.append("`implemented`")
            link = f"**[{name}]({doc})**" if doc else f"**{name}**"
            lines.append(f"  - {link} (`{gid}`) — {' · '.join(badges)}")

    lines.append(END_MARKER)
    return "\n".join(lines)


def sync_games_readme(catalog: dict, check_only: bool) -> bool:
    if not GAMES_README_PATH.exists():
        print(f"[sync_docs] WARNING: {GAMES_README_PATH} not found", file=sys.stderr)
        return True

    content = GAMES_README_PATH.read_text(encoding="utf-8")
    if START_MARKER not in content or END_MARKER not in content:
        print(
            f"[sync_docs] ERROR: Missing {START_MARKER} / {END_MARKER} markers in docs/games/README.md",
            file=sys.stderr,
        )
        return False

    new_block = render_game_tree(catalog)
    pattern = re.compile(
        re.escape(START_MARKER) + r".*?" + re.escape(END_MARKER),
        re.DOTALL,
    )
    updated = pattern.sub(new_block, content, count=1)

    if updated == content:
        print("[sync_docs] docs/games/README.md is already up to date.")
        return True

    if check_only:
        print("[sync_docs] DRIFT: docs/games/README.md game tree is out of date. Run `python tools/sync_docs.py`.")
        return False

    GAMES_README_PATH.write_text(updated, encoding="utf-8", newline="\n")
    print("[sync_docs] Updated docs/games/README.md from catalog.json.")
    return True


def check_stale_counts(expected_plus: str) -> list[str]:
    hits: list[str] = []
    for path in PROSE_COUNT_FILES:
        if not path.exists():
            continue
        rel = path.relative_to(ROOT).as_posix()
        is_vitepress_doc = rel.startswith("docs/")
        for lineno, line in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
            for match in STALE_COUNT_RE.finditer(line):
                text = match.group(0)
                if not is_vitepress_doc and text.startswith(expected_plus):
                    continue
                hint = "'{{GAMES_PLUS}}'" if is_vitepress_doc else f"'{expected_plus}'"
                hits.append(f"{rel}:{lineno}: '{text}' (prefer {hint})")
    return hits


def audit_api_drift() -> tuple[list[str], list[str]]:
    """Compare C++ registered Eatscript bindings against docs/engine/api-data.json."""
    if not API_DATA_PATH.exists():
        return [], []

    api_data = json.loads(API_DATA_PATH.read_text(encoding="utf-8"))
    documented_names: set[str] = set()
    for mod in api_data.get("modules", []):
        for grp in mod.get("groups", []):
            for item in grp.get("items", []):
                sig = item.get("sig", "")
                for part in sig.split("/"):
                    token = part.strip().split("(")[0].strip()
                    if token:
                        documented_names.add(token)

    cpp_member_fns: set[str] = set()
    cpp_global_fns: set[str] = set()
    src_dir = ROOT / "src"
    if src_dir.exists():
        for cpp in src_dir.rglob("*.cpp"):
            text = cpp.read_text(encoding="utf-8", errors="ignore")
            for ns, fn in MEMBER_FN_RE.findall(text):
                cpp_member_fns.add(f"{ns}.{fn}")
            for fn in GLOBAL_FN_RE.findall(text):
                cpp_global_fns.add(fn)

    undoc_member = sorted(fn for fn in cpp_member_fns if fn not in documented_names)
    undoc_global = sorted(fn for fn in cpp_global_fns if fn not in documented_names)
    return undoc_member, undoc_global


def sync_sollite_games(check_only: bool) -> bool:
    """Ensure docs/public/sollite/games/ matches canonical games/*.eats and games/manifest.json."""
    src_dir = ROOT / "games"
    dst_dir = ROOT / "docs" / "public" / "sollite" / "games"
    if not src_dir.exists() or not dst_dir.exists():
        return True

    src_files = {
        p.name: p for p in src_dir.iterdir() if p.is_file() and p.suffix in {".eats", ".json"}
    }
    dst_files = {p.name: p for p in dst_dir.iterdir() if p.is_file()}

    stale: list[str] = []
    extra: list[str] = sorted(set(dst_files.keys()) - set(src_files.keys()))

    def sha256(path: pathlib.Path) -> str:
        return hashlib.sha256(path.read_bytes()).hexdigest()

    for name, src_path in sorted(src_files.items()):
        dst_path = dst_files.get(name)
        if dst_path is None or sha256(src_path) != sha256(dst_path):
            stale.append(name)

    if not stale and not extra:
        print("[sync_docs] docs/public/sollite/games/ is already in sync with games/.")
        return True

    if check_only:
        print(
            f"[sync_docs] DRIFT: docs/public/sollite/games/ differs from games/ "
            f"({len(stale)} updated/missing, {len(extra)} extra). Run `python tools/sync_docs.py`."
        )
        return False

    for name in extra:
        dst_files[name].unlink()
    for name in stale:
        shutil.copy2(src_files[name], dst_dir / name)
    print(
        f"[sync_docs] Synced docs/public/sollite/games/ from games/ "
        f"({len(stale)} copied, {len(extra)} removed)."
    )
    return True


def main() -> int:
    parser = argparse.ArgumentParser(description="Sync SolEngine derived docs and check for drift.")
    parser.add_argument("--check", action="store_true", help="Exit non-zero if generated docs or counts are stale")
    parser.add_argument("--drift", action="store_true", help="Print detailed C++ -> api-data.json drift report")
    args = parser.parse_args()

    catalog = json.loads(CATALOG_PATH.read_text(encoding="utf-8"))
    active_count = sum(
        1 for g in catalog.get("games", []) if (g.get("solengine") or {}).get("status") in ACTIVE_STATUSES
    )
    family_count = len(
        {
            g.get("family")
            for g in catalog.get("games", [])
            if (g.get("solengine") or {}).get("status") in ACTIVE_STATUSES
        }
    )
    print(f"[sync_docs] Catalog: {active_count} active games across {family_count} families.")

    ok = sync_games_readme(catalog, check_only=args.check)
    if not sync_sollite_games(check_only=args.check):
        ok = False

    expected_plus = f"{(active_count // 100) * 100}+"
    stale_counts = check_stale_counts(expected_plus)
    if stale_counts:
        print(f"[sync_docs] WARNING: {len(stale_counts)} hardcoded game count(s) found:")
        for hit in stale_counts:
            print(f"  - {hit}")
        if args.check:
            ok = False

    undoc_member, undoc_global = audit_api_drift()
    total_api_drift = len(undoc_member) + len(undoc_global)
    print(
        f"[sync_docs] API drift summary: {len(undoc_member)} member binding(s), "
        f"{len(undoc_global)} global function(s) in src/ not listed in docs/engine/api-data.json."
    )
    if args.drift and total_api_drift > 0:
        if undoc_member:
            print("  Undocumented member bindings:")
            for fn in undoc_member:
                print(f"    - {fn}")
        if undoc_global:
            print("  Undocumented global functions:")
            for fn in undoc_global:
                print(f"    - {fn}")

    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

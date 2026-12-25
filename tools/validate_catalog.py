#!/usr/bin/env python3
"""
SolEngine Game Catalog Validator & Coverage Reporter
=====================================================
Validates docs/games/catalog.json against games/manifest.json:
  - Unique canonical IDs and valid status values
  - Superseded entries point to valid active IDs
  - Sync parity between games/manifest.json and catalog.json
  - Exact name/alias collisions across active games (must be registered in
    top-level `disambiguations`)
  - Duplicate aliases within a single entry or matching its own name
  - Valid `disambiguations` and `related` target IDs and kinds
  - Parenthetical qualifier warnings on aliases (e.g. "(related)", "(variant)")
  - Accurate `stats` counters

Usage:
    python tools/validate_catalog.py
    python tools/validate_catalog.py --strict   # treat warnings as errors
"""
import argparse
import json
import pathlib
import re
import sys
from collections import Counter, defaultdict

VALID_STATUSES = {"documented", "implemented", "solver-tuned", "planned", "superseded"}
ACTIVE_IMPLEMENTED = {"documented", "implemented", "solver-tuned"}
VALID_SEED_STATUSES = {"verified", "placeholder", "unverified", "not_applicable"}
VALID_LAYOUT_STYLES = {"columns", "fans", "grid", "triangle", "radial", "figurative"}
VALID_LAYOUT_STATUSES = {"authentic", "standard", "needs_custom_layout", "unverified"}
NON_COLUMN_STYLES = {"fans", "grid", "triangle", "radial", "figurative"}
VALID_KINDS = {
    "canonical",
    "synonym",
    "regional",
    "historical",
    "software",
    "confused_with",
    "superseded",
    "variant",
}
QUALIFIER_RE = re.compile(r"\((?:related|variant|see\b[^)]*)\)", re.IGNORECASE)


def norm(s: str) -> str:
    return " ".join(s.strip().lower().split())


def main() -> int:
    parser = argparse.ArgumentParser(description="Validate docs/games/catalog.json")
    parser.add_argument("--catalog", default="docs/games/catalog.json")
    parser.add_argument("--manifest", default="games/manifest.json")
    parser.add_argument("--strict", action="store_true", help="Exit non-zero on warnings too")
    parser.add_argument("--todo", action="store_true", help="Print active games missing docs, verified seeds, or verified layouts")
    parser.add_argument("--all-seeds", action="store_true", help="With --todo, also list legacy unverified seeds")
    parser.add_argument("--all-layouts", action="store_true", help="With --todo, also list unverified layouts")
    args = parser.parse_args()

    catalog_path = pathlib.Path(args.catalog)
    manifest_path = pathlib.Path(args.manifest)

    catalog = json.loads(catalog_path.read_text(encoding="utf-8"))
    manifest = json.loads(manifest_path.read_text(encoding="utf-8")) if manifest_path.exists() else None

    errors: list[str] = []
    warnings: list[str] = []

    games = catalog.get("games", [])
    disambiguations = catalog.get("disambiguations", {})
    disambig_keys = {norm(k) for k in disambiguations}

    by_id: dict[str, dict] = {}
    for g in games:
        gid = g.get("id")
        if not gid:
            errors.append(f"Game entry missing 'id': {g!r}")
            continue
        if gid in by_id:
            errors.append(f"Duplicate game id: {gid!r}")
            continue
        by_id[gid] = g

        for req in ("name", "family", "solengine"):
            if req not in g:
                errors.append(f"{gid}: missing required field {req!r}")

        status = g.get("solengine", {}).get("status")
        if status not in VALID_STATUSES:
            errors.append(f"{gid}: invalid status {status!r}")
        seed_status = g.get("solengine", {}).get("seed_status")
        if status in ACTIVE_IMPLEMENTED:
            if seed_status not in VALID_SEED_STATUSES:
                errors.append(f"{gid}: invalid seed_status {seed_status!r} for active game")
        elif seed_status is not None and seed_status not in VALID_SEED_STATUSES:
            errors.append(f"{gid}: invalid seed_status {seed_status!r}")
        layout_style = g.get("layout_style")
        if layout_style is not None and layout_style not in VALID_LAYOUT_STYLES:
            errors.append(f"{gid}: invalid layout_style {layout_style!r}")
        layout_status = g.get("solengine", {}).get("layout_status")
        if status in ACTIVE_IMPLEMENTED:
            if layout_status not in VALID_LAYOUT_STATUSES:
                errors.append(f"{gid}: invalid layout_status {layout_status!r} for active game")
        elif layout_status is not None and layout_status not in VALID_LAYOUT_STATUSES:
            errors.append(f"{gid}: invalid layout_status {layout_status!r}")

    # Validate superseded_by and related links
    for gid, g in by_id.items():
        sol = g.get("solengine", {})
        status = sol.get("status")
        if status == "superseded":
            target = sol.get("superseded_by")
            if not target:
                errors.append(f"{gid}: superseded entry missing 'superseded_by'")
            elif target not in by_id:
                errors.append(f"{gid}: superseded_by {target!r} not found in catalog")
            elif by_id[target].get("solengine", {}).get("status") == "superseded":
                errors.append(f"{gid}: superseded_by {target!r} is itself superseded")

        for rel in g.get("related", []):
            rid = rel.get("id")
            rkind = rel.get("kind")
            if not rid or rid not in by_id:
                warnings.append(f"{gid}: related target {rid!r} not found in catalog")
            if rkind and rkind not in VALID_KINDS:
                errors.append(f"{gid}: invalid related kind {rkind!r}")

    # Validate disambiguations
    for raw_key, entries in disambiguations.items():
        if raw_key != norm(raw_key):
            warnings.append(f"disambiguations key {raw_key!r} should be lowercase normalized ({norm(raw_key)!r})")
        for item in entries:
            tid = item.get("id")
            kind = item.get("kind")
            if not tid or tid not in by_id:
                warnings.append(f"disambiguations[{raw_key!r}]: target id {tid!r} not found in catalog")
            if kind not in VALID_KINDS:
                errors.append(f"disambiguations[{raw_key!r}]: invalid kind {kind!r}")

    # Validate bibliography citation keys against docs/games/REFERENCES.md
    refs_path = catalog_path.parent / "REFERENCES.md"
    if refs_path.exists():
        defined_ref_keys = set(
            re.findall(r"\*\*`\[([A-Za-z0-9_]+)\]`\*\*", refs_path.read_text(encoding="utf-8", errors="ignore"))
        )
        for gid, g in by_id.items():
            for rk in g.get("references", []) or []:
                if rk not in defined_ref_keys:
                    errors.append(f"{gid}: reference key {rk!r} is not defined in docs/games/REFERENCES.md")
        doc_ref_re = re.compile(r"`\[([A-Za-z][A-Za-z0-9_]+)\]`")
        for md_path in sorted(catalog_path.parent.rglob("*.md")):
            if md_path.name in ("REFERENCES.md", "_TEMPLATE.md"):
                continue
            txt = md_path.read_text(encoding="utf-8", errors="ignore")
            for rk in sorted(set(doc_ref_re.findall(txt))):
                if rk not in defined_ref_keys:
                    rel_md = md_path.relative_to(catalog_path.parent).as_posix()
                    errors.append(f"doc {rel_md}: citation key `[{rk}]` is not defined in docs/games/REFERENCES.md")

    # Manifest sync check
    if manifest is not None:
        m_by_id = {g["id"]: g for g in manifest.get("games", [])}
        m_ids = set(m_by_id.keys())
        c_impl_ids = {gid for gid, g in by_id.items() if g.get("solengine", {}).get("status") in ACTIVE_IMPLEMENTED}
        missing_in_catalog = sorted(m_ids - c_impl_ids)
        missing_in_manifest = sorted(c_impl_ids - m_ids)
        for gid in missing_in_catalog:
            errors.append(f"Manifest game {gid!r} is missing (or not active) in catalog.json")
        for gid in missing_in_manifest:
            errors.append(f"Catalog active game {gid!r} is missing from games/manifest.json")

        # Verify eatscript paths in catalog.json and doc frontmatter match manifest.json and exist on disk
        docs_root = catalog_path.parent
        repo_root = docs_root.parent.parent

        # Parse games/*.eats once to inspect each game's layout & on_layout hook
        eats_layout_info: dict[str, tuple[str | None, bool]] = {}
        game_def_re = re.compile(r'sol\.define_game\s*\(\s*\{(.*?)\n\}\s*\)', re.S)
        id_re = re.compile(r'\bid\s*:\s*"([^"]+)"')
        layout_re = re.compile(r'\blayout\s*:\s*"([^"]+)"')
        on_layout_re = re.compile(r'\bon_layout\s*:')
        for eats_path in sorted((repo_root / "games").glob("*.eats")):
            etxt = eats_path.read_text(encoding="utf-8", errors="ignore")
            for m in game_def_re.finditer(etxt):
                body = m.group(1)
                im = id_re.search(body)
                if not im:
                    continue
                lm = layout_re.search(body)
                eats_layout_info[im.group(1)] = (
                    lm.group(1) if lm else None,
                    bool(on_layout_re.search(body)),
                )

        for gid in sorted(c_impl_ids & m_ids):
            sol = by_id[gid].get("solengine", {})
            expected_eats = f"games/{m_by_id[gid]['file']}"
            cat_eats = sol.get("eatscript")
            if cat_eats != expected_eats:
                errors.append(f"{gid}: catalog eatscript is {cat_eats!r}, expected {expected_eats!r} (from games/manifest.json)")
            elif not (repo_root / cat_eats).exists():
                errors.append(f"{gid}: catalog eatscript {cat_eats!r} does not exist on disk")

            # Cross-check authentic non-columnar layouts against .eats on_layout / native layout
            lstyle = by_id[gid].get("layout_style")
            lstatus = sol.get("layout_status")
            if lstatus == "authentic" and lstyle in NON_COLUMN_STYLES and gid in eats_layout_info:
                eats_layout, has_on_layout = eats_layout_info[gid]
                if eats_layout == "columns" and not has_on_layout:
                    warnings.append(
                        f"{gid}: layout_status='authentic' with layout_style={lstyle!r}, "
                        f"but {cat_eats} uses layout='columns' with no on_layout hook"
                    )

            doc_rel = sol.get("doc")
            if doc_rel:
                doc_path = docs_root / doc_rel
                if not doc_path.exists():
                    errors.append(f"{gid}: doc file {doc_rel!r} does not exist")
                else:
                    txt = doc_path.read_text(encoding="utf-8", errors="ignore")
                    fm_match = re.search(r'^eatscript:\s*([^\r\n]+)', txt, re.M)
                    if fm_match:
                        fm_rel = fm_match.group(1).strip(' "\'')
                        resolved = (doc_path.parent / fm_rel).resolve()
                        if not resolved.exists():
                            errors.append(f"{gid}: doc {doc_rel} frontmatter eatscript {fm_rel!r} does not exist")
                        elif resolved.name != m_by_id[gid]["file"]:
                            errors.append(
                                f"{gid}: doc {doc_rel} frontmatter eatscript {fm_rel!r} does not match manifest file {m_by_id[gid]['file']!r}"
                            )

        # Building games must declare empty_tableau explicitly so Show Me hints & rule badges never guess wrong
        valid_empty_tableau = {"any", "king", "none", "auto", "custom"}
        for gid, mg in sorted(m_by_id.items()):
            mech = mg.get("mechanic") or "building"
            et = mg.get("empty_tableau")
            if mech == "building" and not et:
                warnings.append(
                    f"{gid} ({mg.get('file')}): mechanic='building' is missing explicit empty_tableau"
                )
            elif et and et not in valid_empty_tableau:
                errors.append(
                    f"{gid} ({mg.get('file')}): invalid empty_tableau {et!r} (expected one of {sorted(valid_empty_tableau)})"
                )

    # Name/alias collision & hygiene check (active games only)
    label_hits: dict[str, list[tuple[str, str]]] = defaultdict(list)
    for gid, g in by_id.items():
        status = g.get("solengine", {}).get("status")
        if status == "superseded":
            continue
        name = g.get("name", "")
        n_name = norm(name)
        if n_name:
            label_hits[n_name].append((gid, "canonical_name"))

        seen_aliases = set()
        for alias in g.get("aliases", []):
            n_alias = norm(alias)
            if not n_alias:
                warnings.append(f"{gid}: empty alias")
                continue
            if n_alias == n_name:
                errors.append(f"{gid}: alias {alias!r} duplicates canonical name")
            if n_alias in seen_aliases:
                errors.append(f"{gid}: duplicate alias {alias!r}")
            seen_aliases.add(n_alias)
            if QUALIFIER_RE.search(alias):
                warnings.append(f"{gid}: alias {alias!r} contains a qualifier; move to 'related'")
            label_hits[n_alias].append((gid, "alias"))

    for label, hits in sorted(label_hits.items()):
        distinct_ids = {gid for gid, _ in hits}
        if len(distinct_ids) > 1 and label not in disambig_keys:
            errors.append(
                f"Unregistered name/alias collision {label!r}: {hits} "
                f"(resolve alias or add to 'disambiguations')"
            )

    # Stats check
    statuses = Counter(g.get("solengine", {}).get("status") for g in by_id.values())
    expected_stats = {
        "implemented": sum(statuses[s] for s in ACTIVE_IMPLEMENTED),
        "documented": statuses["documented"],
        "superseded": statuses["superseded"],
        "planned": statuses["planned"],
    }
    actual_stats = catalog.get("stats", {})
    for k, v in expected_stats.items():
        if actual_stats.get(k) != v:
            errors.append(f"stats.{k} is {actual_stats.get(k)!r}, expected {v}")

    # Report
    print(f"Catalog entries: {len(by_id)}  |  Stats: {expected_stats}")
    eras = Counter(g.get("era") for g in by_id.values() if g.get("era"))
    if eras:
        print("Eras:", dict(eras.most_common()))
    comps = Counter(c for g in by_id.values() for c in g.get("compilations", []))
    if comps:
        print("Compilations:", dict(comps.most_common()))
    seed_counts = Counter(
        g.get("solengine", {}).get("seed_status")
        for g in by_id.values()
        if g.get("solengine", {}).get("status") in ACTIVE_IMPLEMENTED
    )
    if seed_counts:
        print("Seed status (active):", dict(seed_counts.most_common()))
    layout_counts = Counter(
        g.get("solengine", {}).get("layout_status")
        for g in by_id.values()
        if g.get("solengine", {}).get("status") in ACTIVE_IMPLEMENTED
    )
    if layout_counts:
        print("Layout status (active):", dict(layout_counts.most_common()))

    if args.todo:
        missing_docs = sorted(
            (g["family"], gid, g["name"])
            for gid, g in by_id.items()
            if g.get("solengine", {}).get("status") in ACTIVE_IMPLEMENTED
            and not g.get("solengine", {}).get("doc")
        )
        placeholder_seeds = sorted(
            (g["family"], gid, g["name"])
            for gid, g in by_id.items()
            if g.get("solengine", {}).get("status") in ACTIVE_IMPLEMENTED
            and g.get("solengine", {}).get("seed_status") == "placeholder"
        )
        unverified_seeds = sorted(
            (g["family"], gid, g["name"])
            for gid, g in by_id.items()
            if g.get("solengine", {}).get("status") in ACTIVE_IMPLEMENTED
            and g.get("solengine", {}).get("seed_status") == "unverified"
        )
        needs_custom_layouts = sorted(
            (g["family"], gid, g["name"], g.get("layout_style"))
            for gid, g in by_id.items()
            if g.get("solengine", {}).get("status") in ACTIVE_IMPLEMENTED
            and g.get("solengine", {}).get("layout_status") == "needs_custom_layout"
        )
        unverified_layouts = sorted(
            (g["family"], gid, g["name"])
            for gid, g in by_id.items()
            if g.get("solengine", {}).get("status") in ACTIVE_IMPLEMENTED
            and g.get("solengine", {}).get("layout_status") == "unverified"
        )
        print(f"\n--- TODO Backlog ---")
        print(f"Missing docs ({len(missing_docs)}):")
        for fam, gid, name in missing_docs:
            print(f"  [{fam}] {gid} ({name})")
        print(f"\nPlaceholder seeds needing solcli ({len(placeholder_seeds)}):")
        for fam, gid, name in placeholder_seeds:
            print(f"  [{fam}] {gid} ({name})")
        if args.all_seeds:
            print(f"\nLegacy unverified seeds ({len(unverified_seeds)}):")
            for fam, gid, name in unverified_seeds:
                print(f"  [{fam}] {gid} ({name})")
        else:
            print(f"\n(Plus {len(unverified_seeds)} legacy 'unverified' seeds — pass --all-seeds to list)")
        print(f"\nNeeds custom layout ({len(needs_custom_layouts)}):")
        for fam, gid, name, lstyle in needs_custom_layouts:
            print(f"  [{fam}] {gid} ({name}) [{lstyle or 'unspecified'}]")
        if args.all_layouts:
            print(f"\nUnverified layouts ({len(unverified_layouts)}):")
            for fam, gid, name in unverified_layouts:
                print(f"  [{fam}] {gid} ({name})")
        else:
            print(f"\n(Plus {len(unverified_layouts)} 'unverified' layouts — pass --all-layouts to list)")

    if warnings:
        print(f"\nWarnings ({len(warnings)}):")
        for w in warnings:
            print(f"  WARN: {w}")
    if errors:
        print(f"\nErrors ({len(errors)}):")
        for e in errors:
            print(f"  ERR:  {e}")

    if errors or (args.strict and warnings):
        return 1
    print("\nOK: catalog validation passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())

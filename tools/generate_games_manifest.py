#!/usr/bin/env python3
"""
Generate games/manifest.json (and mirror to web/games/manifest.json if present)
so SolEngine Desktop and Web builds can populate the Game Browser in O(1) RAM
without eagerly parsing all .eats files at startup.
"""
import glob
import json
import os
import pathlib
import re
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from render_layout_svg import try_generate_il1


def parse_eats_value(raw: str):
    raw = raw.strip()
    if raw == "True":
        return True
    if raw == "False":
        return False
    if raw.startswith('"') and raw.endswith('"'):
        return json.loads(raw)
    if raw.startswith('[') and raw.endswith(']'):
        inner = raw[1:-1].strip()
        if not inner:
            return []
        items = []
        for part in inner.split(','):
            part = part.strip()
            if not part:
                continue
            items.append(parse_eats_value(part))
        return items
    try:
        return int(raw)
    except ValueError:
        try:
            return float(raw)
        except ValueError:
            return raw


STRING_KEYS = [
    "id", "name", "family", "category", "mechanic", "visibility", "layout",
    "tableau_build", "empty_tableau", "move_group", "foundation_mode",
    "auto_refill_tableau", "ribbon_rule", "description", "stock_deal_mode", "deck", "default_deck",
    "theme", "default_theme", "postfx", "ambience", "sound_pack", "preset",
    "series_id", "series_name", "inventor", "author",
]
INT_KEYS = [
    "decks", "deck_cards", "suit_count", "jokers", "grid_cols",
    "tableaus", "foundations", "freecells", "stock_deal_count",
    "max_redeals", "demo_seed", "series_order",
    "skill_level", "win_chance", "popularity",
]
BOOL_KEYS = [
    "wrap_ranks", "king_dead_end", "exclude_red_royals",
    "supports_solver", "prefer_curated_solvable", "dynamic_layout",
    "allow_undo", "tableau_all_face_up", "foundation_starter_card",
]
LIST_KEYS = [
    "tags", "exclude_ranks", "tableau_deal_counts", "demo_seeds", "inventors",
]


def extract_games_from_file(path: str):
    filename = os.path.basename(path)
    with open(path, "r", encoding="utf-8") as f:
        txt = f.read()

    entries = []
    for m in re.finditer(r'sol\.define_game\(\{([\s\S]*?)\n\}\)', txt):
        block = m.group(1)
        # Extract doc.aliases before stripping nested doc: { ... } block
        doc_aliases = []
        m_doc = re.search(r'\bdoc\s*:\s*\{([\s\S]*)', block)
        if m_doc:
            m_al = re.search(r'\baliases\s*:\s*(\[[^\]]*\])', m_doc.group(1))
            if m_al:
                parsed = parse_eats_value(m_al.group(1))
                if isinstance(parsed, list):
                    doc_aliases = [str(a) for a in parsed if isinstance(a, str) and a.strip()]

        # Strip nested doc: { ... } block so key regexes only inspect top-level fields
        top = re.sub(r'\bdoc\s*:\s*\{[\s\S]*', '', block)

        item = {"file": filename}
        if doc_aliases:
            item["aliases"] = doc_aliases

        for k in STRING_KEYS:
            mm = re.search(rf'^\s*{k}\s*:\s*("(?:[^"\\]|\\.)*")', top, re.MULTILINE)
            if mm:
                item[k] = json.loads(mm.group(1))

        for k in INT_KEYS:
            mm = re.search(rf'^\s*{k}\s*:\s*(-?\d+)', top, re.MULTILINE)
            if mm:
                item[k] = int(mm.group(1))

        for k in BOOL_KEYS:
            mm = re.search(rf'^\s*{k}\s*:\s*(True|False)\b', top, re.MULTILINE)
            if mm:
                item[k] = (mm.group(1) == "True")

        for k in LIST_KEYS:
            mm = re.search(rf'^\s*{k}\s*:\s*(\[[^\]]*\])', top, re.MULTILINE)
            if mm:
                item[k] = parse_eats_value(mm.group(1))

        if "id" in item:
            entries.append(item)

    return entries


def load_catalog_enrichment():
    catalog_by_id = {}
    inventors_by_id = {}

    inv_path = os.path.join("docs", "games", "inventors.json")
    if os.path.exists(inv_path):
        with open(inv_path, "r", encoding="utf-8") as f:
            inv_data = json.load(f)
        for inv in inv_data.get("inventors", []):
            inventors_by_id[inv["id"]] = inv

    cat_path = os.path.join("docs", "games", "catalog.json")
    if os.path.exists(cat_path):
        with open(cat_path, "r", encoding="utf-8") as f:
            cat_data = json.load(f)
        for g in cat_data.get("games", []):
            catalog_by_id[g["id"]] = g

    return catalog_by_id, inventors_by_id


def enrich_manifest_entry(item: dict, catalog_by_id: dict, inventors_by_id: dict):
    gid = item.get("id", "")
    cat = catalog_by_id.get(gid, {})

    # Resolve inventors list (explicit .eats override > catalog.json > traditional)
    inv_slugs = item.get("inventors")
    if not inv_slugs:
        single = item.pop("inventor", None) or item.pop("author", None)
        if single:
            inv_slugs = [single]
        else:
            inv_slugs = cat.get("inventors") or ["traditional"]
    else:
        item.pop("inventor", None)
        item.pop("author", None)

    names = []
    sort_keys = []
    for slug in inv_slugs:
        rec = inventors_by_id.get(slug)
        if rec:
            names.append(rec["name"])
            sort_keys.append(rec.get("sort_name") or rec["name"])
        else:
            names.append(str(slug))
            sort_keys.append(str(slug))

    item["inventors"] = inv_slugs
    item["inventor_names"] = names
    item["inventor_sort"] = sort_keys[0] if sort_keys else "zzzz_Traditional"

    if "skill_level" not in item and "skill_level" in cat:
        item["skill_level"] = int(cat["skill_level"])
    if "win_chance" not in item and "win_chance" in cat:
        item["win_chance"] = int(cat["win_chance"])
    if "popularity" not in item and "popularity" in cat:
        item["popularity"] = int(cat["popularity"])
    if "era" not in item and cat.get("era"):
        item["era"] = cat["era"]
    if "year" not in item and cat.get("year") is not None:
        item["year"] = cat["year"]
    if "layout_style" not in item and cat.get("layout_style"):
        item["layout_style"] = cat["layout_style"]

    # Merge aliases from .eats doc.aliases and catalog.json (preserving order, case-insensitive dedup)
    merged_aliases = []
    seen_low = set()
    name_low = str(item.get("name", "")).strip().lower()
    for src in (item.get("aliases") or [], cat.get("aliases") or []):
        for a in src:
            s = str(a).strip()
            if not s:
                continue
            low = s.lower()
            if low == name_low or low in seen_low:
                continue
            seen_low.add(low)
            merged_aliases.append(s)
    if merged_aliases:
        item["aliases"] = merged_aliases
    else:
        item.pop("aliases", None)

    # Game-specific VitePress docs slug (e.g. "sultan/sultan" -> https://solitaireengine.org/docs/games/sultan/sultan)
    sol_meta = cat.get("solengine") or {}
    doc_rel = sol_meta.get("doc")
    if isinstance(doc_rel, str) and doc_rel.strip():
        slug = doc_rel.strip().replace("\\", "/")
        if slug.endswith(".md"):
            slug = slug[:-3]
        item["doc_slug"] = slug


def main():
    catalog_by_id, inventors_by_id = load_catalog_enrichment()

    # Games already rendered accurately by native C++ procedural archetypes in drawGameLayoutIcon()
    def _has_native_icon_archetype(entry: dict) -> bool:
        lay = entry.get("layout", "columns")
        if lay in ("scatter", "sandbox", "radial_clock"):
            return True
        if entry.get("id") in ("archway", "relaxed_archway", "lady_of_the_manor"):
            return True
        if entry.get("ribbon_rule"):
            return True
        if entry.get("family") == "Scoundrel" or entry.get("category") == "RPG":
            return True
        if int(entry.get("tableaus", 7)) <= 1 and int(entry.get("foundations", 4)) <= 1:
            return True
        return False

    games = []
    il1_count = 0
    for path in sorted(glob.glob("games/*.eats")):
        eats_path = pathlib.Path(path)
        for entry in extract_games_from_file(path):
            enrich_manifest_entry(entry, catalog_by_id, inventors_by_id)
            if not _has_native_icon_archetype(entry):
                il1 = try_generate_il1(eats_path, entry["id"])
                if il1:
                    entry["layout_cl1"] = il1
                    il1_count += 1
            games.append(entry)

    manifest = {
        "schema_version": 1,
        "count": len(games),
        "games": games,
    }

    out_path = os.path.join("games", "manifest.json")
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(manifest, f, separators=(",", ":"), ensure_ascii=False)
        f.write("\n")

    size_kb = os.path.getsize(out_path) / 1024.0
    print(f"Generated {out_path}: {len(games)} games ({size_kb:.1f} KB, {il1_count} with compact IL1 icon blueprints)")

    web_games_dir = os.path.join("web", "games")
    if os.path.isdir(web_games_dir):
        shutil.copy2(out_path, os.path.join(web_games_dir, "manifest.json"))
        print(f"Mirrored to {os.path.join(web_games_dir, 'manifest.json')}")


if __name__ == "__main__":
    main()

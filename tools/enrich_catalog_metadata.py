#!/usr/bin/env python3
"""
Enrich docs/games/catalog.json with normalized metadata:
  - inventors: list of inventor slugs referencing docs/games/inventors.json
  - skill_level: 1 (Pure Luck) .. 5 (Pure Skill)
  - win_chance: 1 (Very Low) .. 5 (Very High)
  - popularity: 1 .. 100 curated + consensus score

Idempotent by default (preserves existing manual values unless --force is passed).
"""
import argparse
import json
import os
import re

CATALOG_PATH = os.path.join("docs", "games", "catalog.json")
INVENTORS_PATH = os.path.join("docs", "games", "inventors.json")
MANIFEST_PATH = os.path.join("games", "manifest.json")

# Verified inventor attributions (slugs must exist in docs/games/inventors.json)
EXPLICIT_INVENTORS = {
    "freecell": ["paul_alfille"],
    "bakers_game": ["c_l_baker"],
    "seahaven_towers": ["art_cabral"],
    "tri_peaks": ["robert_hogue"],
    "tri_peaks_infinite": ["robert_hogue", "solengine"],
    "black_hole": ["david_parlett"],
    "black_hole_infinite": ["david_parlett", "solengine"],
    "penguin": ["david_parlett"],
    "curds_and_whey": ["david_parlett"],
    "archway": ["david_parlett"],
    "giza": ["michael_keller"],
    "scoundrel": ["zach_gage", "kurt_bieg"],
    "scoundrel_in_training": ["zach_gage", "kurt_bieg", "solengine"],
    "bowling_solitaire": ["sid_sackson"],
    # Thomas Warfield (Goodsol / Pretty Good Solitaire)
    "ace_of_hearts": ["thomas_warfield"],
    "aces_and_kings": ["thomas_warfield"],
    "acey_and_kingsley": ["thomas_warfield"],
    "alexander_the_great": ["thomas_warfield"],
    "antares": ["thomas_warfield"],
    "arabella": ["thomas_warfield"],
    "bavarian": ["thomas_warfield"],
    "binary_star": ["thomas_warfield"],
    "castle_mount": ["thomas_warfield"],
    "castle_of_indolence": ["thomas_warfield"],
    "challenge_freecell": ["thomas_warfield"],
    "demons_and_thieves": ["thomas_warfield"],
    "deuces_and_queens": ["thomas_warfield"],
    "double_freecell": ["thomas_warfield"],
    "double_pyramid": ["thomas_warfield"],
    "eighty_thieves": ["thomas_warfield"],
    "empress_of_italy": ["thomas_warfield"],
    "gotham": ["thomas_warfield"],
    "inquisitor": ["thomas_warfield"],
    "lady_jane": ["thomas_warfield"],
    "malmaison": ["thomas_warfield"],
    "opus": ["thomas_warfield"],
    "outback": ["thomas_warfield"],
    "quadruple_canfield": ["thomas_warfield"],
    "quadruple_klondike": ["thomas_warfield"],
    "queenie": ["thomas_warfield"],
    "racing_aces": ["thomas_warfield"],
    "rainbow_fan": ["thomas_warfield"],
    "russian_cell": ["thomas_warfield"],
    "scorpion_towers": ["thomas_warfield"],
    "sixty_thieves": ["thomas_warfield"],
    "spider_web": ["thomas_warfield"],
    "spidike": ["thomas_warfield"],
    "super_challenge_freecell": ["thomas_warfield"],
    "trapdoor_spider": ["thomas_warfield"],
    "triple_canfield": ["thomas_warfield"],
    "triple_easthaven": ["thomas_warfield"],
    "triple_freecell": ["thomas_warfield"],
    "triple_klondike": ["thomas_warfield"],
    "triple_scorpion": ["thomas_warfield"],
    "triple_yukon": ["thomas_warfield"],
    "mrs_mop": ["charles_jewell"],
    "cromwell": ["charles_jewell"],
    "rouge_et_noir": ["charles_jewell"],
    "pharaohs": ["bryan_stout"],
    "miss_muffet": ["bill_taylor"],
    "spiderwort": ["boris_sandberg"],
    "will_o_the_wisp": ["albert_morehead", "geoffrey_mott_smith"],
    "easthaven": ["albert_morehead", "geoffrey_mott_smith"],
    "bristol": ["albert_morehead", "geoffrey_mott_smith"],
    "duchess": ["albert_morehead", "geoffrey_mott_smith"],
    "gargantua": ["albert_morehead", "geoffrey_mott_smith"],
    "strategy": ["albert_morehead", "geoffrey_mott_smith"],
    "tournament": ["albert_morehead", "geoffrey_mott_smith"],
    "virginia_reel": ["albert_morehead", "geoffrey_mott_smith"],
    "manx": ["rick_holzgrafe"],
    "skippy": ["lillian_davies", "christa_baran"],
    "wave_motion": ["david_bernazzani"],
    "saratoga_canfield": ["richard_canfield"],
    "canfield": ["richard_canfield"],
    "tam_o_shanter": ["mary_whitmore_jones"],
    "westcliff": ["mary_whitmore_jones"],
    "batsford": ["ernest_bergholt"],
    # SolEngine original / procedural modes
    "solitaire_forge": ["solengine"],
    "free_table": ["solengine"],
    "card_mahjong_infinite": ["solengine"],
    "memory_infinite": ["solengine"],
    "buried_memory": ["solengine"],
    "buried_memory_infinite": ["solengine"],
    "thirteens_infinite": ["solengine"],
}

# Curated popularity scores (1-100) for iconic, classic, and notable games
EXPLICIT_POPULARITY = {
    # Tier 5: Household Icons (90-100)
    "klondike_draw_1": 100,
    "klondike_draw_3": 99,
    "freecell": 98,
    "spider_1_suit": 97,
    "spider_4_suits": 96,
    "spider_2_suits": 95,
    "tri_peaks": 94,
    "pyramid": 92,
    "golf": 91,
    "yukon": 90,
    # Tier 4: Beloved Classics & Modern Hits (75-89)
    "scoundrel": 89,
    "forty_thieves": 88,
    "canfield": 87,
    "bakers_dozen": 86,
    "scorpion": 85,
    "bakers_game": 84,
    "beleaguered_castle": 83,
    "black_hole": 82,
    "eight_off": 81,
    "calculation": 80,
    "seahaven_towers": 79,
    "accordion": 78,
    "russian_solitaire": 78,
    "memory": 77,
    "aces_up": 77,
    "poker_squares": 76,
    "spiderette": 76,
    "klondike_vegas": 76,
    "la_belle_lucie": 75,
    "flower_garden": 75,
    "clock_patience": 75,
    # Tier 3: Well-Known Classics & Fan Favorites (60-74)
    "crescent": 74,
    "gaps": 73,
    "monte_carlo": 72,
    "penguin": 72,
    "cruel": 71,
    "bisley": 71,
    "osmosis": 70,
    "easthaven": 70,
    "giza": 69,
    "wasp": 69,
    "alaska": 68,
    "miss_milligan": 68,
    "bowling_solitaire": 68,
    "tri_peaks_infinite": 67,
    "black_hole_infinite": 67,
    "card_mahjong_infinite": 67,
    "solitaire_forge": 66,
    "free_table": 66,
    "aces_and_kings": 66,
    "simple_simon": 65,
    "mrs_mop": 65,
    "will_o_the_wisp": 65,
    "elevens": 65,
    "thirteens": 64,
    "fourteens": 64,
    "windmill": 64,
    "napoleons_tomb": 64,
    "sultan": 63,
    "terrace": 63,
    "sir_tommy": 63,
    "algerian": 62,
    "alhambra": 62,
    "cribbage_squares": 62,
    "streets_and_alleys": 62,
    "shamrocks": 61,
    "perpetual_motion": 61,
    "saratoga_canfield": 61,
    "tuts_tomb": 61,
    "relaxed_pyramid": 61,
    "rainbow": 60,
    "st_helena": 60,
    "fifty_two_card_pickup": 60,
}

# Explicit skill_level (1=Pure Luck, 2=Mostly Luck, 3=Balanced, 4=Mostly Skill, 5=Pure Skill)
# and win_chance (1=Very Low <10%, 2=Low 10-30%, 3=Medium 30-60%, 4=High 60-85%, 5=Very High >85%)
EXPLICIT_SKILL_WIN = {
    "klondike_draw_1": (3, 4),
    "klondike_draw_3": (3, 3),
    "klondike_vegas": (3, 2),
    "freecell": (5, 5),
    "bakers_game": (5, 4),
    "eight_off": (5, 5),
    "seahaven_towers": (5, 5),
    "penguin": (5, 5),
    "spider_1_suit": (3, 5),
    "spider_2_suits": (4, 4),
    "spider_4_suits": (4, 3),
    "spiderette": (3, 2),
    "will_o_the_wisp": (3, 3),
    "mrs_mop": (5, 4),
    "simple_simon": (5, 4),
    "tri_peaks": (2, 4),
    "tri_peaks_infinite": (2, 4),
    "golf": (3, 3),
    "black_hole": (5, 4),
    "black_hole_infinite": (5, 4),
    "pyramid": (2, 2),
    "relaxed_pyramid": (2, 3),
    "tuts_tomb": (2, 2),
    "giza": (5, 3),
    "yukon": (4, 4),
    "russian_solitaire": (4, 2),
    "alaska": (4, 3),
    "canfield": (2, 2),
    "saratoga_canfield": (2, 1),
    "rainbow": (2, 3),
    "forty_thieves": (4, 1),
    "bakers_dozen": (4, 4),
    "spanish_patience": (4, 5),
    "good_measure": (4, 2),
    "beleaguered_castle": (5, 3),
    "streets_and_alleys": (5, 3),
    "citadel": (5, 4),
    "fortress": (5, 3),
    "bisley": (5, 4),
    "accordion": (5, 1),
    "accordion_32": (5, 2),
    "betrothal": (2, 2),
    "calculation": (5, 4),
    "sir_tommy": (3, 2),
    "strategy": (4, 3),
    "aces_up": (2, 1),
    "perpetual_motion": (2, 2),
    "clock_patience": (1, 1),
    "watch": (1, 1),
    "hit_or_miss": (1, 1),
    "royal_flush": (1, 1),
    "auld_lang_syne": (1, 1),
    "scoundrel": (4, 3),
    "scoundrel_in_training": (3, 4),
    "bowling_solitaire": (4, 4),
    "poker_squares": (4, 4),
    "cribbage_squares": (4, 4),
    "scorpion": (4, 3),
    "wasp": (4, 4),
    "la_belle_lucie": (4, 2),
    "the_fan": (4, 2),
    "cruel": (4, 3),
    "shamrocks": (4, 3),
    "flower_garden": (4, 3),
    "gaps": (4, 3),
    "addiction": (4, 3),
    "osmosis": (2, 3),
    "crescent": (4, 4),
    "monte_carlo": (2, 2),
    "elevens": (2, 2),
    "thirteens": (2, 3),
    "fourteens": (4, 4),
    "block_ten": (2, 2),
    "simple_pairs": (2, 2),
    "nestor": (4, 3),
    "memory": (3, 5),
    "memory_4x4": (3, 5),
    "memory_13x4": (3, 5),
    "memory_infinite": (3, 5),
    "buried_memory": (3, 5),
    "buried_memory_infinite": (3, 5),
    "fifty_two_card_pickup": (1, 5),
    "free_table": (1, 5),
    "solitaire_forge": (3, 4),
    "aces_and_kings": (4, 3),
    "algerian": (4, 3),
    "alhambra": (3, 3),
    "archway": (5, 4),
    "easthaven": (3, 3),
    "miss_milligan": (4, 3),
    "sultan": (2, 2),
    "terrace": (3, 3),
    "windmill": (3, 3),
    "napoleons_tomb": (2, 2),
    "seven_devils": (4, 1),
    "card_mahjong_infinite": (3, 4),
}


def parse_doc_win_rate(doc_rel: str):
    """Attempt to extract a numeric win-rate percentage from the doc's Solvability section."""
    if not doc_rel:
        return None
    full_path = os.path.join("docs", "games", doc_rel)
    if not os.path.exists(full_path):
        return None
    txt = open(full_path, encoding="utf-8").read()
    idx = txt.find("Solvability")
    if idx < 0:
        return None
    chunk = txt[idx:idx + 1200]
    m = re.search(r"~?(\d+(?:\.\d+)?)\s*(?:–|-|to)\s*(\d+(?:\.\d+)?)\s*%", chunk)
    if m:
        return (float(m.group(1)) + float(m.group(2))) / 2.0
    m = re.search(r"~?(\d+(?:\.\d+)?)\s*%", chunk)
    if m:
        return float(m.group(1))
    return None


def win_pct_to_tier(pct: float) -> int:
    if pct < 10.0:
        return 1
    if pct < 30.0:
        return 2
    if pct < 60.0:
        return 3
    if pct < 85.0:
        return 4
    return 5


def infer_skill_and_win(game: dict, manifest_entry: dict):
    gid = game["id"]
    if gid in EXPLICIT_SKILL_WIN:
        return EXPLICIT_SKILL_WIN[gid]

    vis = (game.get("visibility") or manifest_entry.get("visibility") or "half_open").lower()
    if vis == "hidden":
        vis = "closed"
    mech = (game.get("mechanic") or manifest_entry.get("mechanic") or "building").lower()
    tags = set(t.lower() for t in (manifest_entry.get("tags") or []))
    decks = int(game.get("decks") or manifest_entry.get("decks") or 1)
    max_redeals = int(manifest_entry.get("max_redeals") or 0)
    family = (game.get("family") or "").lower()

    # Skill inference (1..5)
    if mech == "sandbox" or family in ("clock", "hit or miss", "auld lang syne", "52 card pickup"):
        skill = 1
    elif "pure_skill" in tags:
        skill = 5
    elif vis == "open":
        if mech in ("building", "sequence") or family in ("freecell", "beleaguered castle", "bisley", "bakers dozen", "baker's dozen", "archway"):
            skill = 5 if ("no_stock" in tags or family in ("freecell", "beleaguered castle", "bisley")) else 4
        elif mech == "clearing":
            skill = 4
        else:
            skill = 4
    elif vis == "closed":
        skill = 3 if mech == "matching" else 1
    else:  # half_open
        if mech in ("pairing", "clearing") and family in ("pyramid", "simple addition", "simple pairs", "aces up", "golf"):
            skill = 2
        elif mech in ("grid_scoring", "rpg"):
            skill = 4
        elif "master" in tags or "strategy" in tags or family in ("forty thieves", "yukon", "spider", "calculation", "algerian", "miss milligan"):
            skill = 4
        elif family in ("canfield", "four seasons", "sultan", "carpet", "osmosis"):
            skill = 2 if ("quick" in tags or max_redeals == 0 and decks == 1) else 3
        else:
            skill = 3

    # Win chance inference (1..5)
    doc_pct = parse_doc_win_rate((game.get("solengine") or {}).get("doc"))
    if doc_pct is not None:
        win = win_pct_to_tier(doc_pct)
    else:
        if "relaxed" in tags:
            win = 4
        elif "master" in tags or family == "forty thieves":
            win = 2
        elif vis == "open":
            win = 4 if family in ("freecell", "baker's dozen") else 3
        elif max_redeals == -1 or max_redeals >= 2:
            win = 3
        elif decks >= 2:
            win = 2
        else:
            win = 3

    return skill, win


def infer_popularity(game: dict, manifest_entry: dict) -> int:
    gid = game["id"]
    if gid in EXPLICIT_POPULARITY:
        return EXPLICIT_POPULARITY[gid]

    score = 32
    compilations = game.get("compilations") or []
    score += min(18, len(compilations) * 6)
    if game.get("wikipedia_url"):
        score += 8
    other_engines = game.get("other_engines") or {}
    score += min(12, len(other_engines) * 4)

    tags = set(t.lower() for t in (manifest_entry.get("tags") or []))
    if "classic" in tags:
        score += 4
    if "infinite" in tags:
        score += 8
    if (game.get("family") or "").lower() in ("klondike", "spider", "freecell", "golf", "yukon", "pyramid", "canfield", "forty thieves"):
        score += 5

    return max(10, min(68, score))


def main():
    parser = argparse.ArgumentParser(description="Enrich docs/games/catalog.json with inventors, skill_level, win_chance, and popularity.")
    parser.add_argument("--force", action="store_true", help="Overwrite existing metadata fields.")
    args = parser.parse_args()

    with open(INVENTORS_PATH, "r", encoding="utf-8") as f:
        inventors_data = json.load(f)
    valid_inventors = {inv["id"] for inv in inventors_data["inventors"]}

    for gid, inv_list in EXPLICIT_INVENTORS.items():
        for slug in inv_list:
            if slug not in valid_inventors:
                raise ValueError(f"Unknown inventor slug '{slug}' for game '{gid}'")

    manifest_by_id = {}
    if os.path.exists(MANIFEST_PATH):
        with open(MANIFEST_PATH, "r", encoding="utf-8") as f:
            mdata = json.load(f)
        for item in mdata.get("games", []):
            manifest_by_id[item["id"]] = item

    with open(CATALOG_PATH, "r", encoding="utf-8") as f:
        catalog = json.load(f)

    updated = 0
    for g in catalog.get("games", []):
        gid = g["id"]
        mentry = manifest_by_id.get(gid, {})

        if args.force or "inventors" not in g:
            g["inventors"] = EXPLICIT_INVENTORS.get(gid, ["traditional"])
            updated += 1

        skill, win = infer_skill_and_win(g, mentry)
        if args.force or "skill_level" not in g:
            g["skill_level"] = skill
        if args.force or "win_chance" not in g:
            g["win_chance"] = win
        if args.force or "popularity" not in g:
            g["popularity"] = infer_popularity(g, mentry)

    with open(CATALOG_PATH, "w", encoding="utf-8") as f:
        json.dump(catalog, f, indent=2, ensure_ascii=False)
        f.write("\n")

    # Summary stats
    active = [g for g in catalog["games"] if g.get("solengine", {}).get("status") in ("documented", "implemented", "solver-tuned")]
    skill_dist = {}
    inv_counts = {}
    for g in active:
        sk = g.get("skill_level", 3)
        skill_dist[sk] = skill_dist.get(sk, 0) + 1
        for slug in g.get("inventors", ["traditional"]):
            inv_counts[slug] = inv_counts.get(slug, 0) + 1

    print(f"Enriched {CATALOG_PATH} ({len(active)} active games, {updated} inventor entries set)")
    print("Skill distribution (1=Pure Luck .. 5=Pure Skill):", dict(sorted(skill_dist.items())))
    named_invs = {k: v for k, v in sorted(inv_counts.items(), key=lambda x: -x[1]) if k != "traditional"}
    print(f"Named/Special inventors ({len(named_invs)}): {named_invs}")
    print(f"Traditional / Folk: {inv_counts.get('traditional', 0)}")


if __name__ == "__main__":
    main()

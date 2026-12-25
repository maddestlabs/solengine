# SolEngine Multi-Source Game Implementation Backlog

> Auto-generated via `python tools/generate_backlog.py` from `docs/games/catalog.json`, `tools/data/solsuite_audit_cache.json`, `tools/data/pysolfc_index.json`, `tools/data/politaire_index.json`, and `tools/data/goodsol_index.json`.
> **Ethics & Clean-Room Policy:**
> - All **362 SolSuite-claimed originals** (`original_solitaire.htm`) are permanently excluded.
> - Contains only bare mechanical metadata and reference links (never copies copyrighted or GPLv3 prose).
> - Always cross-check primary/scholarly sources (Parlett, Morehead & Mott-Smith, Lady Cadogan, Dick, Politaire, Wikipedia) and credit true inventors in `docs/games/inventors.json`.

## Cross-Source Coverage Summary

| Source / Bucket | Count | Notes |
| :--- | :---: | :--- |
| **SolEngine Active Library** | 664 | Canonical implemented games in `catalog.json` |
| **Solver Seeds: Verified** | 590 | Replay-verified solvable seeds via `solcli.exe` |
| **Solver Seeds: Not Applicable** | 31 | Pure-luck / zero-branching / non-solver games (`supports_solver: false`) |
| **Solver Seeds: Needs Refinement** | 44 | Games with `placeholder` / `unverified` seeds or `seed_notes` logged in `catalog.json` |
| **Linked to SolSuite** | 296 | Verified `other_engines.solsuite` links |
| **Linked to PySolFC** | 513 | Verified `other_engines.pysolfc` links |
| **Linked to Politaire** | 373 | Verified `other_engines.politaire` links |
| **SolSuite Originals (Excluded)** | 362 | Permanently blocklisted (`original_solitaire.htm`) |
| **Tier 1A: 3–5 Sources Corroborated** | 0 | Present in SolSuite (non-orig) + ≥2 of PySolFC / Politaire / Wikipedia / Goodsol |
| **Tier 1B: 2 Sources Corroborated (SolSuite + 1)** | 0 | Present in SolSuite (non-orig) + 1 of PySolFC / Politaire / Wikipedia / Goodsol |
| **Tier 1C: Politaire + PySolFC Classics** | 2 | Present in **both** Politaire and PySolFC (2 also in Goodsol!) |
| **Tier 1D: Goodsol + PySolFC Classics** | 0 | Present in **both** Goodsol and PySolFC (not on SolSuite or Politaire) |
| **Tier 2: SolSuite-Only (Uncorroborated)** | 105 | Not in PySolFC, Politaire, Wikipedia, or Goodsol — treat with caution |
| **PySolFC Non-Standard Excluded (name filter)** | 30 | Mahjongg, Tarock, Hanafuda, Ganjifa, Hex A Deck, Matrix, etc. |
| **PySolFC-Only Standard Candidates** | 423 | Unvetted PySolFC titles (verify `French type` before implementing) |

---

## Solver & Seed Refinement Queue (44)

Active games in `docs/games/catalog.json` with `placeholder` / `unverified` seeds or logged `solengine.seed_notes` requiring solver refinement:

| Game | ID | Family | Decks | Seed Status | Eatscript | Solver / Seed Notes |
| :--- | :--- | :--- | :---: | :--- | :--- | :--- |
| **Acey and Kingsley** | `acey_and_kingsley` | Aces and Kings | 2 | `placeholder` | `games/aces_and_kings.eats` | Native Pass 4 solver implemented (suitless dual foundations + 2x13 reserves + stock-refill slots); 0/60 seeds (7.17s) without cross-foundation worrying search. |
| **Reserves** | `reserves` | Alhambra | 2 | `placeholder` | `games/alhambra.eats` | Native Pass 6 Alhambra+Reserves solver (4x12 Reserves + +-1 wrapping Waste + 2 redeals, reaches depth 239+) scanned 60 seeds (9.19s) with 0 wins. |
| **Strata** | `strata` | Baker's Dozen | 2 | `placeholder` | `games/bakers_dozen.eats` | Scripted solver scanned 100 seeds (19.5s) with 0 wins; 2-deck 8x13 open tableau with 2 shuffled redeals exceeds Eatscript VM move depth/state budget. |
| **Great Wheel** | `great_wheel` | Calculation | 2 | `placeholder` | `games/calculation.eats` | Zero-heap native solver ran 10,000 seeds (4.84s) with 0 wins; 0-redeal single-pass Stock with no tableau building until Stock empties has <0.01% natural win rate. |
| **Greater Wheel** | `greater_wheel` | Calculation | 4 | `placeholder` | `games/calculation.eats` | Blocker: 4-deck (192-card, Kings excluded) odd/even +2 wheel running in Eatscript VM; shares native Great Wheel solver with Great Wheel. |
| **Little Gate** | `little_gate` | Canfield | 1 | `placeholder` | `games/canfield.eats` | Native Pass 6 Canfield+GatePosts solver scanned 300 seeds (21.61s, ~45ms/seed) with 0 wins; 4-rail 0-redeal Canfield has <0.3% win rate. |
| **Dutch Solitaire** | `dutch_solitaire` | Carpet | 2 | `placeholder` | `games/carpet.eats` | Native Pass 6 solver (5 Ace +-1 Foundations + 6 +-1 Tableau piles, reaches depth 167+) scanned 60 seeds (10.33s) with 0 wins; 2-deck +-1 oscillation branching. |
| **Dover** | `dover` | Fan | 2 | `placeholder` | `games/fan.eats` | Native Pass 5 solver implemented (dynamic-base wrapping Bristol + 3 Waste piles); 0/60 seeds (24.76s) due to 2-deck 0-redeal branching. |
| **Gloucestershire** | `gloucestershire` | Flower Garden | 2 | `placeholder` | `games/flower_garden.eats` | Native Pass 4 solver implemented (4x26 double suit foundations + 8 staircase alt-color wrap + 52-card Bouquet LIFO); 0/300 seeds (0.57s) due to extreme single-card LIFO staircase deadlock rate. |
| **Blind Patience** | `blind_patience` | Forty Thieves | 2 | `placeholder` | `games/forty_thieves.eats` | Blocker: 2-deck face-down tableau with manual click-to-flip; solver needs explicit flip-face-down action support. |
| **Crossroads** | `crossroads` | Forty Thieves | 4 | `placeholder` | `games/forty_thieves.eats` | Whitelisted in solcli checkTableauFaceUpOrder; native 4-deck 16-foundation solver scanned 60 seeds (19.37s) with 0 wins (208-card 0-redeal single-card branching). |
| **Double Fives** | `double_fives` | Forty Thieves | 2 | `placeholder` | `games/forty_thieves.eats` | Blocker: 2-deck 5-card Pass 1 draw hand + Draw-1 redeal running in Eatscript VM (stock_deal_mode=custom); needs native 5-card hand solver. |
| **Double Rail** | `double_rail` | Forty Thieves | 2 | `placeholder` | `games/forty_thieves.eats` | Dedicated native anti-churn solver ran 2,760 seeds (185ms/seed) with 0 wins; 2-deck 5-col 99-stock 0-redeal has 203+ min move depth and ultra-low natural win rate. |
| **Eighty Thieves** | `eighty_thieves` | Forty Thieves | 4 | `placeholder` | `games/forty_thieves.eats` | Solver blocker: 4-deck (208-card) 10x8 single-card same-suit Forty Thieves with 128-card single-pass Stock; 60 seeds @ 65k + 120 seeds @ 120k = 0 wins. |
| **Interchange** | `interchange` | Forty Thieves | 2 | `placeholder` | `games/forty_thieves.eats` | Native generic solver scanned 750 seeds (77.8s) with 0 wins; 2-deck 7x7 alternating face-up/face-down same-suit Kings-only 0-redeal has <0.5% natural win rate. |
| **Jacks in the Box** | `jacks_in_the_box` | Forty Thieves | 2 | `placeholder` | `games/forty_thieves.eats` | Native generic solver scanned 250 seeds (35.0s) with 0 wins; 2-deck 6-col same-suit single-card 90-stock 0-redeal with 4 Free Cells has very low natural win rate. |
| **Malmaison** | `malmaison` | Forty Thieves | 4 | `placeholder` | `games/forty_thieves.eats` | Solver blocker: 4-deck (208-card) 10x8 same-suit Forty Thieves with 128-card single-pass Stock (~0.1% win rate); 60 seeds @ 65k + 120 seeds @ 120k = 0 wins. |
| **Pitt the Younger** | `pitt_the_younger` | Forty Thieves | 2 | `placeholder` | `games/forty_thieves.eats` | Native Pass 5 solver implemented (Churchill King-seq skip row-deal + 11-card Devil Reserve); 0/60 seeds (27.85s) due to 2-deck 0-redeal difficulty. |
| **Roosevelt** | `roosevelt` | Forty Thieves | 2 | `placeholder` | `games/forty_thieves.eats` | Native generic solver scanned 750 seeds (103.3s) with 0 wins; 2-deck 7x4 single-card alt-color 76-stock 0-redeal has ultra-low natural win rate. |
| **Triple Rail** | `triple_rail` | Forty Thieves | 3 | `placeholder` | `games/forty_thieves.eats` | Blocker: 3-deck 9-col 147-stock 0-redeal Triple Rail (0/3 in 15.8s); 290+ min move depth and ultra-low natural win rate (same class as Double Rail). |
| **Waterloo** | `waterloo` | Forty Thieves | 2 | `placeholder` | `games/forty_thieves.eats` | Native generic solver scanned 200 seeds (65k states, 32.5s) and 120 seeds (120k states, 32.5s) with 0 wins; 2-deck 6-column 98-stock 0-redeal any-suit building has 200+ move depth and high branching. |
| **Robert** | `robert` | Golf | 1 | `placeholder` | `games/golf.eats` | Zero-heap native solver (3.3M states/sec) ran 36,000 seeds with 0 wins; 1-foundation +-1 wrap in 3 passes through a single waste pile has <0.003% natural win rate. |
| **British Canister** | `british_canister` | Klondike | 1 | `placeholder` | `games/klondike.eats` | Native generic solver scanned 15,000 seeds (12.9s) with 0 wins; 1890s single-card alt-color Kings-only 0-cell 0-stock rules have <0.007% natural win rate. |
| **Quadruple Klondike** | `quadruple_klondike` | Klondike | 4 | `verified` | `games/klondike.eats` | 3/3 replay-verified solvable seeds [1, 13, 29] via solcli.exe (3.25s). |
| **Three Up** | `three_up` | Picture Gallery | 3 | `placeholder` | `games/picture_gallery.eats` | Blocker: 3-deck 3x12 Virginia Reel (144 cards) running in Eatscript VM; needs native Virginia Reel / Picture Gallery solver. |
| **Pyramid Dozen** | `pyramid_dozen` | Pyramid | 1 | `placeholder` | `games/pyramid.eats` | Native Sum-12 + Q+K Pyramid solver scanned 2,000 seeds (2.83s) with 0 wins; 28-card no-stock pyramid requires exact rank parity across all 7 pair groups (<0.01% natural win rate). |
| **Foursome** | `foursome` | Simple Pairs | 1 | `placeholder` | `games/simple_pairs.eats` | Native Pass 6 Quartets solver (4 FreeCells auto-clearing 4-of-a-kind + row-deal 6) scanned 60 seeds (18.32s) with 0 wins; bidirectional alt-color branching. |
| **Boudoir** | `boudoir` | Sir Tommy | 2 | `placeholder` | `games/sir_tommy.eats` | Zero-heap native solver (Pass 7) scanned 2,000 seeds (6.46s) with 0 wins; 100-card Draw-1 (2 redeals) with 0 tableau piles has <0.05% natural win rate. |
| **Idle Aces** | `idle_aces` | Sir Tommy | 2 | `placeholder` | `games/sir_tommy.eats` | Zero-heap native solver ran 5,000 seeds (57.2s) with 0 wins; completing 8 simultaneous 11-12-card same-suit sequences in 3 Stock passes with 0 tableau piles has an ultra-low natural win rate (<0.02%). |
| **Knotty Nines** | `knotty_nines` | Sir Tommy | 1 | `placeholder` | `games/sir_tommy.eats` | Zero-heap native solver (Pass 7) scanned 5,000 seeds (12.50s) with 0 wins; 9-pile single-card Trusty Twelve has <0.02% natural win rate. |
| **Mutual Acquaintance** | `mutual_acquaintance` | Sir Tommy | 2 | `placeholder` | `games/sir_tommy.eats` | Blocker: 2-deck dual-foundation (4 Aces up + 4 Kings down) Acquaintance; needs native dual-updown rank foundation support. |
| **Toni** | `toni` | Sir Tommy | 2 | `placeholder` | `games/sir_tommy.eats` | Blocker: 2-deck dual-foundation transferable T-formation patience (0/3 in 0.12s); needs native dual-updown transferable foundation support. |
| **Long Tail** | `long_tail` | Spider | 1 | `placeholder` | `games/spider.eats` | Native Pass 6 Spider+Reserve solver (single-card pick on anyDropPile 11) scanned 60 seeds (12.30s) with 0 wins; 5-col 1-deck Spider branching. |
| **Trapdoor Spider** | `trapdoor_spider` | Spider | 2 | `placeholder` | `games/spider.eats` | Native Pass 5 solver implemented (Spider + 10 Trapdoor Reserves dump-and-deal); 0/60 seeds (26.72s) due to 2-deck Spider branching. |
| **Admiral's Patience** | `admirals_patience` | Terrace | 4 | `placeholder` | `games/terrace.eats` | Blocker: 4-deck (208-card) Terrace/General's Patience running in Eatscript VM; shares 4-deck native Terrace solver with Empress of Italy. |
| **Bastille Day** | `bastille_day` | Terrace | 2 | `placeholder` | `games/terrace.eats` | Blocker: 2-deck Bastille + 9-card Reserve; native solver needs Reserve/Bastille zones 18..19 in reserveMask and Bastille auto-unlock support. |
| **Empress of Italy** | `empress_of_italy` | Terrace | 4 | `placeholder` | `games/terrace.eats` | Solver blocker: 4-deck (208-card, 177-card Stock) Terrace currently falls back to Eatscript VM; 60 seeds @ 65k = 0 wins (needs 4-deck native Terrace solver). |
| **Madame** | `madame` | Terrace | 3 | `placeholder` | `games/terrace.eats` | Blocker: 3-deck (156-card) Terrace running in Eatscript VM; shares multi-deck native Terrace solver with Empress of Italy and Admiral's Patience. |
| **Double Russian** | `double_russian` | Yukon | 2 | `placeholder` | `games/yukon.eats` | Native generic solver exhausted 2,000 seeds (34.2s) with 0 wins; 2-deck 10-column same-suit free-stack with 45 hidden cards has <0.05% natural win rate. |
| **Double Yukon** | `double_yukon` | Yukon | 2 | `placeholder` | `games/yukon.eats` | Native generic solver scanned 150 seeds (120k states, 23.8s) and 60 seeds (250k states, 33.0s) with 0 wins; 2-deck 10-column free-stack branching (~80-120 moves/state) saturates state budget before reaching 104 foundation cards. |
| **Outback** | `outback` | Yukon | 2 | `placeholder` | `games/yukon.eats` | Solver blocker: 2-deck 8x7 open same-suit Yukon-move Australian Patience with 48-card single-pass Stock; 60 seeds @ 65k = 0 wins (high free-stack branching). |
| **Quadruple Yukon** | `quadruple_yukon` | Yukon | 4 | `placeholder` | `games/yukon.eats` | Blocker: 4-deck 16-column Yukon free-stack branching (0/3 within budget); needs multi-deck Yukon solver heuristics. |
| **Triple Russian** | `triple_russian` | Yukon | 3 | `placeholder` | `games/yukon.eats` | Blocker: 3-deck 13-column same-suit Russian Solitaire free-stack branching (0/3 within budget); needs multi-deck Yukon solver heuristics. |
| **Triple Yukon** | `triple_yukon` | Yukon | 3 | `placeholder` | `games/yukon.eats` | Blocker: 3-deck 13-column Yukon free-stack branching (0/3 within budget); needs multi-deck Yukon solver heuristics. |

---

## Tier 1A: 3–4 Source Corroborated Classics (0)

Verified across **3 or 4** independent sources (SolSuite non-original + PySolFC / Politaire / Wikipedia). Highest-priority classic candidates:

| Game | Family | Decks | Redeals | Sources | Bare Mechanical Summary |
| :--- | :--- | :---: | :---: | :--- | :--- |

---

## Tier 1C: Politaire + PySolFC Classics (2)

Corroborated by **both** Politaire and PySolFC (absent from SolSuite's non-original list), annotated with Goodsol PGS overlap:

| Game | Politaire | PySolFC | Goodsol |
| :--- | :---: | :---: | :---: |
| **Klondike** | [Rules](https://politaire.com/help/klondike) | [Rules](https://pysolfc.sourceforge.io/doc/rules/klondike.html) | [Rules](https://goodsol.com/games/klondike.html) |
| **Spider** | [Rules](https://politaire.com/help/spider) | [Rules](https://pysolfc.sourceforge.io/doc/rules/spider.html) | [Rules](https://goodsol.com/games/spider.html) |

---

## Full Vetted SolSuite Non-Original Backlog by Family (105 Games)

| Family Bucket | Total | 3/3 Sources | 2/3 Sources |
| :--- | :---: | :---: | :---: |
| **Two-Deck** | 41 | 0 | 0 |
| **Puzzle / Memory / Non-Builders** | 9 | 0 | 0 |
| **Klondike** | 7 | 0 | 0 |
| **One-Deck** | 7 | 0 | 0 |
| **Spider** | 7 | 0 | 0 |
| **Adding / Pairing / Mathematical** | 6 | 0 | 0 |
| **Simple** | 6 | 0 | 0 |
| **Forty Thieves** | 3 | 0 | 0 |
| **Other / Unclassified** | 3 | 0 | 0 |
| **Beleaguered Castle** | 2 | 0 | 0 |
| **Canfield** | 2 | 0 | 0 |
| **Fan** | 2 | 0 | 0 |
| **Row / Accordion** | 2 | 0 | 0 |
| **Sir Tommy** | 2 | 0 | 0 |
| **Yukon** | 2 | 0 | 0 |
| **Baker's Dozen** | 1 | 0 | 0 |
| **Four Seasons** | 1 | 0 | 0 |
| **Sly Fox** | 1 | 0 | 0 |
| **Three-Deck** | 1 | 0 | 0 |

### Two-Deck (41)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Above and Below | 2 | 1 | [Rules](https://www.solsuite.com/games/above_and_below.htm) | — | — | — | — | F:8 suit · T:4 up_or_down suit · S:1_to_waste · W:1 |
| Alternation Easy | 2 | 0 | [Rules](https://www.solsuite.com/games/alternation_easy.htm) | — | — | — | — | F:8 up suit empty:any · T:7 x7 down alt_color · S:1_to_waste · W:1 |
| Build by Twos | 2 | 0 | [Rules](https://www.solsuite.com/games/build_by_twos.htm) | — | — | — | — | F:alt_color · R:down suit empty:auto · S:1_to_waste · W:1 |
| Castor and Pollux | 2 | 1 | [Rules](https://www.solsuite.com/games/castor_and_pollux.htm) | — | — | — | — | — |
| Class Day | 2 | 1 | [Rules](https://www.solsuite.com/games/class_day.htm) | — | — | — | — | F:4 down suit · T:4 up suit empty:any · S:1_to_waste · W:1 |
| Dewey's Victory | 2 | 0 | [Rules](https://www.solsuite.com/games/dewey_s_victory.htm) | — | — | — | — | F:8 up suit · T:12 down suit empty:any · S:to_tableau |
| Eight Knights | 2 | 2 | [Rules](https://www.solsuite.com/games/eight_knights.htm) | — | — | — | — | F:12 alt_color · S:1_to_waste · W:1 |
| Felicity | 2 | 1 | [Rules](https://www.solsuite.com/games/felicity.htm) | — | — | — | — | F:alt_color · R:down suit empty:auto · S:1_to_waste · W:1 |
| Follow the King | 2 | 1 | [Rules](https://www.solsuite.com/games/follow_the_king.htm) | — | — | — | — | F:8 down suit · T:12 up suit · S:1_to_waste · W:1 |
| Four Weddings | 2 | 3 | [Rules](https://www.solsuite.com/games/four_weddings.htm) | — | — | — | — | R:suit · S:1_to_waste · W:1 |
| Frame | 2 | 0 | [Rules](https://www.solsuite.com/games/frame.htm) | — | — | — | — | F:4 up+down suit · T:3 up_or_down suit empty:any · S:1_to_waste · W:1 |
| Gemini | 2 | 1 | [Rules](https://www.solsuite.com/games/gemini.htm) | — | — | — | — | — |
| Half and Half | 2 | 2 | [Rules](https://www.solsuite.com/games/half_and_half.htm) | — | — | — | — | F:8 down suit · R:4 x13 · S:1_to_waste · W:1 |
| Honors | 2 | 0 | [Rules](https://www.solsuite.com/games/honors.htm) | — | — | — | — | F:suit · R:1 · S:1_to_waste · W:1 |
| Kings' Parade | 2 | 2 | [Rules](https://www.solsuite.com/games/kings_parade.htm) | — | — | — | — | F:8 up suit · T:8 empty:none · S:to_tableau |
| Knaves | 2 | 1 | [Rules](https://www.solsuite.com/games/knaves.htm) | — | — | — | — | — |
| Knaves' Dial | 2 | 1 | [Rules](https://www.solsuite.com/games/knaves_dial.htm) | — | — | — | — | F:12 alt_color · S:1_to_waste · W:1 |
| Knights' Parade | 2 | 1 | [Rules](https://www.solsuite.com/games/knights_parade.htm) | — | — | — | — | — |
| Lanes Two Decks | 2 | 1 | [Rules](https://www.solsuite.com/games/lanes_two_decks.htm) | — | — | — | — | T:10 down alt_color · S:1_to_waste · W:1 |
| Legitimist | 2 | 1 | [Rules](https://www.solsuite.com/games/legitimist.htm) | — | — | — | — | — |
| Louisa | 2 | 3 | [Rules](https://www.solsuite.com/games/louisa.htm) | — | — | — | — | — |
| Magic Carpet | 2 | 2 | [Rules](https://www.solsuite.com/games/magic_carpet.htm) | — | — | — | — | F:8 up+down suit · T:up_or_down suit empty:none · S:1_to_waste · W:1 |
| Napoleon's Retreat | 2 | 0 | [Rules](https://www.solsuite.com/games/napoleon_s_retreat.htm) | — | — | — | — | F:8 up suit · T:12 down suit empty:any · S:1_to_waste · W:1 |
| Neverland | 2 | 0 | [Rules](https://www.solsuite.com/games/neverland.htm) | — | — | — | — | F:8 up+down alt_color · S:1_to_waste · W:1 |
| Open Crescent | 2 | 3 | [Rules](https://www.solsuite.com/games/open_crescent.htm) | — | — | — | — | F:8 suit · T:16 x6 up_or_down suit |
| People's Game | 2 | 8 | [Rules](https://www.solsuite.com/games/people_s_game.htm) | — | — | — | — | F:8 up any_suit · T:8 · R:8 |
| Privileged Four | 2 | 2 | [Rules](https://www.solsuite.com/games/privileged_four.htm) | — | — | — | — | F:8 suit · T:8 suit empty:any · S:up_or_down suit |
| Queens and Kings | 2 | 1 | [Rules](https://www.solsuite.com/games/queens_and_kings.htm) | — | — | — | — | F:8 suit · R:2 down suit empty:auto · S:1_to_waste · W:1 |
| Queens and Knaves | 2 | 0 | [Rules](https://www.solsuite.com/games/queens_and_knaves.htm) | — | — | — | — | F:8 up suit · R:8 down any_suit · S:1_to_waste · W:1 |
| Reform | 2 | 1 | [Rules](https://www.solsuite.com/games/reform.htm) | — | — | — | — | F:up+down suit · T:up_or_down suit · S:to_tableau |
| Reversi | 2 | 0 | [Rules](https://www.solsuite.com/games/reversi.htm) | — | — | — | — | T:21 x7 |
| Rock Castle | 2 | 0 | [Rules](https://www.solsuite.com/games/rock_castle.htm) | — | — | — | — | F:8 up+down suit · T:4 up_or_down suit empty:auto · S:1_to_waste · W:1 |
| The Dial II | 2 | 2 | [Rules](https://www.solsuite.com/games/the_dial_II.htm) | — | — | — | — | F:12 up suit · S:1_to_waste · W:1 |
| The Nation | 2 | 1 | [Rules](https://www.solsuite.com/games/the_nation.htm) | — | — | — | — | F:8 up+down suit · T:12 up_or_down alt_color empty:any · S:1 |
| The Rising Sun | 2 | 0 | [Rules](https://www.solsuite.com/games/the_rising_sun.htm) | — | — | — | — | F:8 alt_color · R:empty:auto · S:1_to_waste · W:1 |
| Theater | 2 | 2 | [Rules](https://www.solsuite.com/games/theater.htm) | — | — | — | — | F:12 alt_color · S:1_to_waste · W:1 |
| Three Pyramids | 2 | 2 | [Rules](https://www.solsuite.com/games/three_pyramids.htm) | — | — | — | — | F:8 suit · T:9 up_or_down suit · S:to_tableau · W:3 |
| Transformation | 2 | 2 | [Rules](https://www.solsuite.com/games/transformation.htm) | — | — | — | — | F:down any_suit · S:1_to_waste · W:1 |
| Uncle Sam | 2 | 1 | [Rules](https://www.solsuite.com/games/uncle_sam.htm) | — | — | — | — | — |
| Viceroy | 2 | 0 | [Rules](https://www.solsuite.com/games/viceroy.htm) | — | — | — | — | F:8 up+down suit · T:empty:auto · S:1_to_waste · W:1 |
| Walden | 2 | 0 | [Rules](https://www.solsuite.com/games/walden.htm) | — | — | — | — | F:up+down suit · T:9 up_or_down suit · S:to_tableau · W:3 |

### Puzzle / Memory / Non-Builders (9)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Caesar | ? | 0 | [Rules](https://www.solsuite.com/games/caesar.htm) | — | — | — | — | T:3 x3 |
| Double Tower of Hanoi | ? | 0 | [Rules](https://www.solsuite.com/games/double_tower_of_hanoi.htm) | — | — | — | — | T:6 suit |
| Memory-Up (6x4 grid) | ? | 0 | [Rules](https://www.solsuite.com/games/memory_up_64.htm) | — | — | — | — | — |
| Memory-Up (8x5 grid) | ? | 0 | [Rules](https://www.solsuite.com/games/memory_up_85.htm) | — | — | — | — | — |
| Put-Them-In-Order (3x3 square) Puzzle | ? | 0 | [Rules](https://www.solsuite.com/games/put_them_in_order33.htm) | — | — | — | — | — |
| Put-Them-In-Order (4x4 square) Puzzle | ? | 0 | [Rules](https://www.solsuite.com/games/put_them_in_order44.htm) | — | — | — | — | — |
| Put-Them-In-Order (5x5 square) Puzzle | ? | 0 | [Rules](https://www.solsuite.com/games/put_them_in_order55.htm) | — | — | — | — | — |
| Royal Square | ? | 0 | [Rules](https://www.solsuite.com/games/royal_square.htm) | — | — | — | — | T:4 |
| Serpent Poker Solitaire | 1 | 0 | [Rules](https://www.solsuite.com/games/serpent_poker_solitaire.htm) | — | — | — | — | S:suit |

### Klondike (7)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Blind Hookey | 1 | 1 | [Rules](https://www.solsuite.com/games/blind_hookey.htm) | — | — | — | — | F:4 up suit · T:7 down alt_color empty:any · S:1_to_waste · W:1 |
| Double Klondike by Threes | 2 | unlimited | [Rules](https://www.solsuite.com/games/double_klondike_by_threes.htm) | — | — | — | — | F:8 up suit · T:down alt_color · S:3_to_waste · W:1 |
| Joker Klondike | 1 | unlimited | [Rules](https://www.solsuite.com/games/joker_klondike.htm) | — | — | — | — | F:4 up suit · T:7 down alt_color · S:1_to_waste · W:1 |
| Klondike by Rank | 1 | unlimited | [Rules](https://www.solsuite.com/games/klondike_by_rank.htm) | — | — | — | — | F:4 up suit · T:down alt_color · S:1_to_waste · W:1 |
| Klondike Progressive | 1 | unlimited | [Rules](https://www.solsuite.com/games/klondike_progressive.htm) | — | — | — | — | F:4 up suit · T:down alt_color · S:1_to_waste · W:1 |
| Westcliff Reversed | 1 | 0 | [Rules](https://www.solsuite.com/games/westcliff_reversed.htm) | — | — | — | — | F:4 down suit · T:10 up alt_color empty:any · S:1_to_waste · W:1 |
| Westcliff Two Decks | 2 | 0 | [Rules](https://www.solsuite.com/games/westcliff_two_decks.htm) | — | — | — | — | F:8 up suit · T:10 down alt_color empty:any · S:1_to_waste · W:1 |

### One-Deck (7)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Cover Up | 1 | 0 | [Rules](https://www.solsuite.com/games/cover_up.htm) | — | — | — | — | — |
| Daedalus | 1 | 0 | [Rules](https://www.solsuite.com/games/daedalus.htm) | — | — | — | — | F:4 up · T:6 empty:auto · S:to_tableau |
| Fireplace | 1 | 0 | [Rules](https://www.solsuite.com/games/fireplace.htm) | — | — | — | — | F:8 up any_suit · T:empty:auto · S:to_tableau |
| Quadruplets | 1 | unlimited | [Rules](https://www.solsuite.com/games/quadruplets.htm) | — | — | — | — | F:4 up suit · T:13 x4 down suit |
| Rosette | 1 | 0 | [Rules](https://www.solsuite.com/games/rosette.htm) | — | — | — | — | F:4 any_suit · T:4 up+down any_suit empty:any · S:1_to_waste · W:1 |
| Shuttle | 1 | unlimited | [Rules](https://www.solsuite.com/games/shuttle.htm) | — | — | — | — | F:4 up suit · T:8 x6 |
| The Dial | 1 | 1 | [Rules](https://www.solsuite.com/games/the_dial.htm) | — | — | — | — | F:12 alt_color · S:1_to_waste · W:1 |

### Spider (7)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| King Edward | 2 | 0 | [Rules](https://www.solsuite.com/games/king_edward.htm) | — | — | — | — | T:8 x1 down alt_color empty:any · R:2 · S:to_tableau |
| Leah | 2 | 0 | [Rules](https://www.solsuite.com/games/leah.htm) | — | — | — | — | T:10 down any_suit empty:any · S:1_to_waste · W:1 |
| Queen Eleanor | 2 | 0 | [Rules](https://www.solsuite.com/games/queen_eleanor.htm) | — | — | — | — | T:8 down alt_color empty:any · R:2 · C:2 · S:to_tableau |
| Scarab Three Decks | 3 | 0 | [Rules](https://www.solsuite.com/games/scarab_three_decks.htm) | — | — | — | — | F:12 · T:12 down any_suit empty:any · S:to_tableau |
| Scorpion Two Suits | 1 | 0 | [Rules](https://www.solsuite.com/games/scorpion_two_suits.htm) | — | — | — | — | F:7 · T:7 down suit empty:any |
| Spider Two Suits Four Decks | ? | 0 | [Rules](https://www.solsuite.com/games/spider_solitaire_two_suits_four_decks.htm) | — | — | — | — | T:6 down suit empty:any · S:to_tableau |
| SpiderCell | 2 | 0 | [Rules](https://www.solsuite.com/games/spidercell.htm) | — | — | — | — | F:10 · T:10 down suit empty:any · R:4 · S:to_tableau |

### Adding / Pairing / Mathematical (6)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Chester Game | 1 | 0 | [Rules](https://www.solsuite.com/games/chester_game.htm) | — | — | — | — | T:12 |
| Counting | 1 | 6 | [Rules](https://www.solsuite.com/games/counting.htm) | — | — | — | — | F:4 x8 any_suit |
| Haden | 2 | 0 | [Rules](https://www.solsuite.com/games/haden.htm) | — | — | — | — | T:12 x8 |
| Number Fourteen | 2 | 0 | [Rules](https://www.solsuite.com/games/number_fourteen.htm) | — | — | — | — | — |
| Pyramid (Easy Couple) | 1 | 2 | [Rules](https://www.solsuite.com/games/pyramid_easy_couple.htm) | — | — | — | — | S:1_to_waste · W:1 |
| Tens Two Decks | 2 | 0 | [Rules](https://www.solsuite.com/games/tens_two_decks.htm) | — | — | — | — | — |

### Simple (6)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Egyptian Pyramid | 1 | 0 | [Rules](https://www.solsuite.com/games/egyptian_pyramid.htm) | — | — | — | — | F:4 up suit · T:15 empty:auto · S:1_to_waste · W:1 |
| Engineer | 1 | 2 | [Rules](https://www.solsuite.com/games/engineer.htm) | — | — | — | — | F:4 down any_suit · S:1_to_waste · W:1 |
| Golf A-K | 1 | 0 | [Rules](https://www.solsuite.com/games/golf_a-k.htm) | — | — | — | — | T:7 x5 |
| Lazy Kings | 2 | 3 | [Rules](https://www.solsuite.com/games/lazy_kings.htm) | — | — | — | — | F:8 up+down suit · S:1_to_waste · W:1 |
| Roundup | 1 | 0 | [Rules](https://www.solsuite.com/games/roundup.htm) | — | — | — | — | F:1 up_or_down any_suit |
| Winding | 2 | 1 | [Rules](https://www.solsuite.com/games/winding.htm) | — | — | — | — | F:up any_suit · S:1_to_waste · W:1 |

### Forty Thieves (3)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Brocade | 2 | 0 | [Rules](https://www.solsuite.com/games/brocade.htm) | — | — | — | — | F:8 up+down suit · T:8 up_or_down suit empty:auto · S:1_to_waste · W:1 |
| Forty Thieves Player Decision | 2 | 0 | [Rules](https://www.solsuite.com/games/forty_thieves_player_decision.htm) | — | — | — | — | F:8 up suit · T:10 down suit empty:any · S:1_to_waste · W:1 |
| Joker Forty Thieves | 2 | 0 | [Rules](https://www.solsuite.com/games/joker_forty_thieves.htm) | — | — | — | — | F:8 up suit · T:10 x4 down suit empty:any · S:1_to_waste · W:1 |

### Other / Unclassified (3)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Coeur Patience | ? | 3 | [Rules](https://www.solsuite.com/games/coeur_patience.htm) | — | — | — | — | F:1 up suit · T:15 |
| Madame Butterfly | ? | ? | [Rules](https://www.solsuite.com/games/madame_buttefly.htm) | — | — | — | — | — |
| Rive Gauche | ? | 0 | [Rules](https://www.solsuite.com/games/rive_gauche.htm) | — | — | — | — | F:8 up suit · T:8 down alt_color empty:any · S:1_to_waste · W:1 |

### Beleaguered Castle (2)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Beleaguered Castle Reversed | 1 | 0 | [Rules](https://www.solsuite.com/games/beleaguered_castle_reversed.htm) | — | — | — | — | F:4 down suit · T:8 up any_suit empty:any |
| Chessboard Two Suits | 1 | 0 | [Rules](https://www.solsuite.com/games/chessboard_two_suits.htm) | — | — | — | — | F:4 up suit · T:2 up_or_down suit empty:any |

### Canfield (2)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Canfield Easy | 2 | 0 | [Rules](https://www.solsuite.com/games/canfield_easy.htm) | — | — | — | — | F:4 up suit · T:4 down alt_color empty:auto · R:1 · S:1_to_waste · W:1 |
| Goldfield | 1 | unlimited | [Rules](https://www.solsuite.com/games/goldfield.htm) | — | — | — | — | F:8 suit · T:4 down alt_color empty:auto · S:3_to_waste |

### Fan (2)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Triple Crown | 1 | 0 | [Rules](https://www.solsuite.com/games/triple_crown.htm) | — | — | — | — | T:2 |
| Whitefield | 2 | 0 | [Rules](https://www.solsuite.com/games/whitefield.htm) | — | — | — | — | F:8 up+down suit · T:4 up_or_down suit |

### Row / Accordion (2)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Double Jump | 2 | 0 | [Rules](https://www.solsuite.com/games/double_jump.htm) | — | — | — | — | — |
| French Solitaire | 2 | 2 | [Rules](https://www.solsuite.com/games/french_solitaire.htm) | — | — | — | — | — |

### Sir Tommy (2)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Cadence | 2 | 0 | [Rules](https://www.solsuite.com/games/cadence.htm) | — | — | — | — | F:8 up suit · T:3 any_suit |
| The Fox | 2 | 0 | [Rules](https://www.solsuite.com/games/the_fox.htm) | — | — | — | — | F:8 up any_suit · R:1 · W:any_suit |

### Yukon (2)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Grandmother Patricia | 2 | 0 | [Rules](https://www.solsuite.com/games/grandmother_patricia.htm) | — | — | — | — | F:8 up suit · T:8 down alt_color · S:1_to_waste · W:1 |
| Joker Russian Solitaire | 1 | 0 | [Rules](https://www.solsuite.com/games/joker_russian_solitaire.htm) | — | — | — | — | F:4 up suit · T:7 down suit |

### Baker's Dozen (1)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Baker's Dozen Two Decks | 2 | 0 | [Rules](https://www.solsuite.com/games/baker_s_dozen_two_decks.htm) | — | — | — | — | F:8 up suit · T:13 x8 down any_suit |

### Four Seasons (1)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Vanbrugh | 1 | 2 | [Rules](https://www.solsuite.com/games/vanbrugh.htm) | — | — | — | — | F:8 up+down suit · S:1_to_waste · W:1 |

### Sly Fox (1)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Sly Fox Easy | 2 | 0 | [Rules](https://www.solsuite.com/games/sly_fox_easy.htm) | — | — | — | — | F:8 suit · R:4 empty:auto · S:1_to_waste |

### Three-Deck (1)

| Game | Decks | Redeals | SolSuite | PySolFC | Politaire | Wiki | Goodsol | Bare Mechanical Summary |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Alhambra Three Decks | 3 | 2 | [Rules](https://www.solsuite.com/games/alhambra_three_decks.htm) | — | — | — | — | F:12 suit · T:10 up_or_down suit · S:1_to_waste · W:1 up_or_down suit |

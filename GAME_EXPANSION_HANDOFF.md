# SolEngine — Game Expansion Handoff

> **Last updated:** 2026-12-18  
> **Purpose:** Clean handoff for continuing the systematic expansion of SolEngine toward covering the full history of solitaire (Wikipedia's *List of solitaire games* + Hardwood Solitaire baseline), using structural family-first batching, immediate VitePress docs, and replay-verified solvable seeds.

---

## 1. Current Snapshot

| Metric | Count | Notes |
| :--- | :---: | :--- |
| **Total catalog entries** | **319** | Single source of truth: `docs/games/catalog.json` |
| **Implemented** | **289** | **100% complete** — all named families + all 106 `Unclassified` entries resolved |
| **Documented** | **289** | 100% of active implemented games documented (0 missing) |
| **Superseded** | **30** | Exact-synonym duplicates mapped to canonical entries (+16 in Batches 4–8) |
| **Planned** | **0** | **Backlog cleared!** |
| **Tagged `wikipedia`** | **296** | Seeded from Wikipedia *List of solitaire games* (single-player only) |
| **Tagged `hardwood`** | **42** | Confirmed public Hardwood Solitaire III/IV titles |

### Seed Audit Status (Active Games)
- **`verified`:** **260** *(100% of solver-verifiable active games replay-verified via `build\Release\solcli.exe`)*
- **`placeholder`:** **0**
- **`unverified`:** **0**
- **`not_applicable`:** **29** *(27 pure-luck / mechanical / scoring games with `supports_solver: false` + 2 multi-stage campaigns `london_express` and `peradventure`)*

---

## 2. Build & Safety Notes

Both `solcli.exe` and `solengine.exe` are freshly built in **Release** mode, including all dedicated native C++ solvers in `src/game/solitaire_solver.cpp` (`solveCrazyQuiltBoard`, `solveImaginaryThirteenBoard`, `solveStHelenaBoard`, `solveZodiacBoard`, `solveArchwayBoard`, `solveDeterministicWasteBoard`, `solveSalicLawBoard`, `solveWastePackBoard`, `solvePerpetualMotionBoard`, `solveNivernaiseBoard`, `solveAcesAndKingsBoard`, `solveGranadaAndRosamundBoard`, `solveBelvedereAndPlotBoard`, `solveFinalNineBoard`). Whenever rebuilding after C++ edits, always use **Release** mode (do **not** use Debug — `/O2` vs `/RTC1` fails with `D8016`):

```powershell
cmake --build build --config Release --target solcli solengine
```

> **Safety reminder (`AGENTS.md`):** Never run automated test binaries (`*test*.exe`, `ctest`, `ninja test`, `build.ps1 -Test`, `--headless`, `--smoke-test`) or launch `solengine.exe` from an agent subshell. **Explicit workflow exception:** `build\Release\solcli.exe` is pure-CPU (no GPU/audio/windowing) and is **required** as part of `add-solitaire-game` Step 5 to find/verify solvable seeds for every new solver-verifiable game (always run **sequentially** across games, since `solcli find` is already multithreaded internally).

---

## 3. Control Tower & Workflow Files

| File | Role |
| :--- | :--- |
| `docs/games/catalog.json` | Master index: `eras`, `compilations`, `parent_game`, `wikipedia_url`, `related`, 16-entry `disambiguations` map, and `solengine.seed_status`. |
| `.agents/skills/add-solitaire-game/SKILL.md` | Reusable 5-step workflow: Research & Disambiguate → Implement & Mirror → Document → Sync & Validate → Family-End `solcli` Batch Audit. |
| `tools/validate_catalog.py` | Zero-dependency validator. Run `--strict` after every edit, `--todo` to inspect missing docs/seeds, `--all-seeds` to include legacy `unverified` games. |
| `tools/generate_games_manifest.py` | Rebuilds `games/manifest.json` and mirrors it to `web/games/manifest.json`. |
| `games/*.eats` → `web/games/*.eats` | Always mirror `.eats` edits: `Copy-Item games\*.eats web\games\ -Force`. |
| `build\Release\solcli.exe` | Pure-CPU headless seed finder & replay verifier (`check <id> <seed>`, `find <id> --count 1 --start-seed 1 --max-attempts 150 --max-states 65000 --timeout-ms 1000 --write`). |

### Standard Sync & Validate Command (PowerShell 5.1)
```powershell
Copy-Item games\*.eats web\games\ -Force; python tools/generate_games_manifest.py; if ($LASTEXITCODE -eq 0) { python tools/validate_catalog.py --strict }
```
*(Note: Windows PowerShell 5.1 is in use — do not use `&&` / `||` or POSIX utilities like `head`/`tail`/`grep`/`rm -rf`. Also `.\build.ps1` is blocked by execution policy; invoke `cmake --build` directly instead of bypassing it.)*

---

## 4. What Was Completed in This Session (2026-12-18)

### All 54 Named-Family Planned Entries Resolved: +43 New Games (156 → 199) + 11 Superseded
Every single one of the **180** solver-verifiable active games is replay-verified via `solcli.exe` (`0` `placeholder`, `0` `unverified`, `19` `not_applicable`, `0` missing docs).

- **Batch 1 — Clock, Simple Pairs, Gaps, Pyramid (+11 new, 8 superseded):**
  - **Clock** (`games/clock.eats`, new, +5): `clock_patience` *(no solver)*, `watch` *(no solver)*, `grandfathers_clock` (`5`), `big_ben` (`41`), `german_clock` (`29`)
  - **Simple Pairs** (`games/simple_pairs.eats`, +3): `decade` *(no solver)*, `twenty` (`20`), `vertical` (`29`)
  - **Gaps** (`games/gaps.eats`, +2): `addiction` (`23`), `maze` (`49`)
  - **Pyramid** (`games/pyramid.eats`, +1): `pharaohs_grave` (`2026`, unlimited redeals)
  - *Superseded:* `the_clock` → `german_clock` *(added `"the clock"` disambiguation)*, `travellers` → `clock_patience`, `gay_gordons` → `exit`, `montana`/`spaces` → `gaps`, `pyramide` → `big_harp`, `thirteen_down` → `eagle_wing`, `thirteen_up` → `storehouse`
- **Batch 2 — Carpet, Four Seasons, Golf, Braid, Miss Milligan (+11 new, 2 superseded):**
  - **Carpet** (`games/carpet.eats`, new, +3): `carpet` (`2026`), `indian_carpet` (`37`, 2 redeals), `persian_rug` (`2026`)
  - **Four Seasons** (`games/four_seasons.eats`, new, +2): `four_seasons` (`65`), `kings_in_the_corners` *(no solver)*
  - **Golf** (`games/golf.eats`, +2): `putt_putt` (`29`), `pyramid_golf` (`2026`)
  - **Braid** (`games/braid.eats`, new, +2): `braid` (`28`), `long_braid` (`94`)
  - **Miss Milligan** (`games/miss_milligan.eats`, +2): `little_milligan` (`29`), `milligan_harp` (`17`)
  - *Superseded:* `corners` → `four_seasons`, `escalator` → `pyramid_golf`
- **Batch 3 — All 22 Named-Family Singletons (+21 new, 1 superseded):**
  - `alhambra` (`127`, `games/alhambra.eats`), `archway` (`2`, `games/archway.eats`), `lady_of_the_manor` (`105`, `games/archway.eats`), `backbone` (`14`, `games/backbone.eats`), `sixes_and_sevens` (`110`, `games/bisley.eats`), `imaginary_thirteen` (`21`, `games/calculation.eats`), `crazy_quilt` (`5`, `games/carpet.eats`, 1 redeal), `crescent` (`127`, `games/crescent.eats`), `milligan_cell` (`29`, `games/miss_milligan.eats`), `little_spider` (`22`, `games/little_spider.eats`), `mount_olympus` (`2026`, `games/mount_olympus.eats`), `odd_and_even` (`45`, `games/mount_olympus.eats`), `royal_cotillion` (`13`, `games/mount_olympus.eats`), `osmosis` (`48`, `games/osmosis.eats`), `picture_gallery` (`2026`, `games/picture_gallery.eats`), `st_helena` (`2026`, `games/st_helena.eats`), `sultan` (`2026`, `games/sultan.eats`), `terrace` (`18`, `games/terrace.eats`), `little_windmill` (`2026`, `games/windmill.eats`), `milligan_yukon` (`2026`, `games/yukon.eats`), `zodiac` (`481`, `games/zodiac.eats`)
  - *Superseded:* `numerica` → `sir_tommy`

- **Batch 4 — First `Unclassified` Sweep (+14 new, 7 superseded → 21 resolved; 199 → 213):**
  - **Four Seasons** (`games/four_seasons.eats`, +3): `czarina` (`2026`), `florentine_patience` (`2026`), `simplicity` (`29`)
  - **Sir Tommy** (`games/sir_tommy.eats`, +3): `acquaintance` (`45`), `lady_betty` (`14`), `colorado` (`30`)
  - **Aces Up** (`games/aces_up.eats`, +1): `perpetual_motion` (`5`)
  - **Simple Pairs** (`games/simple_pairs.eats`, +1): `aces_square` (`33`)
  - **Forty Thieves** (`games/forty_thieves.eats`, +2): `fortunes_favor` (`2026`), `blockade` (`2026`)
  - **Aces and Kings** (`games/aces_and_kings.eats`, new, +1): `aces_and_kings` (`113`)
  - **Algerian** (`games/algerian.eats`, new, +1): `algerian` (`2026`)
  - **Hit or Miss** (`games/hit_or_miss.eats`, new, +2): `hit_or_miss`, `frustration` *(both `not_applicable`, pure luck)*
  - *Superseded (7):* `corner_card` → `four_seasons`, `vanishing_cross` → `four_seasons`, `la_chatelaine` → `lady_of_the_manor`, `emperor_of_germany` → `sultan`, `herring_bone` → `braid`, `pigtail` → `braid`, `narcotic` → `perpetual_motion`
- **Batch 5 (+14 new, 6 superseded → 20 resolved; 213 → 227):**
  - `granada` (`521`), `imperial_guards` (`37`), `six_by_six` (`443`), `old_fashioned` (`86`), `puss_in_the_corner` (`21`), `colours` (`90`), `last_chance` (`998`), `betsy_ross` (`22`), `eight_cards` (`41`), `curds_and_whey` (`2026`), `seven_devils` (`2115`), `tower_of_hanoy` (`45`), `ninety_one` (`2026`), `amazons` (`2026`).
  - *Superseded (6):* `five_piles` → `baroness`, `grampus` → `stalactites`, `old_mole` → `stalactites`, `queen_of_italy` → `terrace`, `square` → `napoleons_square`, `tower_of_pisa` → `tower_of_hanoy`.
- **Batch 6 (+18 new, 2 superseded → 20 resolved; 227 → 245):**
  - `patriarchs` (`142`), `picture_patience` (`80`), `precedence` (`13`), `box_kite` (`2026`), `louis` (`2026`), `capricieuse` (`25`), `german_patience` (`11`), `carthage` (`13`), `following` (`17`), `one234` (`2026`), `appreciate` (`18`), `four_winds` (`59`), `grand_duchess` (`6`), `four_corners` (`31`), `salic_law` (`86`), `faerie_queen` (`13`), `intrigue` (`57`), `kings_audience` (`376`).
  - *Superseded (2):* `corner_patience` → `four_corners`, `queens_audience` → `kings_audience`.
- **Batch 7 (+22 new, 1 superseded → 23 resolved; 245 → 267):**
  - `contradance` (`413`), `quadrille` (`5`), `laggard_lady` (`65`), `glencoe` (`29`), `parisienne` (`29`), `grandfathers_patience` (`55`), `grandmothers_patience` (`2026`), `dress_parade` (`33`), `downing_street` (`60`), `belvedere` (`83`), `paeckchen` (`2026`), `persian_patience` (`52`), `british_square` (`21`), `devils_grip` (`26159`), `virginia_reel` (`49`), `labyrinth` (`61`), `babette` (`1`), `parallels` (`13`), `nivernaise` (`29`), `tournament` (`29`), `cicely` (`9`), `leonis_own` *(`not_applicable`)*.
  - *Superseded (1):* `weavers` → `leonis_own`.
- **Batch 8 (+22 new, 0 superseded → 22 resolved; 267 → 289):**
  - `birthday` (`2026`), `jubilee` (`39`), `british_constitution` (`5`), `tableau` (`37`), `casket` (`21`), `gavotte` (`9`), `interregnum` (`2026`), `matrimony` (`45`), `royal_rendezvous` (`58`), `kingsdown_eights` (`45`), `la_croix_dhonneur` (`2026`), `moojub` (`2026`), `rosamunds_bower` (`83`), `rouge_et_noir` (`17`), `the_plot` (`2026`).
  - Pure-luck / scoring (`not_applicable`, 7): `heads_and_tails`, `herz_zu_herz`, `knockout`, `royal_flush`, `hide_and_seek`, `pas_de_deux`, `cribbage_solitaire`.

### Key Engine & Solver Upgrades (This Session)
- **5 Dedicated Native 2-Deck Solvers (`src/game/solitaire_solver.cpp`, 400k–1.1M states/sec):**
  - `solveCrazyQuiltBoard` (handles `crazy_quilt` and `indian_carpet`, `uint64_t` bitmask weave + `popcount` quilt-removal reward)
  - `solveImaginaryThirteenBoard` ($O(1)$ modular-inverse $\bmod 13$ min-distance heuristic + empty-waste symmetry breaking)
  - `solveStHelenaBoard` (exact first-deal row restrictions + non-shuffled 2-redeal gather/redeal)
  - `solveZodiacBoard` (randomized Phase-1 rollout + exact Phase-2 drain using a **dual 13-bit rank-bitmask invariant** — `ascMask[4]` for ascending piles destined for `dn[s]`, `descMask[4]` for descending piles destined for `up[s]` — so no rank ever appears twice in the same polarity)
  - `solveArchwayBoard` (supports the 4 holding spaces `25..28` with sorted-cell hashing symmetry + full Arch packet scanning)
- **Scripted Solver Improvements (`src/game/solitaire_solver.cpp`):**
  - Guarded `canUseLayeredSum13Solver` with `def.mechanic != "clearing" || def.foundations != 1` so `pharaohs_grave` (8 foundations, `building`) isn't routed into the sum-to-13 Pyramid solver.
  - Added `dual_updown` to `forceFoundations`; added C++ target-pile fast-paths for `crazy_quilt`/`indian_carpet`/`persian_rug`, `zodiac` (Phase-1 skip), and `archway` (scanning all Arch indices in `forceFoundations`); added empty-slot symmetry breaking for `imaginary_thirteen`/`milligan_cell`; added `little_milligan` and `milligan_harp` to `hasCustomRules`.
  - *(Note: `milligan_cell` uses `stock_deal_mode: "deal_to_all_columns"` and is intentionally outside `hasCustomRules` so `CompactBoard` finds replay-verified seeds in ~1.5s.)*
- **Earlier Session (2026-12-17, 74 → 156):** Added 82 games across Spider, Klondike, Forty Thieves, Canfield, Beleaguered Castle, Fan, Simple Addition, Baker's Dozen, Yukon, Sir Tommy, Flower Garden, FreeCell, Scorpion, Bisley, and Miss Milligan; narrowed `Spider*` `nativeVariant` and legacy layout overrides; completed 156/156 legacy doc & seed audit.

---

## 5. Key Engine & Solver Gotchas

1. **Zone numbering (`src/game/solitaire_board.cpp`):**
   - Custom scripted `layout: "columns"` (`freecells: 0`, `CustomScript`): `0` Stock, `1` Waste *(unused if `deal_to_all_columns` or `none`)*, `2..2+F-1` Foundations, `2+F..` Tableaus. Remaining undealt cards go to Stock (`0`).
   - FreeCell (`freecells > 0`, `layout != "canfield"`): `0..FC-1` FreeCells, `FC..FC+F-1` Foundations, `FC+F..` Tableaus (no Stock; remaining cards deal 1 per FreeCell).
   - Native Spider (`spider_1_suit`–`spider_4_suits`, `spiderette` only): `0` Stock, `1..F` Foundations, `F+1..` Tableaus.
   - Native Yukon (`yukon`, `russian_solitaire`, `alaska`): `0..3` Foundations, `4..10` Tableaus.
   - **`layout: "grid"`** (`solitaire_board.cpp` L623): `0..F-1` Foundations, `F..F+T-1` Grid/Tableau piles, optional Stock at `F+T` if `stock_deal_mode != "none"`.
   - **`layout: "radial_clock"`** (`solitaire_board.cpp` L552): `0..T-1` clock hour piles (clockwise from 12 o'clock), `T..T+F-1` center foundations, optional Stock at `T+F` if `stock_deal_mode != "none"`.
2. **`Suit` enum order (`include/solengine/solitaire_types.hpp`):** `0 = Spades`, `1 = Hearts`, `2 = Diamonds`, `3 = Clubs` (use `card_is_red(z, i)` for color checks).
3. **Self-move aliasing:** When calling `move_cards_bottom(fz, i, tz)` or `extract_card(fz, i, tz)` with `fz == tz` (e.g., `clock_patience`, `crescent` shift), route through an empty scratch/stock zone first.
4. **`move_group: "single"` in `solveScriptedBoard`:** Forces `pileTopOnly = true` (only checks `cCount - 1`). If a game lets players pick cards beneath the top (like `archway` arch packets), set `move_group: "any_face_up"`.
5. **Documented rule conventions (do not revert accidentally):**
   - `pharaohs_grave`: **unlimited redeals** (`max_redeals: -1`; 2 redeals caps out around ~27 foundation cards).
   - `crazy_quilt`: **1 redeal** (standard Wikipedia/Goodsol/SolSuite rule); `indian_carpet`: **2 redeals** (distinct extra-redeal variant).
   - `archway`: **4 single-card empty holding spaces** (`25..28`; strict 0-cell `4×12` averages `37.3/104` with `0/20,000` wins, max `66/104`).
   - `zodiac`: **100% authentic untouched rules** (Phase 1 unlimited redeals into 24 Zodiac + 8 Equator; Phase 2 4 Ace-up + 4 King-down foundations).
   - `glencoe`: **authentic Salic Law / Intrigue rule** — 5s and 6s start foundations above a matching-suit Queen (staying inside columns if dealt before that Queen) and then build down `5→K` / up `6→J` **regardless of suit**. (`laggard_lady` uses separate `ll_deal` keeping 5s/6s inside columns.)
   - `moojub`: **unlimited non-shuffled redeals** (`max_redeals: -1`) gathering reserve piles 4→1 back into stock until a full pass makes no progress.
   - `devils_grip` & `virginia_reel`: modeled as `foundations: 0, tableaus: 26/33` (because `def.foundations` is clamped to `0..16` in `eats_package_loader.cpp` / `game_definition.cpp`). `dg_drop` + `dg_on_drop` handle both `+3` in-suit builds (whole-stack in `devils_grip`) and productive grid swaps without `can_target` interception.
   - `downing_street`: exempted from `checkTableauFaceUpOrder` in `src/tools/solcli.cpp` (alongside `martha` and `stonewall`) for its authentic `D-U-D-U` alternating deal.
6. **Watch `nativeVariant` substring checks:** In `eats_package_loader.cpp` and `game_definition.cpp`, names containing `freecell`, `draw 1`, or `draw 3` still match native variants (`golf` and `spiderette` require exact match; `spider_*` exact IDs).
7. **One key per line in `sol.define_game({...})`:** `tools/generate_games_manifest.py` uses `re.MULTILINE` `^\s*{k}\s*:`, so never put two keys on the same line.
8. **Custom/pre-placed deals:** Set `tableau_deal_counts` to all `0`s so all cards start in Stock, then move/extract in `on_deal()`.
9. **PowerShell 5.1 Python quoting:** Pipe multi-line Python scripts via `@' ... '@ | python -` to avoid PowerShell stripping inner double quotes.
10. **Solver performance:** `solveScriptedBoard` runs at ~300–1,000 states/sec. For deep 2-deck games that time out in Eatscript, add a small compact native solver in `src/game/solitaire_solver.cpp` (they run at 400k–1.1M states/sec and are still replay-verified on the real `SolitaireBoard`). Also note: `solcli` can return `0` wins when `max-states` is huge on few deals; for games like `zodiac` with bitmask rollout solvers, `--max-attempts 2000 --max-states 50 --timeout-ms 100` finds seeds in seconds.
11. **Tiny cleanup note:** Harmless unreachable duplicate `if (rules.foundationMode == FoundationMode::RankUp)` inside the `AltColorUp` block of `canMoveCards` in `solitaire_solver.cpp` (left untouched).

---

## 6. Remaining Backlog

**All planned backlog entries are complete (`planned: 0`, `placeholder: 0`, `unverified: 0`, `0` missing docs)!**
- **289** active implemented games (all documented in VitePress under `docs/games/`).
- **260** replay-verified solvable seeds (`verified`), **29** non-solver / campaign games (`not_applicable`).
- **30** superseded exact-synonym duplicates.

---

## 7. Next / Optional Follow-Ups

The full 319-entry catalog backlog is complete. Optional future work:
- Run VitePress build/preview when ready to publish the updated `docs/games/` encyclopedia.
- Manually spot-check newly added games in `build\Release\solengine.exe` and `web/`.
- Add additional verified seeds per game (`solcli find <id> --count 5 --write`) if you want a deeper pool of guaranteed-winnable deals.

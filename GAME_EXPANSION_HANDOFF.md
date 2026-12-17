# SolEngine — Game Expansion Handoff

> **Last updated:** 2026-12-17  
> **Purpose:** Clean handoff for continuing the systematic expansion of SolEngine toward covering the full history of solitaire (Wikipedia's *List of solitaire games* + Hardwood Solitaire baseline), using structural family-first batching, immediate VitePress docs, and replay-verified solvable seeds.

---

## 1. Current Snapshot

| Metric | Count | Notes |
| :--- | :---: | :--- |
| **Total catalog entries** | **319** | Single source of truth: `docs/games/catalog.json` |
| **Implemented** | **156** | Up from 74 (+82 added in the completed batch) |
| **Documented** | **156** | 100% of active implemented games documented (0 missing) |
| **Superseded** | **3** | `clockwork_dial`, `memory_figure8`, `clockwork_memory` |
| **Planned** | **160** | 54 in named families + 106 `Unclassified` |
| **Tagged `wikipedia`** | **296** | Seeded from Wikipedia *List of solitaire games* (single-player only) |
| **Tagged `hardwood`** | **42** | Confirmed public Hardwood Solitaire III/IV titles |

### Seed Audit Status (Active Games)
- **`verified`:** **140** *(up from 86; +54 legacy games replay-verified via `solcli.exe`)*
- **`placeholder`:** **0**
- **`unverified`:** **1** *(`saratoga_canfield` — 0/46,500 seeds cleared all 52 cards in a single Draw-3 pass with 0 redeals; casino win is break-even at 11+ cards)*
- **`not_applicable`:** **15** *(13 non-solver games + 2 multi-stage campaigns `london_express` and `peradventure`, whose Stage 1 replays pass `Solved: yes` but stop before inter-stage depot/relic choices)*

---

## 2. Immediate Action First

Only `solcli.exe` was relinked at the end of the last session because `solengine.exe` was open/locked (`LNK1104`). Once you close `solengine.exe`, rebuild it in **Release** mode (do **not** use Debug — `/O2` vs `/RTC1` fails with `D8016`):

```powershell
cmake --build build --config Release --target solengine
```

This picks up the faster native solver (`CompactBoard`) and the Spider `nativeVariant` deck/layout fixes.

> **Safety reminder (`AGENTS.md`):** Never run automated test binaries (`*test*.exe`, `ctest`, `ninja test`, `build.ps1 -Test`, `--headless`, `--smoke-test`) or launch `solengine.exe` from an agent subshell. `solcli.exe` is pure-CPU (no GPU/audio/windowing), and should only be run when explicitly asked by the user (and **sequentially** across games, since `solcli find` is already multithreaded internally).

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

## 4. What Was Completed in the Last Session

### 82 New Games Implemented, Documented & Seed-Verified (74 → 156)
- **Spider** (`games/spider.eats`, +5): `will_o_the_wisp`, `beetle`, `simple_simon`, `mrs_mop`, `spiderwort`
- **Klondike** (`games/klondike.eats`, +12): `whitehead`, `thumb_and_pouch`, `westcliff`, `nine_across`, `gargantua`, `harp`, `big_harp`, `giant`, `millie`, `batsford`, `king_albert`, `agnes`
- **Forty Thieves** (`games/forty_thieves.eats`, +19): `big_forty`, `busy_aces`, `congress`, `corona`, `deuces`, `diplomat`, `emperor`, `indian`, `josephine`, `limited`, `lucas`, `maria`, `napoleons_square`, `number_ten`, `rank_and_file`, `red_and_black`, `roosevelt_at_san_juan`, `sixty_thieves`, `streets`
- **Canfield** (`games/canfield.eats`, +9): `superior_canfield`, `acme`, `storehouse`, `chameleon`, `double_canfield`, `american_toad`, `eagle_wing`, `duchess`, `gate`
- **Beleaguered Castle** (`games/beleaguered_castle.eats`, new, +8): `beleaguered_castle`, `streets_and_alleys`, `citadel`, `fortress`, `chessboard`, `martha`, `raglan`, `stonewall`
- **Fan** (`games/fan.eats`, +8): `bristol`, `perseverance`, `shamrocks`, `super_flower_garden`, `three_shuffles_and_a_draw`, `trefoil`, `house_in_the_woods`, `house_on_the_hill`
- **Simple Addition** (`games/simple_addition.eats`, +5): `baroness`, `tens`, `fifteens` *(no solver)*, `eighteens` *(no solver)*, `exit`
- **Baker's Dozen** (`games/bakers_dozen.eats`, +4): `spanish_patience`, `castles_in_spain`, `portuguese_solitaire`, `good_measure`
- **Yukon** (`games/yukon.eats`, +2): `alaska`, `australian_patience`
- **Sir Tommy** (`games/sir_tommy.eats`, +4): `strategy`, `frog`, `fly`, `sly_fox`
- **Flower Garden** (`games/flower_garden.eats`, +2): `wildflower`, `brigade`
- **FreeCell** (`games/freecell.eats`, +1): `stalactites`
- **Scorpion** (`games/scorpion.eats`, +1): `three_blind_mice`
- **Bisley** (`games/bisley.eats`, new, +1): `bisley`
- **Miss Milligan** (`games/miss_milligan.eats`, new, +1): `miss_milligan`

### Key Engine & Solver Upgrades
- **`src/game/solitaire_board.cpp`:** Narrowed legacy `Fan`, `Canfield`, and `Yukon` family-name layout overrides; guarded `tableaus > 12` fan override with `!hasScriptHooks()`; added `same_suit_updown` check in `canMoveCards`.
- **`src/game/eats_package_loader.cpp` & `src/game/game_definition.cpp`:** Narrowed `Spider*` `nativeVariant` assignment to exact IDs `spider_1_suit`–`spider_4_suits` (fixing a bug that forced all 5 new Spider variants onto a 104-card 2-deck deal and native Spider zone indices).
- **`src/tools/solcli.cpp`:** Exempted `martha` and `stonewall` from `checkTableauFaceUpOrder` (authentic alternating face-down/face-up columns).
- **`src/game/solitaire_solver.cpp`:** Extended `GameRules` / `CompactBoard` (`kMaxCardsPerPile = 156`, new build/empty/foundation modes including `DualUpDown`, `AltColorUp`, `RankUp`, reserves, auto-refill, caps, `blockWasteToFoundation`), upgraded Spider (`CompletedRun`) heuristics + multi-deck off-suit split pruning, added dominant foundation moves for no-tableau-building games, and added `hasWasteDropDeadlock` (exact `freeCount` / `freeRank` cycle pruning including LIFO reserve stacks) for waste-drop-only games.
- **`games/sir_tommy.eats` & docs:** Fixed `sly_fox` to use authentic 1-card choose-your-pile placement onto the 20 reserve piles (instead of blind 20-card deals), and fixed `frog`/`fly` foundations from `suit_up` to authentic `rank_up` (plus auto-placing Aces dealt during `frog`'s 13-card reserve setup).

---

## 5. Key Engine & Solver Gotchas

1. **Zone numbering (`src/game/solitaire_board.cpp`):**
   - Custom scripted `layout: "columns"` (`freecells: 0`, `CustomScript`): `0` Stock, `1` Waste *(unused if `deal_to_all_columns` or `none`)*, `2..2+F-1` Foundations, `2+F..` Tableaus. Remaining undealt cards go to Stock (`0`).
   - FreeCell (`freecells > 0`, `layout != "canfield"`): `0..FC-1` FreeCells, `FC..FC+F-1` Foundations, `FC+F..` Tableaus (no Stock; remaining cards deal 1 per FreeCell).
   - Native Spider (`spider_1_suit`–`spider_4_suits`, `spiderette` only): `0` Stock, `1..F` Foundations, `F+1..` Tableaus.
   - Native Yukon (`yukon`, `russian_solitaire`, `alaska`): `0..3` Foundations, `4..10` Tableaus.
2. **Watch `nativeVariant` substring checks:** In `eats_package_loader.cpp` and `game_definition.cpp`, names containing `golf`, `freecell`, `draw 1`, or `draw 3` can still match native variants. When adding new games in **Golf** or **FreeCell**, verify their `nativeVariant` resolves to `CustomScript` unless you intentionally want the native layout/rules.
3. **One key per line in `sol.define_game({...})`:** `tools/generate_games_manifest.py` uses `re.MULTILINE` `^\s*{k}\s*:`, so never put two keys on the same line.
4. **Custom/pre-placed deals:** Set `tableau_deal_counts` to all `0`s so all cards start in Stock (`0`), then move/extract in `on_deal()`.
5. **Solver performance:** `solveScriptedBoard` runs at ~310 states/sec. Whenever a new family times out in the scripted solver, prefer adding a small orthogonal trait to `GameRules` / `CompactBoard` in `src/game/solitaire_solver.cpp` (and narrow `hasCustomRules`) rather than cranking `--timeout-ms`.
6. **Tiny cleanup note:** There is a harmless unreachable duplicate `if (rules.foundationMode == FoundationMode::RankUp)` inside the `AltColorUp` block of `canMoveCards` in `solitaire_solver.cpp` (left untouched to avoid an extra rebuild after the 86/86 pass). Feel free to remove it next time `solitaire_solver.cpp` is edited.

---

## 6. Remaining Backlog

### A. 160 Planned Games (by Family)
**Named families (54):**
- `Clock` (6), `Simple Pairs` (5), `Gaps` (4), `Pyramid` (4)
- `Carpet` (3), `Four Seasons` (3), `Golf` (3)
- `Braid` (2), `Miss Milligan` (2)
- 22 singletons (1 each): `Alhambra`, `Archway`, `Backbone`, `Bisley`, `Calculation`, `Crazy Quilt`, `Crescent`, `FreeCell`, `Lady of the Manor`, `Little Spider`, `Mount Olympus`, `Odd and Even`, `Osmosis`, `Picture Gallery`, `Royal Cotillion`, `Sir Tommy`, `St. Helena`, `Sultan`, `Terrace`, `Windmill`, `Yukon`, `Zodiac`

**Unclassified (106):**
- Batch and classify these into existing/new structural families using `docs/games/catalog.json` as you go (e.g., via `wikipedia_url` + `search_web`).

### B. Optional Legacy Cleanup
- ~~**24 legacy implemented games missing VitePress docs**~~ — **Done** (156/156 documented; 0 missing).
- ~~**57 legacy games with `seed_status: "unverified"`**~~ — **Done** (54 `verified`, 2 multi-stage campaigns marked `not_applicable`, 1 `unverified`: `saratoga_canfield`). Updated `demo_seed`/`demo_seeds` in `.eats` (and mirrored to `web/games/`) for `black_hole_infinite` (`7, 37`), `napoleons_tomb` (`1, 2, 34`), `tam_o_shanter` (`20351, 22901`), `klondike_vegas` (promoted `25`), and `spider_1_suit` (promoted `9`).
- **Inline `Seed Status` lines** in the newly added `.md` pages (only `frog.md`, `fly.md`, `sly-fox.md`, and the 24 newly written legacy docs include them inline; `catalog.json` is the authoritative status).

---

## 7. Ready-to-Use Starter Prompts for a New Discussion

**Option 1 — Continue adding named families (recommended next step):**
> Read `GAME_EXPANSION_HANDOFF.md` and `.agents/skills/add-solitaire-game/SKILL.md`. Add the next planned solitaire families from `docs/games/catalog.json` — starting with **Clock (6)**, **Simple Pairs (5)**, **Gaps (4)**, and **Pyramid (4)** — including VitePress docs, manifest/web sync, strict catalog validation, and a `solcli.exe` seed audit.

**Option 2 — Finish all 54 remaining named-family games (good with `/goal`):**
> Read `GAME_EXPANSION_HANDOFF.md` and `.agents/skills/add-solitaire-game/SKILL.md`. Systematically implement, document, sync, and `solcli.exe`-verify all remaining named-family planned games in `docs/games/catalog.json`, batching by family and updating `GAME_EXPANSION_HANDOFF.md` when done.

**Option 3 — Legacy docs & seed cleanup *(completed)*:**
> Completed! Only `saratoga_canfield` remains `unverified` (1-pass Draw-3 full 52-card clear not found in seeds `1..46,500`).

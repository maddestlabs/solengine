---
name: add-solitaire-game
description: Step-by-step workflow for adding one or more solitaire games to SolEngine — covering rule verification, alias disambiguation, Eatscript authoring, VitePress documentation, manifest/catalog sync, validation, and batched solver seed auditing.
---

# Adding Solitaire Games to SolEngine

Follow this 5-step hybrid workflow whenever implementing new solitaire games. Use a **family-first** batch order (consolidating variants inside one `games/<family>.eats` file). Write **docs immediately** alongside each game/family batch; run **solver seed audits once at the end of each family batch**.

> **Policy reminder (`AGENTS.md`):** Never run automated test binaries (`*test*.exe`, `ctest`, `ninja test`, `build.ps1 -Test`, `--headless`, `--smoke-test`) or launch `solengine.exe`. **Mandatory exception:** `build\Release\solcli.exe` is pure-CPU (zero GPU/audio/windowing) and **must** be run in Step 5 for every newly added solver-verifiable game — always **sequentially** across games (never in parallel, since `solcli find` is already multithreaded internally).

---

## Step 1 — Research & Disambiguate

1. Check `docs/games/catalog.json` for an existing `planned` entry, `aliases`, or `disambiguations` match.
2. Verify exact rules and edge cases (deck count, deal counts, face-up vs. face-down, empty-column fill, group movement, empty-column stock deal restriction, redeal count/order, wrapping, worrying back) against primary references in `docs/games/REFERENCES.md` (and cross-check `tools/import_pysolfc.py` only for parameter auditing — **never** copy GPLv3 code or proprietary descriptions verbatim).
3. **Zero Unverified Citations Policy:**
   - Never guess or fabricate `year`, `wikipedia_url`, `other_engines.*.url`, `external_sources`, or book citation keys (`[Cadogan1870]`, `[Dick1883]`, `[Parlett1979]`, etc.) from memory.
   - Leave uncertain metadata `null` / empty rather than guessing.
   - Only add external URLs after verifying them live (or matching against an official index) and run `python tools/verify_references.py --game <id>` to confirm HTTP 200 and title match.
4. Handle naming conflicts:
   - Keep `id` immutable and unique for **one exact ruleset**.
   - Put only **exact synonyms** in `aliases` (no parenthetical qualifiers like `(related)` or `(variant)`).
   - Put distinct close variants or commonly mixed-up titles in `related` (`variant` / `confused_with`) and register true homonyms in top-level `disambiguations` in `docs/games/catalog.json`.
5. **Spatial Layout Verification (Wikipedia-first, PySolFC-fallback):**
   - Check Wikipedia / primary books first (because they capture traditional rotated and figurative layouts that PySolFC cannot rotate). If Wikipedia has no layout description, fall back to PySolFC / Goodsol / BVS to confirm pile arrangement.
   - Assign `layout_style` in `docs/games/catalog.json` from `{"columns", "fans", "grid", "triangle", "radial", "figurative"}`.
   - Set `solengine.layout_status`:
     - `"standard"` if verified as using a standard columnar/row layout (e.g., Klondike, FreeCell, Spider, Forty Thieves derivatives),
     - `"authentic"` if it has a distinctive non-columnar layout implemented via `on_layout(bw, bh)` + `set_zone_pose(...)` (or a dedicated native layout),
     - `"needs_custom_layout"` if it has a distinctive layout not yet implemented with `on_layout` (optionally add `solengine.layout_note` describing the target geometry),
     - `"unverified"` only for unaudited legacy entries.

---

## Step 2 — Implement in Eatscript

1. Edit `games/<family>.eats` (or create a new family file if introducing a brand-new archetype). Reuse shared parameterized helper functions wherever possible.
2. Double-check zone numbering against `src/game/solitaire_board.cpp`:
   - **Custom scripted `layout: "columns"`** (`freecells: 0`, non-native `variant_`): **always** allocates `0` Stock, `1` Waste *(unused if `deal_to_all_columns` or `none`)*, `2..2+F-1` Foundations, `2+F..2+F+T-1` Tableaus. Remaining undealt cards go into Stock (`0`).
   - **FreeCell layout** (`freecells > 0`, `layout != "canfield"`): allocates `0..FC-1` FreeCells, `FC..FC+F-1` Foundations, `FC+F..` Tableaus (all face-up; remaining undealt cards deal 1 per FreeCell; **no Stock**).
   - **Native `Spider` variants** (`spider_1_suit`, `spider_2_suits`, `spider_4_suits`, `spiderette` only): `0` Stock, `1..F` Foundations, `F+1..` Tableaus.
3. Verify card-count arithmetic: `len(tableau_deal_counts) == tableaus`, `sum(tableau_deal_counts) <= decks * 52` (and `== decks * 52` when `stock_deal_mode == "none"`).
4. Include `eval_heuristic`, all required lifecycle hooks, `demo_seed` / `demo_seeds` (use `2026` as placeholder until Step 5), and a complete `doc: { meta, aliases, goal, zones }` block.
5. Mirror the updated `.eats` file to `web/games/<family>.eats` (and `web-webgl/games/` if present).

---

## Step 3 — Document Immediately

1. Create `docs/games/<family>/<game>.md` using `docs/games/_TEMPLATE.md`.
   - Cite only verified keys from `docs/games/REFERENCES.md`; isolate folklore in a `> [!NOTE]` callout.
   - Fill in Setup & Deal, Play Mechanics, Rule Ambiguities & SolEngine Conventions, Zone Map & Callbacks, and Solver Considerations.
2. Update `docs/games/<family>/README.md` (lineage diagram, comparison table, shared architecture notes).

---

## Step 4 — Sync & Validate

1. Regenerate the manifest:
   ```powershell
   python tools/generate_games_manifest.py
   ```
2. Update `docs/games/catalog.json` for each added game:
   - Fill in `decks`, `mechanic`, `visibility`, `parent_game`, and verified `year` / `era` (leave uncertain years `null`).
   - Set `solengine.status` to `"documented"` (if Step 3 doc was written) or `"implemented"` (if doc is deferred).
   - Set `solengine.eatscript`, `solengine.doc`, `solengine.play_url`, and `solengine.seed_status`:
     - `"placeholder"` if awaiting `solcli` verification
     - `"not_applicable"` if `supports_solver: false`
     - `"verified"` once confirmed via `solcli`
   - Recompute `stats` (`implemented`, `documented`, `superseded`, `planned`).
3. Validate catalog integrity & check backlog:
   ```powershell
   python tools/validate_catalog.py --strict --todo
   ```
4. Run a static Python check verifying:
   - Helper functions before `sol.define_game` parse cleanly with `ast.parse`.
   - Every callback referenced in `sol.define_game` is defined.
   - Every `tableau_deal_counts` matches `tableaus` and `decks * 52`.

---

## Step 5 — Mandatory Batch Seed Audit (`solcli.exe`)

**Do not mark a solver-verifiable game or batch complete without at least one replay-verified solvable seed.** At the end of every game/family batch, run the pure-CPU seed finder CLI (`build\Release\solcli.exe`, zero GPU/audio/windowing) **sequentially** across each newly added game that does not set `supports_solver: False`:

```powershell
# Find and write at least 1 (or up to 5) replay-verified solvable seed(s) per new game
.\build\Release\solcli.exe find <game_id> --count 1 --start-seed 1 --max-attempts 150 --max-states 65000 --timeout-ms 1000 --write

# Or check a specific existing demo_seed directly
.\build\Release\solcli.exe check <game_id> <seed>
```

If a game times out or returns 0 wins in `solveScriptedBoard`:
- First verify the Eatscript rules and `eval_heuristic` have no bugs or unwinnable zone mappings, and try adjusting `--max-attempts` / `--max-states` / `--timeout-ms`.
- For deep 2-deck games that genuinely outrun `solveScriptedBoard`, add a compact native C++ solver in `src/game/solitaire_solver.cpp` and rebuild in **Release** mode (`cmake --build build --config Release --target solcli solengine`).
- If a game is genuinely pure-luck/zero-branching (`supports_solver: False`), set `solengine.seed_status = "not_applicable"`.
- Never silently leave a solver-verifiable game at `"placeholder"` — if blocked, explicitly call it out to the user and note the blocker.

After recording verified seeds:
1. Mirror updated `games/<family>.eats` to `web/games/<family>.eats` and re-run `python tools/generate_games_manifest.py`.
2. In `docs/games/catalog.json`, set `solengine.seed_status = "verified"` (and update the inline `Seed Status` line in the game's `.md` doc if present).
3. Re-run `python tools/validate_catalog.py --strict --todo` to confirm zero `placeholder` entries remain for the batch.

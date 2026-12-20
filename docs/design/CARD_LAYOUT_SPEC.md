# Open Card Layout Format (`card-layout/1`) — Specification & SolEngine Integration

> **Status:** Draft v1.0  
> **Scope:** A portable, text-based, resolution-independent standard for describing **both single-player solitaire and multiplayer card game layouts** (Hearts, Spades, Crazy Eights, Bridge, Poker, Rummy, etc.)—covering reusable **spatial blueprints** as well as **concrete tabletop snapshots** (exact card placements, stacks, fans, arcs, and rotations).

---

## 1. Design Goals & Principles

1. **100% Text-Based & Human-Readable:** Canonical UTF-8 JSON (`.sollayout.json` / `.clayout.json`), trivially parseable in C++, JS/TS, Python, and Rust with zero proprietary binary blobs.
2. **Aspect-Ratio & Resolution Independence:** All coordinates and fan offsets are expressed in **card-width units (`cw`)**, where `1.0` = one card width and `1.4` = one card height (standard poker aspect ratio `5:7`). Any renderer uniformly scales and centers the bounding box into its safe viewport.
3. **Geometry as the Occlusion Graph:** Pile poses `(x, y, rot, z)` define 2D Oriented Bounding Box (OBB) overlap and layer order directly. Layouts do not require brittle, manually authored blocking DAG tables.
4. **Two Composable Layers in One Format:**
   - **Layer 1 — Spatial Blueprint (Template):** Defines pile positions, rotations, layers, fanning vectors, semantic roles, and optional deal patterns. Can be dealt with any shuffled seed or loaded into rule-driven games.
   - **Layer 2 — Tabletop Snapshot (Concrete State):** Optionally attaches exact ordered `cards` to each pile using universal playing-card notation. Enables lossless **Free Table Save/Load**, exact deal sharing, and Chess-FEN-style puzzle positions.
5. **Engine-Agnostic Core:** No scripting code, game rules, turn order, scoring logic, shader references, or engine-specific UI state in the core schema. Engine extensions live strictly under an optional `ext` namespace.
6. **Zero-Overhead Multiplayer Support:** Seat ownership (`owner`), per-pile visibility (`visibility`), and curved hand fans (`arc`) are optional fields with solitaire-friendly defaults—so solitaire files stay completely minimal while multiplayer tables use the exact same format.

### Explicit Non-Goals (Scope Boundary)
To stay compact and adoptable across engines, `card-layout/1` deliberately **excludes**:
* Game rules, legal-move logic, turn order, trick-taking, betting, or scoring.
* Parametric multi-player layout formulas (e.g., *"auto-arrange for 2–8 players"*). A 4-player Hearts table and a 6-player Crazy Eights table are simply separate clean layout documents (or generated programmatically by the host engine).
* Rendering assets (themes, card art, shaders, audio, networking protocols).

---

## 2. Coordinate & Geometry Conventions

| Property | Units & Convention |
| --- | --- |
| **Card Unit (`cw`)** | `1.0` = card width, `1.4` = card height (`aspect = 1.4` default, overridable via `card_aspect`). |
| **Origin `(0, 0)`** | Center of the layout's bounding box (or top-left if `origin: "top_left"`). Default is `"center"`. |
| **Axes** | `+x` points right, `+y` points down (standard 2D screen/tabletop coordinates). |
| **Pile Anchor `(x, y)`** | Center of the base card in the pile. |
| **Rotation (`rot`)** | Clockwise degrees (`0` = upright, `90` = landscape right, `-45` = tilted left). Default `0`. |
| **Layer (`z`)** | Integer elevation / draw order. Higher `z` renders on top and blocks lower `z` when OBBs intersect. Default `0`. |
| **Fan Vectors (`fan`, `fan_down`, `fan_up`)** | `[dx, dy]` per card step in card-width units (`cw`), applied in the pile's local coordinate frame (or world frame when `fan_space: "world"`). `[0, 0]` = tight stack. |
| **Fan Arc (`arc`)** | Optional total angular sweep in degrees across the pile (default `0`). Cards in an arched fan distribute evenly from `-arc/2` to `+arc/2` around `rot` along a gentle curve (ideal for player hands in Hearts/Spades/Crazy Eights and curved solitaire fans). |
| **Canonical Seating (`seats`, `owner`)** | Seat `0` sits at South (`rot: 0`, bottom of table), proceeding clockwise (`1` = West, `2` = North, `3` = East for 4-player tables). A multiplayer client viewing from seat `S` simply rotates the table view to place seat `S` at the bottom and renders `visibility: "owner"` piles face-down whenever `owner != S`. |

---

## 3. Card Token Notation

Used in each pile's optional `cards` array (ordered **bottom-to-top**):

| Token Pattern | Meaning | Examples |
| --- | --- | --- |
| `<Rank><Suit>` | Face-up standard card | `AS`, `2H`, `TD`, `JC`, `QH`, `KS` |
| `~<Rank><Suit>` | Face-down standard card | `~AS`, `~7C`, `~TD` |
| `JB` / `JR` | Face-up Black Joker / Red Joker | `JB`, `JR` |
| `~JB` / `~JR` | Face-down Black Joker / Red Joker | `~JB`, `~JR` |
| `<Card>#<N>` | Optional 1-based deck copy disambiguator (multi-deck) | `AS#2`, `~KH#3` |

* **Ranks:** `A`, `2`, `3`, `4`, `5`, `6`, `7`, `8`, `9`, `T` (Ten; parsers may also accept `10`), `J`, `Q`, `K`.
* **Suits:** `S` (Spades), `H` (Hearts), `D` (Diamonds), `C` (Clubs).
* **Case:** Canonical uppercase (`AS`, `~TD`, `JB`), parsers should accept case-insensitive input.

---

## 4. Schema Reference (`card-layout/1`)

### Root Object

| Field | Type | Required | Default | Description |
| --- | --- | --- | --- | --- |
| `spec` | `string` | **Yes** | — | Must be `"card-layout/1"`. |
| `name` | `string` | No | `""` | Human-readable layout title. |
| `author` | `string` | No | `""` | Creator name or handle. |
| `description` | `string` | No | `""` | Short summary of the layout or puzzle. |
| `tags` | `string[]` | No | `[]` | Searchable keywords (e.g. `["pyramid", "layered", "2-deck"]`). |
| `mode` | `string` | No | `"auto"` | `"template"` (blueprint only), `"snapshot"` (exact cards), or `"auto"` (inferred from presence of `cards`). |
| `fit` | `string` | No | `"uniform"` | `"uniform"` (preserve exact relative geometry & overlaps) or `"responsive"` (allow engine edge-anchoring). |
| `origin` | `string` | No | `"center"` | `"center"` or `"top_left"`. |
| `card_aspect` | `number` | No | `1.4` | Card height / width ratio used when authoring. |
| `decks` | `integer` | No | `1` | Nominal number of 52-card decks. |
| `jokers` | `integer` | No | `0` | Total Joker count across the table. |
| `seats` | `integer` | No | `1` | Number of player seats around the table (`1` for solitaire; e.g. `4` for Hearts/Spades). |
| `seed` | `integer` | No | `0` | Optional deal RNG seed (for reproducibility). |
| `piles` | `Pile[]` | **Yes** | — | Ordered list of piles/zones/loose cards on the table. |
| `ext` | `object` | No | `{}` | Namespaced engine-specific extensions (e.g. `ext.solengine`). |

### Pile Object (`piles[i]`)

| Field | Type | Required | Default | Description |
| --- | --- | --- | --- | --- |
| `id` | `string` | No | `"p<i>"` | Stable identifier (e.g. `"stock"`, `"tab_0"`, `"hand_s"`, `"trick_0"`). |
| `role` | `string` | No | `"tableau"` | Semantic role: `"tableau"`, `"foundation"`, `"stock"`, `"waste"`, `"freecell"`, `"reserve"`, `"hand"`, `"trick"`, `"meld"`, `"discard"`, `"kitty"`, `"loose"`. |
| `owner` | `integer` | No | `null` | Optional `0`-based seat index (`0..seats-1`). Omit or `null` for shared table piles. |
| `visibility` | `string` | No | `"public"` | `"public"` (everyone sees face-up cards), `"owner"` (only owning seat sees faces; others see backs), or `"hidden"` (face-down to all). |
| `x` | `number` | **Yes** | — | Center X in card-width units (`cw`). |
| `y` | `number` | **Yes** | — | Center Y in card-width units (`cw`). |
| `rot` | `number` | No | `0.0` | Clockwise rotation in degrees. |
| `z` | `integer` | No | `0` | Layer / draw order (higher renders on top). |
| `slot` | `boolean` | No | `true` | Whether to render an empty-slot outline when the pile has 0 cards (`false` for loose cards / pyramids / tricks). |
| `fan` | `[dx, dy]` | No | `[0, 0]` | Uniform per-card fan offset in `cw` (used when face-up/down share the same step). |
| `fan_down` | `[dx, dy]` | No | *(from `fan`)* | Optional per-card offset in `cw` for face-down cards. |
| `fan_up` | `[dx, dy]` | No | *(from `fan`)* | Optional per-card offset in `cw` for face-up cards. |
| `arc` | `number` | No | `0.0` | Optional total angular fan sweep in degrees (for curved hands and radial fans). |
| `deal` | `object` | No | `null` | Template deal instruction: `{ "count": N, "face": "down" \| "up" \| "top_up" \| "pattern", "pattern": "DDDDU" }`. |
| `cards` | `string[]` | No | `null` | Concrete bottom-to-top card tokens (Layer 2 snapshot). |
| `ext` | `object` | No | `{}` | Optional per-pile engine extensions (e.g. SolEngine RPG card stats/tags). |

---

## 5. Canonical Examples

### A. Reusable Layout Template (TriPeaks Mini-Pyramid — No Concrete Cards)
```json
{
  "spec": "card-layout/1",
  "name": "Twin Peaks",
  "fit": "uniform",
  "decks": 1,
  "piles": [
    { "id": "stock", "role": "stock", "x": -1.2, "y": 2.1, "slot": true, "deal": { "count": 46, "face": "down" } },
    { "id": "waste", "role": "foundation", "x": 0.0, "y": 2.1, "slot": true, "deal": { "count": 1, "face": "up" } },

    { "id": "p0", "role": "tableau", "x": -1.2, "y": -0.7, "z": 0, "slot": false, "deal": { "count": 1, "face": "down" } },
    { "id": "p1", "role": "tableau", "x":  1.2, "y": -0.7, "z": 0, "slot": false, "deal": { "count": 1, "face": "down" } },

    { "id": "p2", "role": "tableau", "x": -1.8, "y":  0.0, "z": 1, "slot": false, "deal": { "count": 1, "face": "up" } },
    { "id": "p3", "role": "tableau", "x": -0.6, "y":  0.0, "z": 1, "slot": false, "deal": { "count": 1, "face": "up" } },
    { "id": "p4", "role": "tableau", "x":  0.6, "y":  0.0, "z": 1, "slot": false, "deal": { "count": 1, "face": "up" } },
    { "id": "p5", "role": "tableau", "x":  1.8, "y":  0.0, "z": 1, "slot": false, "deal": { "count": 1, "face": "up" } }
  ]
}
```

### B. Free Table Snapshot (Exact Cards, Rotations, Fans & Jokers)
```json
{
  "spec": "card-layout/1",
  "name": "My Tarot-Style Cross",
  "mode": "snapshot",
  "fit": "uniform",
  "decks": 1,
  "jokers": 2,
  "piles": [
    {
      "id": "center_base",
      "role": "loose",
      "x": 0.0, "y": 0.0, "rot": 0, "z": 1,
      "slot": false,
      "cards": ["QH"]
    },
    {
      "id": "center_cross",
      "role": "loose",
      "x": 0.0, "y": 0.0, "rot": 90, "z": 2,
      "slot": false,
      "cards": ["AS"]
    },
    {
      "id": "fan_right",
      "role": "tableau",
      "x": 2.0, "y": 0.0, "rot": 0, "z": 3,
      "slot": false,
      "fan_down": [0, 0.14],
      "fan_up": [0, 0.28],
      "cards": ["~7C", "~TD", "JB", "JR"]
    },
    {
      "id": "draw_deck",
      "role": "stock",
      "x": -2.4, "y": 0.0, "rot": -5, "z": 0,
      "slot": true,
      "cards": ["~2S", "~9H", "~KC"]
    }
  ]
}
```

### C. Multiplayer Card Game Template (4-Player Spades / Hearts)
```json
{
  "spec": "card-layout/1",
  "name": "4-Player Spades",
  "fit": "uniform",
  "seats": 4,
  "decks": 1,
  "piles": [
    { "id": "hand_s",  "role": "hand",  "owner": 0, "visibility": "owner", "x":  0.0, "y":  2.4, "rot":   0, "slot": false, "fan": [0.32, 0], "arc": 18, "deal": { "count": 13, "face": "up" } },
    { "id": "hand_w",  "role": "hand",  "owner": 1, "visibility": "owner", "x": -3.2, "y":  0.0, "rot":  90, "slot": false, "fan": [0.22, 0], "arc": 14, "deal": { "count": 13, "face": "up" } },
    { "id": "hand_n",  "role": "hand",  "owner": 2, "visibility": "owner", "x":  0.0, "y": -2.4, "rot": 180, "slot": false, "fan": [0.22, 0], "arc": 14, "deal": { "count": 13, "face": "up" } },
    { "id": "hand_e",  "role": "hand",  "owner": 3, "visibility": "owner", "x":  3.2, "y":  0.0, "rot": 270, "slot": false, "fan": [0.22, 0], "arc": 14, "deal": { "count": 13, "face": "up" } },
    { "id": "trick_s", "role": "trick", "owner": 0, "x":  0.0, "y":  0.7, "rot":  0, "slot": false },
    { "id": "trick_w", "role": "trick", "owner": 1, "x": -0.9, "y":  0.0, "rot": 90, "slot": false },
    { "id": "trick_n", "role": "trick", "owner": 2, "x":  0.0, "y": -0.7, "rot":  0, "slot": false },
    { "id": "trick_e", "role": "trick", "owner": 3, "x":  0.9, "y":  0.0, "rot": 90, "slot": false }
  ]
}
```

### D. Multiplayer Draw/Discard Template (4-Player Crazy Eights)
```json
{
  "spec": "card-layout/1",
  "name": "4-Player Crazy Eights",
  "fit": "uniform",
  "seats": 4,
  "decks": 1,
  "piles": [
    { "id": "stock",   "role": "stock",   "visibility": "hidden", "x": -0.65, "y": 0.0, "slot": true, "deal": { "count": 31, "face": "down" } },
    { "id": "discard", "role": "discard", "visibility": "public", "x":  0.65, "y": 0.0, "slot": true, "deal": { "count": 1,  "face": "up" } },
    { "id": "hand_s",  "role": "hand",    "owner": 0, "visibility": "owner", "x":  0.0, "y":  2.3, "rot":   0, "slot": false, "fan": [0.35, 0], "arc": 14, "deal": { "count": 5, "face": "up" } },
    { "id": "hand_w",  "role": "hand",    "owner": 1, "visibility": "owner", "x": -3.1, "y":  0.0, "rot":  90, "slot": false, "fan": [0.25, 0], "arc": 10, "deal": { "count": 5, "face": "up" } },
    { "id": "hand_n",  "role": "hand",    "owner": 2, "visibility": "owner", "x":  0.0, "y": -2.3, "rot": 180, "slot": false, "fan": [0.25, 0], "arc": 10, "deal": { "count": 5, "face": "up" } },
    { "id": "hand_e",  "role": "hand",    "owner": 3, "visibility": "owner", "x":  3.1, "y":  0.0, "rot": 270, "slot": false, "fan": [0.25, 0], "arc": 10, "deal": { "count": 5, "face": "up" } }
  ]
}
```

---

## 6. Compact Share Code (Optional Clipboard Transport)

While `.sollayout.json` is the canonical file format for disk, version control, and tooling, players also benefit from a single-line clipboard code (similar to SolEngine's `deal:layout` seeds or Chess FEN):

```text
CL1:<base64url(deflate_raw(minified_json))>
```

* Prefix `CL1:` identifies `card-layout/1` compressed payloads.
* Typical 52-card Free Table snapshots compress to ~250–450 ASCII characters—small enough to paste directly into chat, Discord, or bug reports.
* Paste handlers accept **either** raw JSON (starting with `{`) **or** a `CL1:...` share code seamlessly.

---

## 7. SolEngine Implementation Map

SolEngine already has almost every primitive needed—no third-party libraries are required because `src/game/session_manager.cpp` already uses SolEngine's built-in `json::Object` / `json::Array` / `json::Value` serializer.

### A. Exact Field Mapping (`Pile` & `Card` ↔ `card-layout/1`)

From [solitaire_types.hpp](file:///c:/git/solengine/include/solengine/solitaire_types.hpp):

| SolEngine Field | Direction | `card-layout/1` Field & Conversion |
| --- | --- | --- |
| `Pile::x`, `Pile::y` (pixels, top-left or center) | Export | Convert to pile center, subtract layout bounding-box centroid `(cx, cy)`, divide by `cardW_`. |
| `x`, `y` (`cw`) | Import | Compute rotated OBB bounds of all piles (including fanned extents), uniformly scale & center into safe viewport via the same math as `layout_apply()`. |
| `Pile::angle` (radians) | Both | `rot = angle * (180.0 / pi)` (and inverse on import). |
| `Pile::zIndex` | Both | `z` (direct 1:1 integer mapping). |
| `Pile::showSlot` | Both | `slot` (direct boolean). |
| `Pile::type` / `Pile::role` | Both | Map `PileType::{Stock, Waste, Foundation, Tableau, FreeCell}` ↔ `role`; in Free Table, `"sandbox"` → `"loose"`, `"sandbox_slot"` → `"foundation"`/`"tableau"` with `slot: true`. |
| `Pile::fanDirX/Y`, `customFanStepDown/Up`, `fanOffsetDown/Up` | Export | `stepDown = (customFanStepDown > 0 ? customFanStepDown : fanOffsetDown) / cardW_`; `fan_down = [fanDirX * stepDown, fanDirY * stepDown]` (same for `fan_up`). |
| `fan`, `fan_down`, `fan_up` | Import | Extract unit direction `(fanDirX, fanDirY)` and magnitude `mag * cardW_` → `customFanStepDown` / `customFanStepUp`. |
| `Card::{suit, rank, faceUp, tags}` | Both | Encode/decode token (`~` if `!faceUp`; `"JB"` if `hasTag("joker") && suit == Spades`; `"JR"` if `hasTag("joker") && suit == Hearts`; else `<Rank><Suit>`). |
| `Card::stats` / extra `Card::tags` | Both | Stored under optional `pile.ext.solengine.card_meta[i]` only when non-empty. |

### B. New Standalone C++ Module (`card_layout_codec.hpp` / `.cpp`)
Design `include/solengine/card_layout_codec.hpp` and `src/game/card_layout_codec.cpp` as a **clean, self-contained C++ data model + JSON codec** so it can be reused verbatim in a future general multiplayer card-game engine:
* `CardLayoutDoc` & `CardLayoutPile` structs store the complete `card-layout/1` schema—including `seats`, `owner`, `visibility`, `arc`, `deal`, `cards`, and `ext`—with lossless round-trip fidelity (even for fields SolEngine's 1-player Free Table doesn't actively mask).
* `std::string serializeCardLayoutJson(const CardLayoutDoc& doc, bool prettyPrint = true)`
* `bool parseCardLayoutJson(const std::string& jsonText, CardLayoutDoc& outDoc, std::string* outError = nullptr)`
* Thin SolEngine adapter helpers:
  - `CardLayoutDoc exportBoardToCardLayout(const SolitaireBoard& board, const CardLayoutExportOptions& opts)` (`opts.includeCards`: `true` for **Exact Table Snapshot**, `false` for **Reusable Template** that auto-generates `deal` counts/orientations).
  - `bool SolitaireBoard::sandboxLoadCardLayout(const CardLayoutDoc& doc, uint32_t dealSeed)` — restores exact cards, poses, rotations, fans, and `zIndex` if `cards` are present, or deals a fresh shuffled deck from `deal` counts/orientations if it's a template (pushing a `sandboxPushUndo()` snapshot first, mirroring `sandboxLoadGameLayout` in [solitaire_board.cpp](file:///c:/git/solengine/src/game/solitaire_board.cpp#L4904-L4968)).

### C. Free Table UI & File Storage
1. **Saved Layouts Folder:** Store user layouts in the user data directory under `layouts/*.sollayout.json` (plus optional bundled example layouts under `assets/layouts/`).
2. **Free Table Tray ([solitaire_board.cpp](file:///c:/git/solengine/src/game/solitaire_board.cpp#L5020-L5033)):**
   - Add **`SAVE LAYOUT...`** button (`sandbox:save_layout`): prompts for a name and toggle (`Save Exact Cards` vs `Save as Template`), writes `layouts/<slug>.sollayout.json`, and offers a one-click **Copy to Clipboard** action.
   - Extend **`LOAD LAYOUT...`** (`sandbox:load_layout`): shows two tabs/sections — **My Saved Layouts** (from `layouts/*.sollayout.json` + **Paste from Clipboard**) and **Game Layouts** (existing built-in SolEngine games).
   - Add **`EXPORT TEMPLATE`** option on any built-in game (or in Free Table after loading a game) to dump any SolEngine layout to `.sollayout.json`.

### D. Unifying with EatScript Games (WYSIWYG Layout Editor Payoff)
Expose two small bindings in `ScriptRuleEngine` (`src/game/script_rule_engine.cpp`):
* `layout_load_json(json_str)` — populates the existing `layout_add(ux, uy, deg, z)` buffer directly from a `card-layout/1` document.
* `layout_load_file(path)` — loads a `.sollayout.json` file from `layouts/` or `assets/layouts/`.

With those two bindings, **Free Table becomes a visual WYSIWYG Layout Editor for SolEngine**:
* Arrange cards freely in Free Table → Save as Template → immediately load that layout into *Memory*, *TriPeaks*, *Mahjong*, *Pyramid*, *Black Hole*, or any custom `.eats` game, with automatic 2D OBB blocking and solver support.

---

## 8. Phased Rollout Plan

| Phase | Deliverable | Value Unlocked |
| --- | --- | --- |
| **Phase 1: Codec + Free Table Save/Load** | `card_layout_codec.{hpp,cpp}`, `sandboxExportLayout` / `sandboxLoadCardLayout`, `SAVE LAYOUT...` & `LOAD LAYOUT...` in Free Table + Clipboard Copy/Paste. | Full text-based save/load & sharing for Free Table (both exact snapshots and dealable templates). |
| **Phase 2: EatScript Bridge** | `layout_load_json()` / `layout_load_file()` in `ScriptRuleEngine`, plus "Play This Layout In..." option (Memory / TriPeaks / Mahjong / Pyramid / Black Hole). | Free Table becomes a WYSIWYG level editor for SolEngine's clearing & matching games. |
| **Phase 3: Open Standard Packaging** | Publish `card-layout/1` JSON Schema, 10–15 canonical game examples, `CL1:` compressed share codes, and a tiny Mahjong `.lay` → `card-layout/1` converter. | External portability and adoption as an open community standard. |

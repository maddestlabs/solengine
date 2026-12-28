---
id: "simple_simon"
name: "Simple Simon"
aka: []
family: "Spider"
ancestor: "spider_4_suits"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
video: null
---

# Simple Simon

> **One-line summary:** Open single-deck Spider puzzle with no stock — all 52 cards are dealt face-up across 10 columns (three 8s, then 7 down to 1).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `simple_simon` |
| **Family** | [Spider](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open *(perfect information)* |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Simple Simon](https://solitaireengine.org/?game=simple_simon) |

---

## 1. History & Lineage

- **Origins & Popularity:** A compact open-information Spider puzzle widely popularized through early computer solitaire suites (including PySol/PySolFC, BVS, and Pretty Good Solitaire) `[PySolFC]`, `[GoodsolPGS]`.
- **Nomenclature & Aliases:** Consistently titled *Simple Simon*.
- **Lineage:** Combines [Spider](./spider.md)'s in-tableau King-to-Ace suit-building rules with a full-information, no-stock deal reminiscent of FreeCell-era puzzles. Because all 52 cards are visible from move one, success is almost purely determined by strategic column-clearing.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (4 suits).
- **Zones:**
  - **Foundations (`2..5`):** 4 empty discard slots for completed King-to-Ace runs. *(Zones `0` and `1` are empty Stock/Waste slots from the generic `columns` layout.)*
  - **Tableau (`6..15`):** 10 columns, **all face-up** — the first 3 columns contain 8 cards each, and the remaining 7 columns step down from 7 cards to 1 card (`[8, 8, 8, 7, 6, 5, 4, 3, 2, 1]` = 52 cards).

### Play Mechanics
- **Foundations:** Completed 13-card King-to-Ace sequences of the **same suit** automatically sweep to an empty Foundation slot (`+100` score). No worrying back.
- **Tableau:**
  - **Build:** Down by rank **regardless of suit** (no wrapping).
  - **Move:** Single cards or face-up **descending same-suit** runs may move together.
  - **Empty spaces:** Any single card or legal same-suit run may fill an empty column.
- **Stock / Redeals:** None (`stock_deal_mode: "none"`).

### Win & Loss Conditions
- **Victory:** All 4 complete King-to-Ace same-suit runs moved to Foundations (52 cards).
- **Loss / Deadlock:** No productive legal moves remain.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Foundation sweep | Manual drag vs. automatic removal upon completing K→A in suit | **Automatic sweep** on `on_turn_end` |
| Empty column fill | Any card or same-suit run | **Any card or legal same-suit run** |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Stock / Waste *(unused)* | Empty; allocated by generic `columns` layout |
| `2..5` | Foundations | 4 completed-run slots |
| `6..15` | Tableau | 10 columns (`8,8,8,7,6,5,4,3,2,1`), all face-up |

### Callbacks & Shared Helpers
Defined in [games/spider.eats](../../../games/spider.eats):
- `eval_heuristic`: `ss_eval` → `spider_eval(2, 5, 6, 15, 1500, 90, 0, 45)`
- `can_pick`: `ss_can_pick` → `spider_can_pick(6, 15, z, i)`
- `can_drop`: `ss_can_drop` → `spider_can_drop(6, 15, from_z, i, to_z)`
- `on_turn_end`: `ss_on_turn_end` → `spider_on_turn_end(2, 5, 6, 15)`
- `get_status`: `ss_status` → `spider_status(2, 5)`

---

## 4. Solver Considerations

- **Information Visibility:** Fully open (perfect information — ideal for `solcli` and benchmark studies).
- **Heuristic:** `ss_eval` boosts the empty-column weight (`+90`) and drops the hidden-card penalty (`0`), since opening 1–2 empty columns is the primary gateway to rearranging deep mixed-suit stacks.
- **Branching & Traps:** High reversible-move count once empty columns exist; transposition-table hashing and symmetry between empty columns are key.
- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find simple_simon --write`.

---

## 5. References

- `[PySolFC]` — Simple Simon reference implementation. See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — Simple Simon rules reference. See [REFERENCES.md](../REFERENCES.md).
- `[BlakeGent2019]` — General solitaire solver methodology. See [REFERENCES.md](../REFERENCES.md).

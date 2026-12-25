---
id: "spiderwort"
name: "Spiderwort"
aka: []
family: "Spider"
ancestor: "spider_4_suits"
decks: 3
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
video: null
---

# Spiderwort

> **One-line summary:** Boris Sandberg's grand three-deck Spider (156 cards) — 13 columns (six 6s, seven 5s), an 85-card stock, and 12 complete King-to-Ace runs to assemble.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `spiderwort` |
| **Family** | [Spider](./README.md) |
| **Decks** | 3 (156 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Spiderwort](https://solitaireengine.org/?game=spiderwort) |

---

## 1. History & Lineage

- **Origin & Creator:** Modern three-deck Spider variant invented by Boris Sandberg `[BVSSolitaire]`.
- **Nomenclature & Aliases:** Titled *Spiderwort* (named after the flowering plant genus *Tradescantia* / a playful nod to the Spider lineage).
- **Lineage:** Scales classic 2-deck [Spider](./spider.md) up to 3 decks (156 cards, 13 columns, 12 foundations) while preserving Spider's exact movement and empty-column stock-deal rules.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 3 standard 52-card decks (156 cards, 4 suits).
- **Zones:**
  - **Stock (`0`):** 85 cards face-down (`6 × 13 = 78`, plus a final partial deal of **7** cards).
  - **Foundations (`2..13`):** 12 empty discard slots for completed King-to-Ace runs. *(Zone `1` is an unused Waste slot.)*
  - **Tableau (`14..26`):** 13 columns — the first 6 columns contain 6 cards each, and the remaining 7 columns contain 5 cards each (`[6×6, 5×7]` = 71 cards). Only the top card of each column starts face-up.

### Play Mechanics
- **Foundations:** Completed 13-card King-to-Ace sequences of the **same suit** automatically sweep to an empty Foundation slot (`+100` score). No worrying back.
- **Tableau:**
  - **Build:** Down by rank **regardless of suit** (no wrapping).
  - **Move:** Single cards or face-up **descending same-suit** runs may move together.
  - **Empty spaces:** Any single card or legal same-suit run may fill an empty column.
- **Stock / Redeals:** Clicking the Stock deals 1 face-up card onto each of the 13 Tableau columns. **All 13 columns must be non-empty** before dealing from the Stock. No redeals.

### Win & Loss Conditions
- **Victory:** All 12 complete King-to-Ace same-suit runs moved to Foundations (156 cards).
- **Loss / Deadlock:** No productive legal moves remain after the Stock is exhausted (or cannot be dealt while an empty column cannot be filled).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Dealing with empty columns | Strictly prohibited (standard Spider rule) | **Strictly prohibited** (`allow_empty = False`) |
| Final 7-card stock deal | Dealt left-to-right onto columns 1–7 | **Columns 1–7** (`zone 14..20`) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 85 cards; `deal_to_all_columns` (`stock_deal_count: 13`) |
| `1` | Waste *(unused)* | Allocated by generic `columns` layout |
| `2..13` | Foundations | 12 completed-run slots |
| `14..26` | Tableau | 13 columns (`6×6, 5×7`), top card face-up |

### Callbacks & Shared Helpers
Defined in [games/spider.eats](../../../games/spider.eats):
- `eval_heuristic`: `sw_eval` → `spider_eval(2, 13, 14, 26, 1500, 80, 25, 45)`
- `can_pick`: `sw_can_pick` → `spider_can_pick(14, 26, z, i)`
- `can_drop`: `sw_can_drop` → `spider_can_drop(14, 26, from_z, i, to_z)`
- `on_stock_click`: `sw_on_stock` → `spider_on_stock(14, 26, False)`
- `on_turn_end`: `sw_on_turn_end` → `spider_on_turn_end(2, 13, 14, 26)`
- `get_status`: `sw_status` → `spider_status(2, 13)`

### Edge Cases & Engine Notes
- Uses `decks: 3` (engine clamps `decks` to `1..8`), `foundations: 12` (clamped `0..16`), and `tableaus: 13` (clamped `0..104`).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (58 face-down tableau cards + 85 face-down stock cards).
- **Branching & Traps:** Largest search space in the Spider family (156 cards, 12 runs, 13 columns, 3 copies of every card). Requires generous solver state budgets during seed auditing.
- **Heuristic:** `sw_eval` uses the 4-suit Spider weights (`+1500` run, `+80` empty column, `-25` hidden card, `+45` same-suit adjacency).
- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find spiderwort --write`.

---

## 5. References

- `[BVSSolitaire]` — Spiderwort rules and attribution to Boris Sandberg. See [REFERENCES.md](../REFERENCES.md).

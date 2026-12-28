---
id: "will_o_the_wisp"
name: "Will o' the Wisp"
aka: []
family: "Spider"
ancestor: "spiderette"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
video: null
---

# Will o' the Wisp

> **One-line summary:** Compact single-deck Spider invented by Albert H. Morehead and Geoffrey Mott-Smith — 7 uniform columns of 3 cards (top face-up) plus a 31-card stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `will_o_the_wisp` |
| **Family** | [Spider](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Will o' the Wisp](https://solitaireengine.org/?game=will_o_the_wisp) |

---

## 1. History & Lineage

- **Earliest Known Print Appearance:** Invented by Albert H. Morehead and Geoffrey Mott-Smith in *The Complete Book of Solitaire and Patience Games* (1949) `[MoreheadMottSmith1949]`.
- **Nomenclature & Aliases:** Uniformly published as *Will o' the Wisp* across classic and digital compendiums `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[GoodsolPGS]`.
- **Lineage:** Direct sibling of [Spiderette](./spiderette.md) in the [Spider](./README.md) family. Instead of Spiderette's Klondike-style triangular deal (`1..7`), it flattens the tableau to 7 columns of 3 cards (like Westcliff's opening) so fewer cards start buried while the stock grows to 31 cards.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (4 suits).
- **Zones:**
  - **Stock (`0`):** 31 cards face-down.
  - **Foundations (`2..5`):** 4 empty discard slots for completed King-to-Ace runs. *(Zone `1` is an unused Waste slot allocated by the generic `columns` layout.)*
  - **Tableau (`6..12`):** 7 columns of 3 cards each (21 cards total). In each column, the bottom 2 cards are face-down and the top card is face-up (`[3, 3, 3, 3, 3, 3, 3]`).

### Play Mechanics
- **Foundations:** Completed 13-card King-to-Ace sequences of the **same suit** built on the tableau automatically sweep to an empty Foundation slot (`+100` score). No worrying back.
- **Tableau:**
  - **Build:** Down by rank **regardless of suit** (no wrapping).
  - **Move:** Single cards or face-up **descending same-suit** runs may move together.
  - **Empty spaces:** Any single card or legal same-suit run may fill an empty column.
- **Stock / Redeals:** Clicking the Stock deals 1 face-up card onto each of the 7 Tableau columns (`4 × 7 = 28`, followed by a final partial deal of **3** cards onto the first 3 columns). **All 7 columns must be non-empty** before dealing from the Stock. No redeals.

### Win & Loss Conditions
- **Victory:** All 4 complete King-to-Ace same-suit runs moved to Foundations (52 cards).
- **Loss / Deadlock:** No productive legal moves remain and the Stock is exhausted (or cannot be dealt because an empty column cannot be filled).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Initial column depth | 3 cards per column (21 dealt, standard `[MoreheadMottSmith1949]`) vs. 4 cards (28 dealt) | **3 cards per column** (`[3, 3, 3, 3, 3, 3, 3]`) |
| Dealing with empty columns | Strictly prohibited vs. allowed when fewer cards remain than columns | **Strictly prohibited** while any column is empty |
| Final 3-card stock deal | Dealt left-to-right onto columns 1–3 | **Columns 1–3** (`zone 6..8`) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 31 cards; `deal_to_all_columns` (`stock_deal_count: 7`) |
| `1` | Waste *(unused)* | Allocated by generic `columns` layout |
| `2..5` | Foundations | 4 completed-run slots |
| `6..12` | Tableau | 7 columns, 3 cards each (top face-up) |

### Callbacks & Shared Helpers
Defined in [games/spider.eats](../../../games/spider.eats):
- `eval_heuristic`: `wow_eval` → `spider_eval(2, 5, 6, 12, 1000, 40, 15, 25)`
- `can_pick`: `wow_can_pick` → `spider_can_pick(6, 12, z, i)`
- `can_drop`: `wow_can_drop` → `spider_can_drop(6, 12, from_z, i, to_z)`
- `on_stock_click`: `wow_on_stock` → `spider_on_stock(6, 12, False)`
- `on_turn_end`: `wow_on_turn_end` → `spider_on_turn_end(2, 5, 6, 12)`
- `get_status`: `wow_status` → `spider_status(2, 5)`

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (14 face-down tableau cards + 31 face-down stock cards).
- **Heuristic:** Strongly rewards completed runs (`+1000`), empty columns (`+40`), and same-suit adjacencies (`+25` vs. `+5` off-suit), while penalizing face-down cards (`-15`).
- **Branching & Traps:** Moderate branching factor; 4-suit single-deck Spider games are notoriously tight, so avoiding premature off-suit stacking before clearing an empty column is essential. Because 31 cards sit in the stock, the 4 full deals create sharp state-space transitions.
- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find will_o_the_wisp --write`.

---

## 5. References

- `[MoreheadMottSmith1949]` — Original publication of *Will o' the Wisp*. See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — Spider-family classification. See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — Standard digital rules confirmation (3-card columns, 31-card stock). See [REFERENCES.md](../REFERENCES.md).

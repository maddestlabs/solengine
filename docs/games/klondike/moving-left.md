---
id: "moving_left"
name: "Moving Left"
aka: []
family: "Klondike"
ancestor: "gargantua"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Moving Left

> **One-line summary:** A two-deck, 10-column Klondike variant where emptying any tableau pile automatically shifts all face-up cards from its right neighbor left to fill the gap.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `moving_left` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open *(45 face-down tableau cards + 49-card Stock)* |
| **Status** | `implemented` |
| **Seed Status** | `verified` *(seed `10`)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Moving Left](https://solitaireengine.org/?game=moving_left) |

---

## 1. History & Lineage

- **Nomenclature & Reference Coverage:** Documented in `[PySolFC]`, `[WolterSolitaire]` (Politaire), and `[GoodsolPGS]`.
- **Lineage:** A two-deck descendant of [Klondike](./klondike.md) (closely related to [Gargantua](./gargantua.md) and [Big Harp](./big-harp.md)), distinguished by its automatic leftward column-shift rule.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau (10 columns):** Dealt in a Klondike triangle (`1, 2, 3, 4, 5, 6, 7, 8, 9, 10` = 55 cards), with only the top card of each column face-up.
- **Foundations (8 piles):** Start empty.
- **Stock & Waste:** Remaining 49 cards form the Stock.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King. Cards placed on Foundations do not return to play.
- **Tableau:** Build down in alternating colors. Ordered alternating-color sequences move together as a unit.
- **Auto-Shift Left Rule:** Whenever a tableau column (`1..9`) becomes completely empty, **all face-up cards** on the column immediately to its right automatically shift left into the empty space (uncovering and flipping any face-down card beneath them). If no cards exist to the right (such as an empty rightmost column), the space remains empty and may only be filled by a **King** (or a sequence headed by a King) `[PySolFC]`, `[GoodsolPGS]`.
- **Stock & Waste:** Draw 1 card at a time from Stock to Waste. **No redeals** (1 pass only) `[PySolFC]`.

### Win & Loss Conditions
- **Victory:** All 104 cards moved to the 8 Foundations.
- **Loss / Deadlock:** Stock is exhausted and no productive legal moves remain.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| **Cascading empty columns** | If shifting empties column `k+1`, column `k+2`'s face-up cards shift into `k+1` | Handled left-to-right in `mleft_on_turn_end()` |
| **Worrying back from Foundations** | Disallowed in `[WolterSolitaire]` | Disallowed (`mleft_can_pick` excludes `2..9`) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 49 cards; Draw 1 to Waste, 0 redeals |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | 8 suit-up A→K foundations |
| `10..19` | Tableau | 10 triangle columns (`1..10`); auto-shift face-up cards left on empty |

### Callbacks & Shared Helpers
- `eval_heuristic`: `d10_eval` — foundation progress minus hidden-card penalty across `10..19`.
- `can_pick`: `mleft_can_pick` — top of Waste or ordered alternating-color run on `10..19`.
- `can_drop`: `d10_can_drop` — delegates to `kv_can_drop(2, 9, 10, 19, "alt_color", "king", False, False, ...)`.
- `on_stock_click`: `wh_stock` — `kv_stock_waste(1, 0)`.
- `on_turn_end`: `mleft_on_turn_end` — flips newly exposed face-down cards, then cascades face-up runs left into empty columns.
- `get_status`: `d2_status` — victory at 104 foundation cards.

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (45 hidden tableau cards + 49-card Stock).
- **Branching Factor:** High (2 decks, 10 columns, 49 single-pass Stock draws); auto-shifting reduces empty-column symmetry but creates non-local side effects on turn end.
- **Heuristic:** `d10_eval` prioritizes uncovering hidden tableau cards (`-25` each) and advancing foundations (`+120` each).

---

## 5. References

- `[PySolFC]` — PySolFC Rules for *Moving Left* (`movingleft.html`).
- `[WolterSolitaire]` — Politaire Rules for *Moving Left* (`politaire.com/help/movingleft`).
- `[GoodsolPGS]` — Pretty Good Solitaire rules reference for *Moving Left*.

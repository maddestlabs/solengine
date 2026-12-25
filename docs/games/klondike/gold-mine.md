---
id: "gold_mine"
name: "Gold Mine"
aka: []
family: "Klondike"
ancestor: "klondike_draw_3"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Gold Mine

> **One-line summary:** An empty-tableau Klondike builder where all 52 cards begin in the Stock, dealt three at a time with no redeals onto 7 initially empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `gold_mine` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open *(all 52 cards start in Stock; all dealt cards face-up)* |
| **Status** | `implemented` |
| **Seed Status** | `verified` *(seed `17`)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Gold Mine](https://solitaireengine.org/?game=gold_mine) |

---

## 1. History & Lineage

- **Nomenclature & Reference Coverage:** Documented in `[PySolFC]`, `[WolterSolitaire]` (Politaire), and `[GoodsolPGS]`.
- **Lineage:** Combines the empty-board build-from-scratch structure of Numerica / [Sir Tommy](../sir-tommy/sir-tommy.md) with the alternating-color sequence-building and Draw-3 Stock of [Klondike (Draw 3)](./klondike.md).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau (7 columns):** All 7 columns start **completely empty** `[GoodsolPGS]`, `[PySolFC]`.
- **Foundations (4 piles):** Start empty.
- **Stock (1 pile):** All 52 cards start face-down in the Stock.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King. Top cards may be moved back to the tableau if needed.
- **Tableau:** Build down in alternating colors. Ordered alternating-color sequences may be moved together as a unit `[PySolFC]`.
- **Empty Columns:** Any card or valid alternating-color sequence may fill an empty tableau column `[GoodsolPGS]`.
- **Stock & Waste:** Click the Stock to deal 3 cards at a time face-up to the Waste pile. Only the top card of the Waste is playable. **No redeals** (1 pass only) `[PySolFC]`.

### Win & Loss Conditions
- **Victory:** All 52 cards moved to the 4 Foundations.
- **Loss / Deadlock:** Single pass through the Stock is exhausted and no productive legal moves remain.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| **Worrying back from Foundations** | Generally allowed in digital suites | Allowed (`kv_can_pick` permits top of `2..5`) |
| **Redeals** | Strictly 0 redeals `[PySolFC]` | 0 redeals (`kv_stock_waste(3, 0)`) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | Starts with all 52 cards; Draw 3 to Waste, 0 redeals |
| `1` | Waste | Top card playable |
| `2..5` | Foundations | Suit-up A→K |
| `6..12` | Tableau | 7 initially empty columns; alt-color down, ordered runs, any card to empty |

### Callbacks & Shared Helpers
- `eval_heuristic`: `gmine_eval` — foundation progress, empty-column bonus, ordered-pair bonus, and mild Waste-size penalty.
- `can_pick`: `gmine_can_pick` — delegates to `kv_can_pick(True, 6, 12, "alt_color", False, z, i)`.
- `can_drop`: `gmine_can_drop` — delegates to `kv_can_drop(2, 5, 6, 12, "alt_color", "any", False, False, fz, i, tz)`.
- `on_stock_click`: `gmine_stock` — `kv_stock_waste(3, 0)`.
- `get_status`: `klondike_status` — victory at 52 foundation cards.

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (no face-down tableau cards; all hidden information resides in the Stock).
- **Branching Factor:** Moderate; symmetry across empty tableau columns is strong early in the game, and single-pass Draw-3 Stock keeps search depth bounded.
- **Heuristic:** `gmine_eval` encourages keeping empty columns open (`+18`), chaining alternating-color sequences (`+10`), and avoiding Waste pile buildup (`-4` per Waste card).

---

## 5. References

- `[PySolFC]` — PySolFC Rules for *Gold Mine* (`goldmine.html`).
- `[WolterSolitaire]` — Politaire Rules for *Gold Mine* (`politaire.com/help/goldmine`).
- `[GoodsolPGS]` — Pretty Good Solitaire rules reference for *Gold Mine*.

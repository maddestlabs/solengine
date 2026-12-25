---
id: "carlton"
name: "Carlton"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Carlton

> **One-line summary:** Two-deck row-dealing Klondike — 8 stepped columns (1–8, top face-up), alternating-color runs, any card on spaces, stock deals across all 8 columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `carlton` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Carlton](https://solitaireengine.org/?game=carlton) |

---

## 1. History & Lineage

*Carlton* combines an eight-column two-deck Klondike triangle (1 to 8 cards) with row-dealing stock play across all eight columns `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 68 cards face-down.
- **Foundations (`2..9`):** 8 empty piles (build up in suit, A → K).
- **Tableau (`10..17`):** 8 columns dealt 1 to 8 cards (36 cards total; top card face-up, rest face-down).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Build down in **alternating colors**.
- **Group Move:** **Ordered alternating-color runs** move together.
- **Empty Columns:** **Any card** (or valid run) may fill an empty column.
- **Stock / Redeals:** Deals 1 face-up card onto each of the 8 tableau columns (final 4 cards to columns 1–4); **0 redeals**.

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `d8h_eval`
- `can_pick`: `d8_can_pick`
- `can_drop`: `giant_can_drop`
- `on_stock_click`: `d8_stock`
- `on_turn_end`: `d8_on_turn_end`
- `get_status`: `d2_status`

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 17` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

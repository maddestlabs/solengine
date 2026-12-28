---
id: "steps"
name: "Steps"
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

# Steps

> **One-line summary:** Two-deck Klondike variant keeping the 7-column triangle (1–7), allowing any card on empty columns, Draw 1 with 1 redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `steps` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Steps](https://solitaireengine.org/?game=steps) |

---

## 1. History & Lineage

*Steps* brings a double deck to the traditional 7-column Klondike triangle, balancing the 76-card stock by allowing any card in empty columns and granting two passes through the stock `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 76 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 empty piles (build up in suit, A → K).
- **Tableau (`10..16`):** 7 columns dealt 1 to 7 cards (28 cards total; top card face-up, rest face-down).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Build down in **alternating colors**.
- **Group Move:** **Ordered alternating-color runs** move together.
- **Empty Columns:** **Any card** (or valid run) may fill an empty column.
- **Stock / Redeals:** Draw 1 card to Waste; **1 redeal** (2 passes total).

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `st2_eval`
- `on_deal`: `kv_reset_redeals`
- `can_pick`: `st2_can_pick`
- `can_drop`: `st2_can_drop`
- `on_stock_click`: `garg_stock`
- `on_turn_end`: `st2_on_turn_end`
- `get_status`: `d2_status`

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 21` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

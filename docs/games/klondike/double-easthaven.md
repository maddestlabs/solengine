---
id: "double_easthaven"
name: "Double Easthaven"
aka: ["Gypsy"]
family: "Klondike"
ancestor: "easthaven"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Double Easthaven

> **One-line summary:** Two-deck Easthaven (also known as Gypsy) — 8 × 3 tableau (2 down, 1 up), alternating-color runs, any card on spaces, row-dealt stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `double_easthaven` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Double Easthaven](https://solitaireengine.org/?game=double_easthaven) |

---

## 1. History & Lineage

*Double Easthaven* (widely known as *Gypsy* in PySolFC and other collections) scales *Easthaven* to two decks with eight 3-card columns and ten row deals from the stock `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 80 cards face-down.
- **Foundations (`2..9`):** 8 empty piles (build up in suit, A → K).
- **Tableau (`10..17`):** 8 columns × 3 cards each (24 cards total; 2 face-down, top card face-up).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Build down in **alternating colors**.
- **Group Move:** **Ordered alternating-color runs** move together.
- **Empty Columns:** **Any card** (or valid run) may fill an empty column.
- **Stock / Redeals:** Deals 1 face-up card onto each of the 8 tableau columns (10 deals total); **0 redeals**.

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

- **Seed Status:** `verified` (`demo_seed: 25` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

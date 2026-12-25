---
id: "somerset"
name: "Somerset"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Somerset

> **One-line summary:** Open single-deck Klondike puzzle — all 52 cards dealt face-up across 10 columns (1–7, 8, 8, 8), single-card alternating-color moves, any card on spaces.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `somerset` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Somerset](https://solitaireengine.org/?game=somerset) |

---

## 1. History & Lineage

*Somerset* is a pure-skill, perfect-information single-deck patience that deals the entire 52-card deck face-up into ten stepped columns with no stock or waste `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (52 cards).
- **Stock / Waste:** None (all 52 cards dealt to tableau).
- **Foundations (`2..5`):** 4 empty piles (build up in suit, A → K).
- **Tableau (`6..15`):** 10 columns dealt `[1, 2, 3, 4, 5, 6, 7, 8, 8, 8]` (52 cards total, **all face-up**).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Build down in **alternating colors**.
- **Group Move:** **Single card** only.
- **Empty Columns:** **Any card** may fill an empty column.

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `som_eval`
- `can_pick`: `som_can_pick`
- `can_drop`: `wc_can_drop`
- `on_stock_click`: `som_stock`
- `get_status`: `klondike_status`

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information; all 52 cards visible at deal).
- **Seed Status:** `verified` (`demo_seed: 34` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "blind_alleys"
name: "Blind Alleys"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Blind Alleys

> **One-line summary:** One-deck Klondike cousin — 6 × 3 tableau (2 down, 1 up), alternating-color runs, any card on empty columns, Draw 1 with 1 redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `blind_alleys` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Blind Alleys](https://solitaireengine.org/?game=blind_alleys) |

---

## 1. History & Lineage

*Blind Alleys* pairs a compact 6×3 Klondike tableau (two face-down under one face-up) with free empty-column filling and two passes through a single-card stock `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (52 cards).
- **Stock (`0`):** 34 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..5`):** 4 empty piles (build up in suit, A → K).
- **Tableau (`6..11`):** 6 columns × 3 cards each (18 cards total; 2 face-down, top card face-up).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Build down in **alternating colors**.
- **Group Move:** **Ordered alternating-color runs** move together.
- **Empty Columns:** **Any card** (or valid run) may fill an empty column.
- **Stock / Redeals:** Draw 1 card to Waste; **1 redeal** (2 passes total).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Tableau columns | 6 × 3 (Politaire, PySolFC) vs. 7 × 3 (SolSuite) | **6 × 3** |

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `ba_eval`
- `on_deal`: `kv_reset_redeals`
- `can_pick`: `ba_can_pick`
- `can_drop`: `ba_can_drop`
- `on_stock_click`: `garg_stock`
- `on_turn_end`: `ba_on_turn_end`
- `get_status`: `klondike_status`

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

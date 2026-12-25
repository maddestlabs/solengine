---
id: "thieves_of_egypt"
name: "Thieves of Egypt"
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

# Thieves of Egypt

> **One-line summary:** Two-deck pyramid-tableau hybrid — 10 open columns (1,3,5,7,9,10,8,6,4,2), alternating-color runs, Kings on spaces, Draw 1 with 1 redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `thieves_of_egypt` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Thieves of Egypt](https://solitaireengine.org/?game=thieves_of_egypt) |

---

## 1. History & Lineage

*Thieves of Egypt* bridges the *Klondike* and *Forty Thieves* families with a distinctive 55-card open pyramid tableau across ten columns, alternating-color run building, King-only spaces, and two passes through the stock `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 49 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 empty piles (build up in suit, A → K).
- **Tableau (`10..19`):** 10 columns dealt `[1, 3, 5, 7, 9, 10, 8, 6, 4, 2]` (55 cards total, **all face-up**).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Build down in **alternating colors**.
- **Group Move:** **Ordered alternating-color runs** move together.
- **Empty Columns:** **Kings only** (or valid runs headed by a King).
- **Stock / Redeals:** Draw 1 card to Waste; **1 redeal** (2 passes total).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Redeals | 1 redeal / 2 passes (SolSuite, PySolFC) vs. 0 redeals (Politaire) | **1 redeal (2 passes)** via `garg_stock` |

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `d10_eval`
- `on_deal`: `kv_reset_redeals`
- `can_pick`: `d10_can_pick`
- `can_drop`: `d10_can_drop`
- `on_stock_click`: `garg_stock`
- `get_status`: `d2_status`

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

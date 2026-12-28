---
id: "double_klondike"
name: "Double Klondike"
aka: ["Klondike Two Decks"]
family: "Klondike"
ancestor: "klondike_draw_3"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Double Klondike

> **One-line summary:** Classic two-deck Klondike — 9 stepped columns (1–9), 8 foundations, alternating-color runs, Kings on spaces, Draw 3 with unlimited redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `double_klondike` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Double Klondike](https://solitaireengine.org/?game=double_klondike) |

---

## 1. History & Lineage

*Double Klondike* scales classic *Klondike* to two standard decks with a nine-column triangular tableau (45 cards) and eight foundations `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 59 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 empty piles (build up in suit, A → K).
- **Tableau (`10..18`):** 9 columns dealt 1 to 9 cards (45 cards total; top card face-up, rest face-down).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Build down in **alternating colors**.
- **Group Move:** **Ordered alternating-color runs** move together.
- **Empty Columns:** **Kings only** (or valid runs headed by a King).
- **Stock / Redeals:** Draw 3 cards to Waste; **unlimited redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Stock draw count | Draw 3 (Politaire, PySolFC, Wikipedia) vs. Draw 1 (SolSuite) | **Draw 3, unlimited redeals** (`k3_stock`) |

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `d9_eval`
- `can_pick`: `d9_can_pick`
- `can_drop`: `d9_can_drop`
- `on_stock_click`: `k3_stock`
- `on_turn_end`: `d9_on_turn_end`
- `get_status`: `d2_status`

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "napoleons_square"
name: "Napoleon's Square"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Napoleon's Square

> **One-line summary:** 2-deck Forty Thieves variant — 12 × 4 (open), same suit building, ordered same-suit runs.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `napoleons_square` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Napoleon's Square](https://solitaireengine.org/?game=napoleons_square) |

---

## 1. History & Lineage

Traditional Napoleonic patience dealing 48 cards across 12 columns of 4 `[Dick1883]`, `[Parlett1979]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 56 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 piles (Suit-up A→K).
- **Tableau (`10..21`):** 12 × 4 (open).

### Play Mechanics
- **Foundations:** Suit-up A→K.
- **Tableau Build:** Down in **Same suit**.
- **Group Move:** **Ordered same-suit runs**.
- **Empty Columns:** **Any card**.
- **Stock / Redeals:** Draw 1 to Waste; **0 redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Group moves | Ordered same-suit runs (modern) vs. single card | **Ordered same-suit runs** |

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `ft_eval_12_ss`
- `can_pick`: `ft_ss_pick_12`
- `can_drop`: `ft_ss_drop_12`
- `on_stock_click`: `ft_on_stock`
- `get_status`: `ft_status`

---

## 4. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find napoleons_square --write`.

---

## 5. References

- `[Dick1883]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

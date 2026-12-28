---
id: "corona"
name: "Corona"
aka: ["Round Dozen"]
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Corona

> **One-line summary:** 2-deck Forty Thieves variant — 12 × 3 (open), same suit building, single card.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `corona` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Corona](https://solitaireengine.org/?game=corona) |

---

## 1. History & Lineage

Also called *Round Dozen*; 12 columns of 3 open cards with automatic refill `[BVSSolitaire]`, `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 68 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 piles (Suit-up A→K).
- **Tableau (`10..21`):** 12 × 3 (open).

### Play Mechanics
- **Foundations:** Suit-up A→K.
- **Tableau Build:** Down in **Same suit**.
- **Group Move:** **Single card**.
- **Empty Columns:** **Auto-refill (Waste→Stock)**.
- **Stock / Redeals:** Draw 1 to Waste; **0 redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Empty spaces | Auto-refill from Waste/Stock (vs. Limited where any card fills) | **Auto-refill via `ft_refill_12`** |

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `ft_eval_12_ss`
- `can_pick`: `ft_sg_pick_12`
- `can_drop`: `ft_ss_drop_12`
- `on_stock_click`: `ft_on_stock`
- `on_turn_end`: `ft_refill_12`
- `get_status`: `ft_status`

---

## 4. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find corona --write`.

---

## 5. References

- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

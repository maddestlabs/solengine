---
id: "number_ten"
name: "Number Ten"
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

# Number Ten

> **One-line summary:** 2-deck Forty Thieves variant — 10 × 4 (2 down, 2 up), alternating color building, ordered alt-color runs.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `number_ten` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Number Ten](https://solitaireengine.org/?game=number_ten) |

---

## 1. History & Lineage

Forty Thieves variant with 2 face-down and 2 face-up cards per column `[GoodsolPGS]`, `[Parlett1979]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 64 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 piles (Suit-up A→K).
- **Tableau (`10..19`):** 10 × 4 (2 down, 2 up).

### Play Mechanics
- **Foundations:** Suit-up A→K.
- **Tableau Build:** Down in **Alternating color**.
- **Group Move:** **Ordered alt-color runs**.
- **Empty Columns:** **Any card**.
- **Stock / Redeals:** Draw 1 to Waste; **0 redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Visibility | 2 face-down, 2 face-up per column | **2 down, 2 up** (`ft_deal_num10` flips `sz-2`) |

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `ft_eval_10_ac`
- `on_deal`: `ft_deal_num10`
- `can_pick`: `ft_ac_pick_10`
- `can_drop`: `ft_ac_drop_10`
- `on_stock_click`: `ft_on_stock`
- `on_turn_end`: `ft_flip_10`
- `get_status`: `ft_status`

---

## 4. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find number_ten --write`.

---

## 5. References

- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

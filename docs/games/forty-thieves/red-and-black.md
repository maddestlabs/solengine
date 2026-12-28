---
id: "red_and_black"
name: "Red and Black"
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

# Red and Black

> **One-line summary:** 2-deck Forty Thieves variant — 8 × 1 (open, 8 Aces pre-placed), alternating color building, single card.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `red_and_black` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Red and Black](https://solitaireengine.org/?game=red_and_black) |

---

## 1. History & Lineage

Two-deck variant where *both* foundations (up) and tableau (down) alternate colors `[GoodsolPGS]`, `[Parlett1979]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 88 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 piles (8 Aces pre-placed; **alternating-color** up A→K).
- **Tableau (`10..17`):** 8 × 1 (open, 8 Aces pre-placed).

### Play Mechanics
- **Foundations:** 8 Aces pre-placed; **alternating-color** up A→K.
- **Tableau Build:** Down in **Alternating color**.
- **Group Move:** **Single card**.
- **Empty Columns:** **Auto-refill (Waste→Stock)**.
- **Stock / Redeals:** Draw 1 to Waste; **0 redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Foundation rule | Alternating color (not same suit) | **Alternating color up A→K** |

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `ft_eval_8_ac`
- `on_deal`: `ft_deal_rb`
- `can_pick`: `ft_sg_pick_8`
- `can_drop`: `ft_rb_drop`
- `on_stock_click`: `ft_on_stock`
- `on_turn_end`: `ft_refill_8`
- `get_status`: `ft_status`

---

## 4. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find red_and_black --write`.

---

## 5. References

- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

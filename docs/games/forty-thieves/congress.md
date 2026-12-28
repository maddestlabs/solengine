---
id: "congress"
name: "Congress"
aka: ["Parliament"]
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Congress

> **One-line summary:** 2-deck Forty Thieves variant — 8 × 1 (open), any suit building, single card.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `congress` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Congress](https://solitaireengine.org/?game=congress) |

---

## 1. History & Lineage

Two-deck builder also known as *Parliament* `[GoodsolPGS]`, `[BVSSolitaire]`, `[Parlett1979]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 96 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 piles (Suit-up A→K).
- **Tableau (`10..17`):** 8 × 1 (open).

### Play Mechanics
- **Foundations:** Suit-up A→K.
- **Tableau Build:** Down in **Any suit**.
- **Group Move:** **Single card**.
- **Empty Columns:** **Auto-refill (Waste→Stock)**.
- **Stock / Redeals:** Draw 1 to Waste; **0 redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Empty spaces | Auto-refill from Waste/Stock (standard) | **Auto-refill via `ft_refill_8`** |

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `ft_eval_8_any`
- `can_pick`: `ft_sg_pick_8`
- `can_drop`: `ft_any_drop_8`
- `on_stock_click`: `ft_on_stock`
- `on_turn_end`: `ft_refill_8`
- `get_status`: `ft_status`

---

## 4. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find congress --write`.

---

## 5. References

- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

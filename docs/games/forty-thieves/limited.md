---
id: "limited"
name: "Limited"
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

# Limited

> **One-line summary:** 2-deck Forty Thieves variant — 12 × 3 (open), same suit building, single card.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `limited` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Limited](https://solitaireengine.org/?game=limited) |

---

## 1. History & Lineage

Classic 12-column Forty Thieves variant (same deal as Corona, but manual empty-column fill) `[MoreheadMottSmith1949]`, `[GoodsolPGS]`.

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
- **Empty Columns:** **Any card**.
- **Stock / Redeals:** Draw 1 to Waste; **0 redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Empty spaces | Manual fill with any card (vs. Corona auto-refill) | **Any card** |

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `ft_eval_12_ss`
- `can_pick`: `ft_sg_pick_12`
- `can_drop`: `ft_ss_drop_12`
- `on_stock_click`: `ft_on_stock`
- `get_status`: `ft_status`

---

## 4. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find limited --write`.

---

## 5. References

- `[MoreheadMottSmith1949]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

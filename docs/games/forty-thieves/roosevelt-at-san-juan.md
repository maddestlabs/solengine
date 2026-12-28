---
id: "roosevelt_at_san_juan"
name: "Roosevelt at San Juan"
aka: ["San Juan Hill"]
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Roosevelt at San Juan

> **One-line summary:** 2-deck Forty Thieves variant — 10 × 4 (open, 8 Aces pre-placed), alternating color building, single card.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `roosevelt_at_san_juan` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Roosevelt at San Juan](https://solitaireengine.org/?game=roosevelt_at_san_juan) |

---

## 1. History & Lineage

Also known as *San Juan Hill*; removes all 8 Aces to foundations before dealing 10 columns of 4 `[SolitaireForever2]`, `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 56 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 piles (8 Aces pre-placed; suit-up A→K).
- **Tableau (`10..19`):** 10 × 4 (open, 8 Aces pre-placed).

### Play Mechanics
- **Foundations:** 8 Aces pre-placed; suit-up A→K.
- **Tableau Build:** Down in **Alternating color**.
- **Group Move:** **Single card**.
- **Empty Columns:** **Any card**.
- **Stock / Redeals:** Draw 1 to Waste; **0 redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Pre-placed Aces | All 8 Aces extracted to Foundations | **Extracted in `ft_deal_roosevelt`** |

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `ft_eval_10_ac`
- `on_deal`: `ft_deal_roosevelt`
- `can_pick`: `ft_can_pick`
- `can_drop`: `ft_ac_drop_10`
- `on_stock_click`: `ft_on_stock`
- `get_status`: `ft_status`

---

## 4. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find roosevelt_at_san_juan --write`.

---

## 5. References

- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

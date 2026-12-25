---
id: "busy_aces"
name: "Busy Aces"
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

# Busy Aces

> **One-line summary:** 2-deck Forty Thieves variant — 12 × 1 (open), same suit building, single card.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `busy_aces` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Busy Aces](https://solitaireengine.org/?game=busy_aces) |

---

## 1. History & Lineage

Classic 12-column Forty Thieves variant dealing 1 card per column `[GoodsolPGS]`, `[Parlett1979]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 92 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 piles (Suit-up A→K).
- **Tableau (`10..21`):** 12 × 1 (open).

### Play Mechanics
- **Foundations:** Suit-up A→K.
- **Tableau Build:** Down in **Same suit**.
- **Group Move:** **Single card**.
- **Empty Columns:** **Any card**.
- **Stock / Redeals:** Draw 1 to Waste; **0 redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Empty spaces | Any card (standard) vs. auto-refill | **Any card** |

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

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find busy_aces --write`.

---

## 5. References

- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "lucas"
name: "Lucas"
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

# Lucas

> **One-line summary:** 2-deck Forty Thieves variant — 13 × 3 (open, 8 Aces pre-placed), same suit building, single card.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `lucas` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Lucas](https://solitaireengine.org/?game=lucas) |

---

## 1. History & Lineage

Named after French mathematician Édouard Lucas; deals 13 columns of 3 with all 8 Aces already on Foundations `[Parlett1979]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 57 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 piles (8 Aces pre-placed; suit-up A→K).
- **Tableau (`10..22`):** 13 × 3 (open, 8 Aces pre-placed).

### Play Mechanics
- **Foundations:** 8 Aces pre-placed; suit-up A→K.
- **Tableau Build:** Down in **Same suit**.
- **Group Move:** **Single card**.
- **Empty Columns:** **Any card**.
- **Stock / Redeals:** Draw 1 to Waste; **0 redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Pre-placed Aces | All 8 Aces extracted to Foundations | **Extracted in `ft_deal_lucas`** |

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `ft_eval_13_ss`
- `on_deal`: `ft_deal_lucas`
- `can_pick`: `ft_sg_pick_13`
- `can_drop`: `ft_ss_drop_13`
- `on_stock_click`: `ft_on_stock`
- `get_status`: `ft_status`

---

## 4. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find lucas --write`.

---

## 5. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

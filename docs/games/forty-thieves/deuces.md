---
id: "deuces"
name: "Deuces"
aka: ["Courtyard"]
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Deuces

> **One-line summary:** 2-deck Forty Thieves variant — 10 × 1 (open, 8 Deuces pre-placed), same suit (wrap a→k) building, single card.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `deuces` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Deuces](https://solitaireengine.org/?game=deuces) |

---

## 1. History & Lineage

Two-deck Forty Thieves variant removing all eight 2s to start the foundations `[MoreheadMottSmith1949]`, `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 86 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 piles (8 Deuces pre-placed; suit-up wrapping K→A (ending on Aces)).
- **Tableau (`10..19`):** 10 × 1 (open, 8 Deuces pre-placed).

### Play Mechanics
- **Foundations:** 8 Deuces pre-placed; suit-up wrapping K→A (ending on Aces).
- **Tableau Build:** Down in **Same suit (wrap A→K)**.
- **Group Move:** **Single card**.
- **Empty Columns:** **Any card**.
- **Stock / Redeals:** Draw 1 to Waste; **0 redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Pre-placed bases | All eight 2s extracted to Foundations | **Extracted in `ft_deal_deuces`** (from `[0×10]` deal) |

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `ft_eval_deuces`
- `on_deal`: `ft_deal_deuces`
- `can_pick`: `ft_can_pick`
- `can_drop`: `ft_deuces_drop`
- `on_stock_click`: `ft_on_stock`
- `get_status`: `ft_status`

---

## 4. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find deuces --write`.

---

## 5. References

- `[MoreheadMottSmith1949]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

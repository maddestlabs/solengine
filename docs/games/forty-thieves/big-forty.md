---
id: "big_forty"
name: "Big Forty"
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

# Big Forty

> **One-line summary:** 2-deck Forty Thieves variant — 10 × 4 (open), same suit building, ordered same-suit runs.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `big_forty` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Big Forty](https://solitaireengine.org/?game=big_forty) |

---

## 1. History & Lineage

Relaxed Forty Thieves variant with sequence moves and unlimited redeals `[GoodsolPGS]`. *(Note: some older books also use "Big Forty" as a synonym for standard Forty Thieves — see `disambiguations` in `catalog.json`.)*

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 64 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 piles (Suit-up A→K).
- **Tableau (`10..19`):** 10 × 4 (open).

### Play Mechanics
- **Foundations:** Suit-up A→K.
- **Tableau Build:** Down in **Same suit**.
- **Group Move:** **Ordered same-suit runs**.
- **Empty Columns:** **Any card**.
- **Stock / Redeals:** Draw 1 to Waste; **Unlimited redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Redeals / moves | Sometimes a synonym for standard Forty Thieves vs. relaxed variant | **Same-suit sequence moves + unlimited redeals** `[GoodsolPGS]` |

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `ft_eval`
- `can_pick`: `ft_ss_pick_10`
- `can_drop`: `ft_can_drop`
- `on_stock_click`: `ftv_stock_unlimited`
- `get_status`: `ft_status`

---

## 4. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find big_forty --write`.

---

## 5. References

- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

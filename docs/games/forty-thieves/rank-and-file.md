---
id: "rank_and_file"
name: "Rank and File"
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

# Rank and File

> **One-line summary:** 2-deck Forty Thieves variant — 10 × 4 (3 down, 1 up), alternating color building, ordered alt-color runs.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `rank_and_file` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Rank and File](https://solitaireengine.org/?game=rank_and_file) |

---

## 1. History & Lineage

Also called *Dress Parade* sibling; like Emperor, except alternating-color sequences move together `[GoodsolPGS]`, `[Parlett1979]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 64 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 piles (Suit-up A→K).
- **Tableau (`10..19`):** 10 × 4 (3 down, 1 up).

### Play Mechanics
- **Foundations:** Suit-up A→K.
- **Tableau Build:** Down in **Alternating color**.
- **Group Move:** **Ordered alt-color runs**.
- **Empty Columns:** **Any card**.
- **Stock / Redeals:** Draw 1 to Waste; **0 redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Group moves | Ordered alternating-color runs | **Ordered alt-color runs** |

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `ft_eval_10_ac`
- `can_pick`: `ft_ac_pick_10`
- `can_drop`: `ft_ac_drop_10`
- `on_stock_click`: `ft_on_stock`
- `on_turn_end`: `ft_flip_10`
- `get_status`: `ft_status`

---

## 4. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find rank_and_file --write`.

---

## 5. References

- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

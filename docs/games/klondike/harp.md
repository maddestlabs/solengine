---
id: "harp"
name: "Harp"
aka: []
family: "Klondike"
ancestor: "gargantua"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Harp

> **One-line summary:** Two-deck 9-column Klondike variant with 3 redeals (4 total passes through the stock).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `harp` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Harp](https://solitaireengine.org/?game=harp) |

---

## 1. History & Lineage

Closely related to [Gargantua](./gargantua.md) in the two-deck Klondike family `[Parlett1979]`, `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Stock (`0`):** 59 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 empty piles.
- **Tableau (`10..18`):** 9 columns (`[1..9]` = 45 cards), top card face-up.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Down in **alternating colors**.
- **Group Move:** Single cards or alternating-color runs.
- **Empty Columns:** **Kings only**.
- **Stock / Redeals:** Draw 1 to Waste; **3 redeals** (4 passes total).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Redeals | 3 redeals (4 passes) vs. unlimited | **3 redeals** (4 passes) |
| Group moves | Ordered runs vs. single card only | **Ordered runs** (matching modern digital Harp) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 59 cards; Draw 1, 3 redeals |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | 8 piles, suit-up A→K |
| `10..18` | Tableau | 9 columns (`1..9`), top face-up |

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `d9_eval`
- `can_pick`: `d9_can_pick`
- `can_drop`: `d9_can_drop`
- `on_stock_click`: `harp_stock`
- `on_turn_end`: `d9_on_turn_end`
- `get_status`: `d2_status`

---

## 4. Solver Considerations

More forgiving than Gargantua due to 3 redeals; state space expands across the 4 passes.

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find harp --write`.

---

## 5. References

- `[Parlett1979]` — Harp / Gargantua lineage. See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — Harp rules reference. See [REFERENCES.md](../REFERENCES.md).

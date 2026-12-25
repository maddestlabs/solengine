---
id: "big_harp"
name: "Big Harp"
aka: []
family: "Klondike"
ancestor: "harp"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Big Harp

> **One-line summary:** Expanded two-deck Klondike — 10-column triangle (55 dealt, 49 stock), Draw 3 with 2 redeals (3 passes).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `big_harp` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Big Harp](https://solitaireengine.org/?game=big_harp) |

---

## 1. History & Lineage

Expanded 10-column sibling of [Harp](./harp.md) `[GoodsolPGS]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Stock (`0`):** 49 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 empty piles.
- **Tableau (`10..19`):** 10 columns (`[1..10]` = 55 cards), top card face-up.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Down in **alternating colors**.
- **Group Move:** Single cards or alternating-color runs.
- **Empty Columns:** **Kings only**.
- **Stock / Redeals:** Draw **3** to Waste; **2 redeals** (3 passes total).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Empty columns | Kings only (strict) vs. any card | **Kings only** |
| Stock draw / redeals | Draw 3, 2 redeals vs. Draw 1 | **Draw 3, 2 redeals** |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 49 cards; Draw 3, 2 redeals |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | 8 piles, suit-up A→K |
| `10..19` | Tableau | 10 columns (`1..10`), top face-up |

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `d10_eval`
- `can_pick`: `d10_can_pick`
- `can_drop`: `d10_can_drop`
- `on_stock_click`: `bh_stock`
- `on_turn_end`: `d10_on_turn_end`
- `get_status`: `d2_status`

---

## 4. Solver Considerations

Deep 10-column triangle (45 buried cards) plus Draw 3 makes Big Harp significantly tighter than Harp.

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find big_harp --write`.

---

## 5. References

- `[GoodsolPGS]` — Big Harp rules reference. See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — Big Harp / Klondike benchmarks. See [REFERENCES.md](../REFERENCES.md).

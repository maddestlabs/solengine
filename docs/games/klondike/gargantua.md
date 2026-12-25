---
id: "gargantua"
name: "Gargantua"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Gargantua

> **One-line summary:** Classic two-deck Klondike — 9-column triangle (45 dealt, 59 stock), 8 foundations, Kings only to empty spaces, Draw 1 with 1 redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `gargantua` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Gargantua](https://solitaireengine.org/?game=gargantua) |

---

## 1. History & Lineage

Named after Rabelais's literary giant; a staple two-deck Klondike variant documented in `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[SolitaireForever2]`.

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
- **Stock / Redeals:** Draw 1 to Waste; **1 redeal** (2 passes total).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Redeals | 1 redeal (2 passes, classic) vs. 2 redeals | **1 redeal** (2 passes) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 59 cards; Draw 1, 1 redeal |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | 8 piles, suit-up A→K |
| `10..18` | Tableau | 9 columns (`1..9`), top face-up |

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `d9_eval`
- `can_pick`: `d9_can_pick`
- `can_drop`: `d9_can_drop`
- `on_stock_click`: `garg_stock`
- `on_turn_end`: `d9_on_turn_end`
- `get_status`: `d2_status`

---

## 4. Solver Considerations

Shares the 2-deck 9-column layout with Harp; redeal count is tracked via `REDEALS` blackboard stat (undo-safe).

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find gargantua --write`.

---

## 5. References

- `[MoreheadMottSmith1949]` — Gargantua rules. See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — Double Klondike lineage. See [REFERENCES.md](../REFERENCES.md).
- `[SolitaireForever2]` — Gargantua reference. See [REFERENCES.md](../REFERENCES.md).

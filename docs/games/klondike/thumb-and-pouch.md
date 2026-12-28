---
id: "thumb_and_pouch"
name: "Thumb and Pouch"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Thumb and Pouch

> **One-line summary:** Forgiving Klondike variant where tableau cards build down on any suit except the same suit, and any card fills empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `thumb_and_pouch` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Thumb and Pouch](https://solitaireengine.org/?game=thumb_and_pouch) |

---

## 1. History & Lineage

Documented in standard 20th-century patience collections `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[BVSSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Stock (`0`):** 24 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..5`):** 4 empty piles.
- **Tableau (`6..12`):** 7 columns (`[1..7]` = 28 cards), top card face-up.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Down on **any suit except the same suit** (3 valid suits per rank).
- **Group Move:** Single cards or descending `diff_suit` runs.
- **Empty Columns:** Any card or legal run.
- **Stock / Redeals:** Draw 1 to Waste; **0 redeals** (1 pass).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Redeals | 0 redeals (classic) vs. 1+ | **0 redeals** (1 pass) |
| Empty columns | Any card vs. Kings only | **Any card or run** `[BVSSolitaire]` |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 24 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..5` | Foundations | Suit-up A→K |
| `6..12` | Tableau | 7 columns (`1..7`), top face-up |

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `klondike_eval`
- `can_pick`: `tp_can_pick`
- `can_drop`: `tp_can_drop`
- `on_stock_click`: `wh_stock`
- `on_turn_end`: `klondike_on_turn_end`
- `get_status`: `klondike_status`

---

## 4. Solver Considerations

Relaxed `diff_suit` building increases branching factor relative to Klondike while sharply raising solvability despite the single stock pass.

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find thumb_and_pouch --write`.

---

## 5. References

- `[MoreheadMottSmith1949]` — Thumb and Pouch rules. See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — Klondike-family classification. See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — Empty-column convention. See [REFERENCES.md](../REFERENCES.md).

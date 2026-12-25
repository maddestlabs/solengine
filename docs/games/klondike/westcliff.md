---
id: "westcliff"
name: "Westcliff"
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

# Westcliff

> **One-line summary:** 1911 single-deck Klondike variant with 10 uniform columns of 3 cards (top face-up), any-card empty spaces, and a single Draw-1 pass.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `westcliff` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Westcliff](https://solitaireengine.org/?game=westcliff) |

---

## 1. History & Lineage

First appeared in print in Mary Whitmore Jones's *New Games of Patience* (1911) `[Jones1911]`, serving as a structural ancestor of [Easthaven](./easthaven.md).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Stock (`0`):** 22 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..5`):** 4 empty piles.
- **Tableau (`6..15`):** 10 columns of 3 cards each (`[3×10]` = 30 cards), top card face-up.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Down in **alternating colors**.
- **Group Move:** Single cards or alternating-color runs.
- **Empty Columns:** Any card or legal run.
- **Stock / Redeals:** Draw 1 to Waste; **0 redeals** (1 pass).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Empty columns | Any card (standard) vs. Kings only | **Any card or run** |
| Redeals | 0 redeals (classic) | **0 redeals** |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 22 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..5` | Foundations | Suit-up A→K |
| `6..15` | Tableau | 10 columns (`3×10`), top face-up |

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `wc_eval`
- `can_pick`: `wc_can_pick`
- `can_drop`: `wc_can_drop`
- `on_stock_click`: `wh_stock`
- `on_turn_end`: `wc_on_turn_end`
- `get_status`: `klondike_status`

---

## 4. Solver Considerations

Shallow 3-card columns (only 2 buried per column) and any-card empty spaces give Westcliff a very high win rate compared to standard Klondike.

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find westcliff --write`.

---

## 5. References

- `[Jones1911]` — Earliest print appearance of Westcliff. See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — Historical lineage. See [REFERENCES.md](../REFERENCES.md).

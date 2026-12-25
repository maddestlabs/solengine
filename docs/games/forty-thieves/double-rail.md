---
id: "double_rail"
name: "Double Rail"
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

# Double Rail

> **One-line summary:** Two-deck Forty Thieves cousin — 5 × 1 tableau, build down regardless of suit, move descending sequences together.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `double_rail` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed solver-blocked)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Double Rail](https://solitaireengine.org/?game=double_rail) |

---

## 1. History & Lineage

*Double Rail* is a two-deck member of the *Forty Thieves* family featuring five tableau columns, suit-independent descending building, and movable descending sequences `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 99 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 empty piles (build up in suit, A → K).
- **Tableau (`10..14`):** 5 columns × 1 card each, dealt face-up (5 cards).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Build down **regardless of suit** (by rank only).
- **Group Move:** **Ordered descending sequences** (regardless of suit) may be moved together.
- **Empty Columns:** **Any card** (or valid descending sequence) may fill an empty column.
- **Stock / Redeals:** Draw 1 card to Waste; **0 redeals** (single pass).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Group movement | Full descending runs vs. single-card only | **Ordered descending runs (any suit)** (`dr_pick`) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 99 cards; draw 1, 0 redeals |
| `1` | Waste | Single top card playable |
| `2..9` | Foundations | 8 piles, suit-up A → K |
| `10..14` | Tableau | 5 columns × 1 card, face-up |

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `dr_eval`
- `can_pick`: `dr_pick`
- `can_drop`: `dr_drop`
- `on_stock_click`: `ft_on_stock`
- `get_status`: `ft_status`

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (5 cards dealt face-up, 99 in stock).
- **Seed Status:** `placeholder` (`demo_seed: 2026`) — **Solver blocker:** 2-deck, 5-column, 0-redeal `any_suit` ordered-run branching factor exceeds `solcli`'s 250k-state generic solver cap across 1,560 tested seeds; requires dedicated dominance pruning or a custom native solver.

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

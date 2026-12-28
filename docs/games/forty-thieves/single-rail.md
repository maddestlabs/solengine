---
id: "single_rail"
name: "Single Rail"
aka: []
family: "Forty Thieves"
ancestor: "double_rail"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Single Rail

> **One-line summary:** One-deck counterpart to Double Rail — 4 × 1 tableau, build down regardless of suit, move descending sequences together.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `single_rail` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Single Rail](https://solitaireengine.org/?game=single_rail) |

---

## 1. History & Lineage

*Single Rail* is the single-deck adaptation of *Double Rail*, pairing a minimal four-column tableau with suit-independent descending sequence building and a single pass through the stock `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (52 cards).
- **Stock (`0`):** 48 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..5`):** 4 empty piles (build up in suit, A → K).
- **Tableau (`6..9`):** 4 columns × 1 card each, dealt face-up (4 cards).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Build down **regardless of suit** (by rank only).
- **Group Move:** **Ordered descending sequences** (regardless of suit) may be moved together.
- **Empty Columns:** **Any card** (or valid descending sequence) may fill an empty column.
- **Stock / Redeals:** Draw 1 card to Waste; **0 redeals** (single pass).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Group movement | Full descending runs vs. single-card only | **Ordered descending runs (any suit)** (`sr_pick`) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 48 cards; draw 1, 0 redeals |
| `1` | Waste | Single top card playable |
| `2..5` | Foundations | 4 piles, suit-up A → K |
| `6..9` | Tableau | 4 columns × 1 card, face-up |

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `sr_eval`
- `can_pick`: `sr_pick`
- `can_drop`: `sr_drop`
- `on_stock_click`: `ft_on_stock`
- `get_status`: `ffav_status`

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (4 cards dealt face-up, 48 in stock).
- **Seed Status:** `verified` (`demo_seed: 74` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

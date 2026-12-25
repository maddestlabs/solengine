---
id: "thirty_six"
name: "Thirty-Six"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Thirty-Six

> **One-line summary:** One-deck patience dealing 36 cards face-up into 6 × 6 columns, building down regardless of suit with sequence moves.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `thirty_six` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Thirty-Six](https://solitaireengine.org/?game=thirty_six) |

---

## 1. History & Lineage

*Thirty-Six* takes its name from its 6×6 open tableau of 36 cards, leaving 16 cards in a single-pass stock while allowing suit-independent descending builds and sequence moves `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (52 cards).
- **Stock (`0`):** 16 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..5`):** 4 empty piles (build up in suit, A → K).
- **Tableau (`6..11`):** 6 columns × 6 cards each, all dealt face-up (36 cards).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Build down **regardless of suit** (by rank only).
- **Group Move:** **Ordered descending sequences** (regardless of suit) may be moved together.
- **Empty Columns:** **Any card** (or valid descending sequence) may fill an empty column.
- **Stock / Redeals:** Draw 1 card to Waste; **0 redeals** (single pass).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Group movement | Ordered descending sequences (Politaire, PySolFC, SolSuite) vs. single-card variants | **Ordered descending runs (any suit)** (`ts_pick`) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 16 cards; draw 1, 0 redeals |
| `1` | Waste | Single top card playable |
| `2..5` | Foundations | 4 piles, suit-up A → K |
| `6..11` | Tableau | 6 columns × 6 cards, all face-up |

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `ts_eval`
- `can_pick`: `ts_pick`
- `can_drop`: `ts_drop`
- `on_stock_click`: `ft_on_stock`
- `get_status`: `ffav_status`

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (36 of 52 cards visible at deal; 16 cards in stock).
- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

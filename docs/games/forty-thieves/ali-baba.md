---
id: "ali_baba"
name: "Ali Baba"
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

# Ali Baba

> **One-line summary:** One-deck Forty Thieves variant — 10 × 4 face-up columns, same-suit building with ordered sequence moves.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `ali_baba` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Ali Baba](https://solitaireengine.org/?game=ali_baba) |

---

## 1. History & Lineage

*Ali Baba* compresses the classic 10×4 open tableau of *Forty Thieves* down to a single 52-card deck (leaving just 12 cards in the stock) while relaxing movement to allow ordered same-suit sequences to travel as a unit `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (52 cards).
- **Stock (`0`):** 12 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..5`):** 4 empty piles (build up in suit, A → K).
- **Tableau (`6..15`):** 10 columns × 4 cards each, all dealt face-up (40 cards).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Build down in the **same suit**.
- **Group Move:** **Ordered same-suit runs** may be moved together as a unit.
- **Empty Columns:** **Any card** (or valid same-suit run) may fill an empty column.
- **Stock / Redeals:** Draw 1 card to Waste; **0 redeals** (single pass).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Group movement | Ordered same-suit sequences (Politaire, PySolFC, SolSuite) vs. single-card variants | **Ordered same-suit runs** (`ab_pick`) |
| Foundations at start | Empty vs. Aces pre-dealt in some house rules | **Start empty** |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 12 cards; draw 1, 0 redeals |
| `1` | Waste | Single top card playable |
| `2..5` | Foundations | 4 piles, suit-up A → K |
| `6..15` | Tableau | 10 columns × 4 cards, all face-up |

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `ab_eval`
- `can_pick`: `ab_pick`
- `can_drop`: `ab_drop`
- `on_stock_click`: `ft_on_stock`
- `get_status`: `ffav_status`

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (40 of 52 cards visible at deal; 12 cards in stock).
- **Seed Status:** `verified` (`demo_seed: 1` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

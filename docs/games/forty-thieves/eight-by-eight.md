---
id: "eight_by_eight"
name: "Eight by Eight"
aka:
  - "8 x 8"
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
---

# Eight by Eight

> **One-line summary:** Two-deck open 8×8 tableau building down regardless of suit with movable descending runs, single-card space filling, and Gold-Rush Stock draws (3→2→1).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `eight_by_eight` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Eight by Eight](https://solitaireengine.org/?game=eight_by_eight) |

---

## 1. History & Lineage

- **Lineage:** Relaxed open-tableau two-deck builder combining an 8×8 any-suit layout with the 3→2→1 shrinking-draw Stock of [Gold Rush](../klondike/gold-rush.md), documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 8 open columns of 8 cards each (64 cards face-up).
- **Stock:** Remaining 40 cards face-down.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down **regardless of suit**; ordered descending runs (regardless of suit) may be moved together.
- **Empty Columns:** Only a **single card** may fill an empty tableau column (not a multi-card sequence).
- **Stock & Waste (Gold-Rush Draw):**
  - Pass 1: Draw **3 cards** at a time.
  - Pass 2 (1st redeal): Draw **2 cards** at a time.
  - Pass 3 (2nd redeal): Draw **1 card** at a time (2 redeals total).
- **Foundations:** Build up in suit from Ace to King across 8 piles.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** All 3 Stock passes are exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 40 cards; 3→2→1 draw across 3 passes |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | 8 piles, build up in suit A→K |
| `10..17` | Tableau | 8 open columns × 8 cards |

### Callbacks & Shared Helpers
- `e8_deal`, `e8_eval`, `e8_pick`, `e8_drop`, `e8_stock`, and `ft_status` in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (64 open tableau cards + 40 hidden Stock cards).
- **Search Profile:** Any-suit descending runs and 3 Stock passes make this one of the most forgiving and high-win-rate two-deck games.

---

## 5. References

- `[GoodsolPGS]` — *Eight by Eight* rules (`goodsol.com/games/eightbyeight.html`).
- `[PySolFC]` — *Eight by Eight* rules (`pysolfc.sourceforge.io/doc/rules/eightbyeight.html`).
- `[WolterSolitaire]` — Politaire *Eight by Eight* listing (`politaire.com/help/eightbyeight`).

---
id: "fifty_two_sort"
name: "52 Sort"
aka: ["Scatter FreeCell", "Scatter Excavation", "52 Card Sort"]
family: "52 Pickup"
ancestor: "fifty_two_card_pickup"
decks: 1
info_type: "open"
mechanic: "freecell"
status: "documented"
eatscript: "../../../games/fifty_two_pickup.eats"
video: null
---

# 52 Sort

> **One-line summary:** FreeCell meets 52 Pickup — all 52 cards drop face-up into a messy scattered heap, and you excavate unblocked top cards into 4 suit foundations (A → K) using 6 descending staging columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `fifty_two_sort` |
| **Family** | 52 Pickup |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/fifty_two_pickup.eats](../../../games/fifty_two_pickup.eats#L418) |
| **Play Online** | [Play 52 Sort](https://solitaireengine.org/?game=fifty_two_sort) |

---

## 1. History & Lineage

- **Origin:** An original SolEngine variant (2026) combining the `DeckDrop` scattered-heap deal of [52 Pickup](./fifty-two-card-pickup.md) with FreeCell-style single-card reserves and spatial excavation.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck (4 suits), all dealt **face-up** from a mid-air `DeckDrop` scatter across the felt (`layout: "scatter"`).
- **Top Bar:** 6 empty **Staging Columns** (`zones 4..9`, top-left) and 4 empty **Foundations** (`zones 0..3`, top-right).
- **Stock:** None (`stock_deal_mode: "none"`).

### Play Mechanics
- Only **unblocked** cards in the scattered heap (cards with no higher-layer card overlapping them) and the top card of each **Staging Column** can be picked up.
- **Foundations (`0..3`):** Build up by suit from **Ace to King**.
- **Staging Columns (`4..9`):** Accept any card when empty, or build **down by 1 rank regardless of suit** (`K → Q → J → ...`).
- Clicking any playable card automatically sends it to its Foundation if legal, builds onto a matching Staging Column, or parks it in an empty Staging Column.
- Undo is enabled (`allow_undo: True`).

### Win & Loss Conditions
- **Victory:** Build all 4 suit foundations from Ace to King (all 52 cards).
- **Loss:** No legal moves remain (all 6 Staging Columns occupied with no legal builds and no unblocked or staging card playable to a Foundation).

---

## 3. Eatscript Implementation Mapping

Defined in [games/fifty_two_pickup.eats](../../../games/fifty_two_pickup.eats#L420) (`layout: "scatter"`, `foundations: 4`, `tableaus: 58`, `stock_deal_mode: "none"`).

- **Zones:** `0..3` = Suit Foundations, `4..9` = Staging Columns (empty tableau slots), `10..61` = 52 scattered face-up cards (`zIndex 1..52`).
- **Callbacks:** `s52_on_deal`, `s52_layout`, `s52_can_pick`, `s52_can_drop`, `s52_on_drop`, `s52_on_card_click`, `s52_eval`, `s52_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` via `solcli.exe` (`demo_seeds: [5, 6, 17, 33, 41]`) using the native C++ `solveFiftyTwoSortBoard` solver in [src/game/solitaire_solver.cpp](../../../src/game/solitaire_solver.cpp).

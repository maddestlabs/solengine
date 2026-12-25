---
id: "sir_tommy"
name: "Sir Tommy"
aka: ["Old Patience", "Try Again"]
family: "Sir Tommy"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Sir Tommy

> **One-line summary:** The oldest documented English-language solitaire (1870) — turn cards one at a time and build 4 suitless Foundations from Ace to King using 4 free-build waste piles.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `sir_tommy` |
| **Family** | Sir Tommy |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats#L312) |
| **Play Online** | [Play Sir Tommy](https://solitaireengine.org/?game=sir_tommy) |

---

## 1. History & Lineage

- **Earliest Known Print Appearance:** Published by Lady Adelaide Cadogan in *Illustrated Games of Patience* (c. 1870) under the name *Sir Tommy* (also called *Old Patience* or *Try Again*) `[Cadogan1870]`, `[Parlett1979]`. Also recorded in `[Dick1883]` and `[MoreheadMottSmith1949]`.
- **Lineage:** The ancestor of the entire waste-pile patience family, including [Calculation](../calculation/calculation.md), [Auld Lang Syne](../auld-lang-syne/auld-lang-syne.md), [Strategy](./strategy.md), [Frog](./frog.md), [Fly](./fly.md), and [Sly Fox](./sly-fox.md). *(Note: not to be confused with [Strategy](./strategy.md), where all 52 cards must be dealt onto 8 waste piles before building any Foundations.)*

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Initial Board:** All 52 cards start face-down in the Stock (`tableau_deal_counts: [0, 0, 0, 0]`). 4 Foundations and 4 Waste Piles start empty.

### Play Mechanics
- **Foundations:** Start with Aces and build **up in rank to King regardless of suit** (`foundation_mode: "rank_up"`).
- **Stock / Draw Slot:** Click Stock to turn **1 card** face-up into the Draw slot (`zone 1`). You must play that card to a Foundation or park it on one of the 4 Waste Piles before drawing again. **No redeals** (`max_redeals: 0`).
- **Waste Piles (4):** Any drawn card may be placed on top of any of the 4 Waste Piles (`tableau_build: "any"`, `empty_tableau: "any"`). Cards on Waste Piles **cannot** be moved between Waste Piles — only their top cards may move to Foundations.

### Win & Loss Conditions
- **Victory:** Build all 52 cards onto the 4 Foundations (Ace to King).
- **Loss:** Stock is exhausted and no top Waste-Pile card can play onto a Foundation.

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats#L312) (`layout: "columns"`, `tableaus: 4`, `foundations: 4`).

| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 52 cards; Draw 1, 0 redeals |
| `1` | Draw Slot | Must play or park before next draw |
| `2..5` | Foundations | Rank up A → K regardless of suit |
| `6..9` | Waste Piles | 4 LIFO parking piles; top card plays only to Foundations |

- **Callbacks:** `st_can_pick`, `st_can_drop`, `st_stock`, `st_status`, `st_eval`.

---

## 4. Solver Considerations

- In the native solver (`solitaire_solver.cpp`), waste-drop-only games benefit from dominant foundation moves and `hasWasteDropDeadlock` cycle pruning across LIFO reserve stacks.
- **Seed Status:** `verified` (seed `42` replay-verified via `solcli.exe`).

---

## 5. References

- `[Cadogan1870]`, `[Dick1883]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[GoodsolPGS]`, `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

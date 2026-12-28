---
id: "monte_carlo"
name: "Monte Carlo"
aka: ["Weddings", "Good Neighbors", "Double and Quits"]
family: "Simple Pairs"
ancestor: "simple_pairs"
decks: 1
info_type: "half_open"
mechanic: "pairing"
status: "documented"
eatscript: "../../../games/simple_pairs.eats"
video: null
---

# Monte Carlo

> **One-line summary:** The beloved 5×5 spatial pairing classic — clear horizontally, vertically, or diagonally adjacent equal-rank pairs, then consolidate the grid and deal fresh cards from Stock.

| Field | Value |
| :--- | :--- |
| **Game ID** | `monte_carlo` |
| **Family** | [Simple Pairs Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (25 grid cards + 27 Stock cards) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/simple_pairs.eats](../../../games/simple_pairs.eats#L321-L361) |
| **Play Online** | [Play Monte Carlo](https://solitaireengine.org/?game=monte_carlo) |

---

## 1. History & Lineage

- **Classic Print Appearance:** Popularized in `[Dick1883]`, `[MoreheadMottSmith1949]`, and `[Parlett1979]`. Its signature **grid consolidation** mechanic — sliding remaining cards left and up in reading order whenever you click Stock — creates delightful chain reactions where previously distant cards suddenly become neighbors.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deal:** 25 face-up cards in a 5×5 grid; remaining 27 cards in Stock.
- **Adjacent Pairing:** Remove any two **horizontally, vertically, or diagonally adjacent** cards of **equal rank**.
- **Consolidate & Refill:** Click Stock at any time to compact all remaining grid cards toward the top-left (in row-major order) and fill trailing empty slots from the Stock.
- **Victory:** Clear all 52 cards.

---

## 3. Solver Considerations

- Choosing *which* pairs to clear before consolidating lets skilled players deliberately line up new adjacent pairs on the next shift — pushing win rates from ~10% (greedy play) to ~25–35% `[GoodsolPGS]`, `[WolterSolitaire]`.

---

## 4. References
- `[Dick1883]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[WolterSolitaire]`, `[GoodsolPGS]`.

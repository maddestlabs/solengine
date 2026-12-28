---
id: "simple_pairs"
name: "Simple Pairs"
aka: ["Pairs", "Simple Pairing"]
family: "Simple Pairs"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "pairing"
status: "documented"
eatscript: "../../../games/simple_pairs.eats"
video: null
---

# Simple Pairs

> **One-line summary:** The briskest 3×3 equal-rank pairing game — match any two cards of the same rank and watch the grid automatically refill from Stock.

| Field | Value |
| :--- | :--- |
| **Game ID** | `simple_pairs` |
| **Family** | [Simple Pairs Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (9 grid cards + 43 Stock cards) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/simple_pairs.eats](../../../games/simple_pairs.eats#L279-L319) |
| **Play Online** | [Play Simple Pairs](https://solitaireengine.org/?game=simple_pairs) |

---

## 1. History & Lineage

- **Origin:** One of the oldest introductory patience games (`[Dick1883]`, `[Parlett1979]`), serving as the simplest possible entry point into rank-pairing mechanics.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deal:** 9 face-up cards in a 3×3 grid; remaining 43 cards in Stock.
- **Pairing:** Clear any two grid cards of **equal rank** (`7♠ + 7♥`). Empty spaces refill automatically from Stock.
- **Victory:** Clear all 52 cards (by the pigeonhole principle, with 9 slots and 13 ranks, a deadlock only occurs when 9 distinct ranks appear simultaneously).

---

## 3. References
- `[Dick1883]`, `[Parlett1979]`, `[GoodsolPGS]`, `[PySolFC]`.

---
id: "thirteens"
name: "Thirteens"
aka: ["Good Thirteen", "Simple Thirteens"]
family: "Simple Addition"
ancestor: "elevens"
decks: 1
info_type: "half_open"
mechanic: "pairing"
status: "documented"
eatscript: "../../../games/simple_addition.eats"
video: null
---

# Thirteens

> **One-line summary:** Flat 5×2 grid version of Pyramid — clear pairs totaling 13 (`A+Q` .. `6+7`) or click Kings alone, with automatic Stock refills.

| Field | Value |
| :--- | :--- |
| **Game ID** | `thirteens` |
| **Family** | [Simple Addition Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (10 grid cards + 42 Stock cards) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/simple_addition.eats](../../../games/simple_addition.eats#L334-L378) |
| **Play Online** | [Play Thirteens](https://solitaireengine.org/?game=thirteens) |

---

## 1. History & Lineage

- **Origin:** Classic 10-card tableau sum-to-13 patience (`[MoreheadMottSmith1949]`, `[Parlett1979]`), closely related to [Pyramid](../pyramid/pyramid.md) without overlapping planar blocking.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deal:** 10 face-up cards in a 5×2 grid; remaining 42 cards in Stock.
- **Clearing:** Pair any two grid cards summing to **13** (`A+Q`, `2+J`, `3+10`, `4+9`, `5+8`, `6+7`), or click any **King (`13`)** alone.
- **Auto-Refill:** Empty grid slots immediately refill from Stock.
- **Victory:** Clear all 52 cards.

---

## 3. References
- `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[GoodsolPGS]`, `[PySolFC]`.

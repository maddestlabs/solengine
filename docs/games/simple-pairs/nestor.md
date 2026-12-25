---
id: "nestor"
name: "Nestor"
aka: ["Vertical"]
family: "Simple Pairs"
ancestor: "simple_pairs"
decks: 1
info_type: "open"
mechanic: "pairing"
status: "documented"
eatscript: "../../../games/simple_pairs.eats"
video: null
---

# Nestor

> **One-line summary:** The classic open-information pairing puzzle — 8 face-up columns of 6 cards (dealt with no duplicate ranks in the same column) plus 4 Reserve cards.

| Field | Value |
| :--- | :--- |
| **Game ID** | `nestor` |
| **Family** | [Simple Pairs Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (all 52 cards visible at deal) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/simple_pairs.eats](../../../games/simple_pairs.eats#L363-L401) |
| **Play Online** | [Play Nestor](https://solitaireengine.org/?game=nestor) |

---

## 1. History & Lineage

- **Origin:** Classic 19th/20th-century open pairing patience (`[MoreheadMottSmith1949]`, `[Parlett1979]`), famous for its clean anti-deadlock deal rule (avoiding duplicate ranks stacked in the same column) and 4-card Reserve that acts as a tactical tie-breaker.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deal:** 48 cards dealt face-up into **8 columns of 6 cards**, plus **4 face-up Reserve cards** (all 52 cards visible).
- **Pairing:** Clear any two exposed cards (column tops and/or Reserve cards) of **equal rank**.
- **Victory:** Clear all 52 cards.

---

## 3. Solver Considerations

- With full information across 8 columns + 4 Reserve cards, Nestor is a crisp lookahead puzzle (~60–75% solvable under strong search `[WolterSolitaire]`, `[GoodsolPGS]`). Prefer clearing pairs from the tallest columns first.

---

## 4. References
- `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[WolterSolitaire]`, `[GoodsolPGS]`, `[PySolFC]`.

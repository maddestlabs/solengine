---
id: "elevens"
name: "Elevens"
aka: ["Eleven Up", "J-Q-K"]
family: "Simple Addition"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "pairing"
status: "documented"
eatscript: "../../../games/simple_addition.eats"
video: null
---

# Elevens

> **One-line summary:** The quintessential 3×3 addition patience — pair cards summing to 11 (`A+10` .. `5+6`), or clear a full `J-Q-K` royal trio whenever all three appear together.

| Field | Value |
| :--- | :--- |
| **Game ID** | `elevens` |
| **Family** | [Simple Addition Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (9 grid cards + 43 Stock cards) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/simple_addition.eats](../../../games/simple_addition.eats#L290-L332) |
| **Play Online** | [Play Elevens](https://solitaireengine.org/?game=elevens) |

---

## 1. History & Lineage

- **Classic Print Appearance:** Documented across `[Dick1883]`, `[MoreheadMottSmith1949]`, and `[Parlett1979]` as the archetype of simple-addition patiences; widely taught in introductory computer-science curricula (notably the AP Computer Science *Elevens Lab*).

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deal:** 9 face-up cards in a 3×3 grid; remaining 43 cards in Stock.
- **Pairs to 11:** Pair any two grid cards totaling **11** (`A+10`, `2+9`, `3+8`, `4+7`, `5+6`).
- **Royal Trio:** Whenever at least one **Jack, Queen, and King** are simultaneously present on the grid, click any of them to clear the `J-Q-K` trio together.
- **Auto-Refill:** Empty slots refill automatically from Stock.
- **Victory:** Clear all 52 cards.

---

## 3. Solver Considerations

- Even with optimal choice of which pairs to clear when multiples exist, Elevens is a brisk, high-variance game (~10–15% win rate `[WolterSolitaire]`, `[GoodsolPGS]`).

---

## 4. References
- `[Dick1883]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[WolterSolitaire]`, `[GoodsolPGS]`.

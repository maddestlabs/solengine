---
id: "block_ten"
name: "Block Ten"
aka: ["Block Eleven (Related)", "Tens"]
family: "Simple Addition"
ancestor: "elevens"
decks: 1
info_type: "half_open"
mechanic: "pairing"
status: "documented"
eatscript: "../../../games/simple_addition.eats"
video: null
---

# Block Ten

> **One-line summary:** A tense 3×3 addition puzzle where pairs sum to 10, court cards pair by rank, and **Tens permanently freeze their grid slots**.

| Field | Value |
| :--- | :--- |
| **Game ID** | `block_ten` |
| **Family** | [Simple Addition Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (9 grid cards + 43 Stock cards) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/simple_addition.eats](../../../games/simple_addition.eats#L247-L288) |
| **Play Online** | [Play Block Ten](https://solitaireengine.org/?game=block_ten) |

---

## 1. History & Lineage

- **Origin:** A clever Victorian/20th-century twist on [Elevens](elevens.md) documented in `[MoreheadMottSmith1949]` and `[Parlett1979]`. As the four Tens appear in the 3×3 grid, they cannot be removed and shrink your active play area from 9 slots down to 5.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deal:** 9 face-up cards in a 3×3 grid; remaining 43 cards in Stock.
- **Pairing:** Clear any two grid cards that **sum to 10** (`A+9`, `2+8`, `3+7`, `4+6`, `5+5`) OR matching **Court pairs** (`J+J`, `Q+Q`, `K+K`).
- **Blocking Tens:** **Tens (`10`) can never be cleared** — they permanently occupy their grid cells.
- **Refill:** Cleared slots automatically refill from the Stock.
- **Victory:** Clear all 48 non-Ten cards (leaving only the four Tens).

---

## 3. References
- `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[GoodsolPGS]`, `[PySolFC]`.

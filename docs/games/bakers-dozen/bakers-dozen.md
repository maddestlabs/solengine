---
id: "bakers_dozen"
name: "Baker's Dozen"
aka: ["Thirteen Columns", "Spanish Patience (Related)"]
family: "Baker's Dozen"
ancestor: null
decks: 1
info_type: "open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/bakers_dozen.eats"
video: null
---

# Baker's Dozen

> **One-line summary:** The brisk, open-information 13-column classic — Kings automatically sink to the bottom of their columns, build down regardless of suit, and empty columns stay empty.

| Field | Value |
| :--- | :--- |
| **Game ID** | `bakers_dozen` |
| **Family** | Baker's Dozen |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (all 52 cards visible at deal) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/bakers_dozen.eats](../../../games/bakers_dozen.eats#L9-L120) |
| **Play Online** | [Play Baker's Dozen](https://solitaireengine.org/?game=bakers_dozen) |

---

## 1. History & Lineage

- **Classic Print Appearance:** A staple of 19th- and 20th-century patience books (`[Dick1883]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`), named for its **13 columns** of 4 cards (`13 × 4 = 52`).
- **The Sinking-Kings Signature:** Moving any dealt King to the bottom of its column prevents immediate unsolvable traps where a King buries an Ace or Two right from the start `[Parlett1979]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deal:** 13 open columns of 4 face-up cards each (52 cards). Any Kings are immediately sunk to the bottom of their respective columns (`bd_on_deal()`).
- **Foundations (4 piles):** Build **up in suit** from Ace to King.
- **Tableau (13 columns):** Build **down by rank regardless of suit** (single top card only). **Empty columns cannot be filled.**
- **Victory:** All 52 cards reach the 4 Foundations.

---

## 3. Eatscript Implementation Mapping

Defined in [games/bakers_dozen.eats](../../../games/bakers_dozen.eats#L9-L120): Zones `0..3` Foundations, `4..16` Tableau columns (`[4×13]`), callbacks `bd_on_deal`, `bd_can_pick`, `bd_can_drop`, `bd_status`, `bd_eval`.

---

## 4. Solver Considerations

- Highly winnable pure-skill puzzle: exact solvers win **~80–83%** of deals (`[BlakeGent2019]`, `[WolterSolitaire]`). Avoid carelessly covering low cards in columns that already have a King at the bottom.

---

## 5. References
- `[Dick1883]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[BlakeGent2019]`, `[WolterSolitaire]`, `[GoodsolPGS]`.

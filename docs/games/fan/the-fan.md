---
id: "the_fan"
name: "The Fan"
aka: ["Shamrocks II", "Scotch Patience (Variant)"]
family: "Fan"
ancestor: "la_belle_lucie"
decks: 1
info_type: "open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/fan.eats"
video: null
---

# The Fan

> **One-line summary:** Pure-skill open fan puzzle — 18 fans of 3, zero redeals, same-suit single-card building, and Kings-only empty spaces.

| Field | Value |
| :--- | :--- |
| **Game ID** | `the_fan` |
| **Family** | [Fan Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (all 52 cards visible at deal) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats#L115-L154) |
| **Play Online** | [Play The Fan](https://solitaireengine.org/?game=the_fan) |

---

## 1. History & Lineage

- **Origin:** A crisp, zero-redeal pure-skill cousin of [La Belle Lucie](la-belle-lucie.md) documented in `[MoreheadMottSmith1949]` and `[Parlett1979]`. Trading away the 2 shuffles in exchange for allowing **Kings into empty fans** turns the game from a shuffle-mitigation game into a tight combinatorial puzzle.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deal:** 17 face-up fans of 3 cards + 1 single-card fan (52 cards total).
- **Foundations:** Build **up in suit** from Ace to King.
- **Tableau:** Build **down in the same suit** (single top card only). **Only Kings** may move into an empty fan.
- **Redeals:** **0** (no redeals).
- **Victory:** All 52 cards reach the 4 Foundations.

---

## 3. Eatscript Implementation Mapping

Defined in [games/fan.eats](../../../games/fan.eats#L115-L154) with `tableaus: 18`, `foundations: 4`, `empty_tableau: "king"`, `max_redeals: 0`.

---

## 4. Solver Considerations

- With zero redeals and only Kings able to reuse empty spaces, The Fan is a stern open puzzle (~35–45% solvable under exact search `[BlakeGent2019]`, `[WolterSolitaire]`).

---

## 5. References
- `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[BlakeGent2019]`, `[WolterSolitaire]`, `[GoodsolPGS]`.

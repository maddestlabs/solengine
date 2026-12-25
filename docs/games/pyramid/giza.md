---
id: "giza"
name: "Giza"
aka: ["Open Pyramid"]
family: "Pyramid"
ancestor: "pyramid"
decks: 1
info_type: "open"
mechanic: "pairing"
status: "documented"
eatscript: "../../../games/pyramid.eats"
video: null
---

# Giza

> **One-line summary:** Michael Keller's pure-skill open Pyramid — replaces the hidden Stock with 8 face-up 3-card reserve columns so every card is visible from move one.

| Field | Value |
| :--- | :--- |
| **Game ID** | `giza` |
| **Family** | [Pyramid Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information — all 52 cards visible at deal) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/pyramid.eats](../../../games/pyramid.eats#L190-L249) |
| **Play Online** | [Play Giza](https://solitaireengine.org/?game=giza) |

---

## 1. History & Lineage

- **Invention:** Designed by solitaire researcher **Michael Keller** `[KellerSolLab]` to transform [Pyramid](pyramid.md) from a luck-heavy hidden-stock game into a **pure-skill open-information puzzle** analogous to FreeCell.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Pyramid (28 cards):** Identical 7-row overlapping face-up triangle.
- **Open Reserve (24 cards):** Instead of a face-down Stock, the remaining 24 cards are dealt face-up into **8 columns of 3 cards** (only the bottom exposed card of each column is playable at a time).

### Play Mechanics
- Pair any two uncovered cards (from the Pyramid and/or the tops of the 8 Reserve columns) that sum to **13**; clear Kings alone.
- **Victory:** Clear all 28 cards of the Pyramid.

---

## 3. Eatscript Implementation Mapping

Defined in [games/pyramid.eats](../../../games/pyramid.eats#L190-L249) with `is_giza = True` (`31..38` = 8 open Reserve columns, `3..30` = Pyramid, `2` = Discard).

---

## 4. Solver Considerations

- With all 52 cards visible and 8 parallel reserve access points, Giza is dramatically more strategic and winnable than standard Pyramid (~40–50% solvable under strong search `[GoodsolPGS]`, `[KellerSolLab]`).

---

## 5. References
- `[KellerSolLab]`, `[GoodsolPGS]`, `[PySolFC]`.

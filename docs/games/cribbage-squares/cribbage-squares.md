---
id: "cribbage_squares"
name: "Cribbage Squares"
aka: ["Cribbage Patience", "Cribbage Solitaire"]
family: "Cribbage Squares"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "grid_scoring"
status: "documented"
eatscript: "../../../games/cribbage_squares.eats"
video: null
---

# Cribbage Squares

> **One-line summary:** Classic 4×4 cribbage patience — place 16 drawn cards into a square grid, cut a shared 17th Starter card, and score 61+ points across all 8 hands (4 rows + 4 columns).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `cribbage_squares` |
| **Family** | Cribbage Squares |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/cribbage_squares.eats](../../../games/cribbage_squares.eats#L356) |
| **Play Online** | [Play Cribbage Squares](https://solitaireengine.org/?game=cribbage_squares) |

---

## 1. History & Lineage

- **Origin:** A golden-age grid-scoring patience combining the 4×4 square structure of Poker Squares with standard cribbage hand scoring `[MoreheadMottSmith1949]`, `[Parlett1979]`. Also featured in `[GoodsolPGS]` and `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Grid:** An empty **4×4 grid** (16 slots).
- **Stock:** Remaining cards drawn 1 at a time into the Active Card slot (no redeals).

### Play Mechanics
- Drag or click to place each drawn card into any empty square of the 4×4 grid. Once placed, cards cannot be moved.
- After all **16** cards are placed, the **17th Starter card** is automatically cut and shared by all 8 hands (4 rows + 4 columns).
- Each 5-card hand (4 grid cards + Starter) is scored using standard cribbage rules: **Fifteens**, **Pairs**, **Runs**, **Flushes**, and **His Nobs**.

### Win & Loss Conditions
- **Victory:** Reach a combined score of **61 or more** cribbage points across the 8 hands.
- **Loss:** Finish all 16 placements with fewer than 61 points.

---

## 3. Eatscript Implementation Mapping

Defined in [games/cribbage_squares.eats](../../../games/cribbage_squares.eats#L356) (`layout: "grid"`, `grid_cols: 4`, `tableaus: 16`, `foundations: 2`, `supports_solver: True`, `prefer_curated_solvable: True`).

- **Zones:** `0` = Active Card, `1` = Starter Card (cut after 16 placements), `2..17` = 4×4 Cribbage Grid (16 cells).
- **Callbacks:** `cs_on_deal`, `cs_can_pick`, `cs_can_drop`, `cs_stock`, `cs_on_turn_end`, `cs_status`, `cs_eval`.
- **Stats:** `SCORE` (combined cribbage points), `PLACED` (cards placed out of 16).

---

## 4. Solver Considerations

- Unlike building patience games, the branching factor strictly shrinks from 16 down to 1 (fixed depth 16) with zero cycles.
- **Seed Status:** `verified` (seed `1` replay-verified via `solcli.exe`).

---

## 5. References

- `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[GoodsolPGS]`, `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "tuxedo"
name: "Tuxedo"
aka: []
family: "FreeCell"
ancestor: "penguin"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
video: null
---

# Tuxedo

> **One-line summary:** The Ace-based sibling of Penguin: 7 FreeCells and 7 open columns (`8, 7, 7, 8, 7, 7, 8`), building down in suit with Kings-only empty spaces and unrestricted same-suit sequence moves.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `tuxedo` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open *(all 52 cards dealt face-up)* |
| **Status** | `implemented` |
| **Seed Status** | `verified` *(seed `2026`)* |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Tuxedo](https://solitaireengine.org/?game=tuxedo) |

---

## 1. History & Lineage

- **Nomenclature & Reference Coverage:** Documented in `[PySolFC]`, `[WolterSolitaire]` (Politaire), and `[GoodsolPGS]`.
- **Lineage:** Direct descendant of [Penguin](./penguin.md), removing Penguin's random Beak starter cards and wrapping ranks in favor of standard Ace-to-King foundations and Kings-only empty columns.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **FreeCells (7 slots):** Start empty.
- **Foundations (4 piles):** Start empty (no cards pre-dealt) `[PySolFC]`.
- **Tableau (7 columns):** All 52 cards dealt face-up across 7 columns (`8, 7, 7, 8, 7, 7, 8` — the extra 3 cards go to columns 1, 4, and 7) `[PySolFC]`.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau:** Build down in the **same suit**. Any properly ordered same-suit descending sequence may be moved together as a unit regardless of length.
- **Empty Columns:** Only a **King** (or a valid same-suit sequence headed by a King) may fill an empty column `[GoodsolPGS]`, `[WolterSolitaire]`.
- **FreeCells:** Each of the 7 cells holds 1 card at a time.

### Win & Loss Conditions
- **Victory:** All 52 cards moved to the 4 Foundations.
- **Loss / Deadlock:** No productive legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..6` | FreeCells | 7 single-card holding cells |
| `7..10` | Foundations | Suit-up A→K |
| `11..17` | Tableau | 7 open columns (`8,7,7,8,7,7,8`), same-suit down, Kings only to empty |

### Callbacks & Shared Helpers
- `eval_heuristic`: `tux_eval` → `fc_eval(6, 7, 10, 11, 17, True, 20, 25, 25)`.
- `can_pick`: `tux_pick` — single card from `0..6` or any ordered same-suit run on `11..17`.
- `can_drop`: `tux_drop` — single card to empty cell, suit-up A→K to foundations, same-suit down (King on empty) on `11..17`.
- `get_status`: `tux_status` → `fc_status(7, 10)`.

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** With 7 FreeCells and same-suit ordered sequence moves, Tuxedo is highly winnable and solves rapidly in the native FreeCell solver.

---

## 5. References

- `[PySolFC]` — PySolFC Rules for *Tuxedo* (`tuxedo.html`).
- `[WolterSolitaire]` — Politaire Rules for *Tuxedo* (`politaire.com/help/tuxedo`).
- `[GoodsolPGS]` — Pretty Good Solitaire game catalog (*Tuxedo*).

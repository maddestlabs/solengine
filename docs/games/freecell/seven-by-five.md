---
id: "seven_by_five"
name: "Seven by Five"
aka: []
family: "FreeCell"
ancestor: "freecell"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
video: null
---

# Seven by Five

> **One-line summary:** A FreeCell geometry variant with 5 FreeCells and 7 deeper tableau columns (`8, 8, 8, 7, 7, 7, 7`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `seven_by_five` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open *(all 52 cards dealt face-up)* |
| **Status** | `implemented` |
| **Seed Status** | `verified` *(seed `2026`)* |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Seven by Five](https://solitaireengine.org/?game=seven_by_five) |

---

## 1. History & Lineage

- **Nomenclature & Reference Coverage:** Documented in `[PySolFC]`, `[WolterSolitaire]` (Politaire), and `[GoodsolPGS]`.
- **Lineage:** Direct geometric variant of [FreeCell](./freecell.md), shifting from 8×4 (8 columns, 4 cells) to 7×5 (7 columns, 5 cells), alongside its tighter sibling [Seven by Four](./seven-by-four.md).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **FreeCells (5 slots):** Start empty `[PySolFC]`.
- **Foundations (4 piles):** Start empty.
- **Tableau (7 columns):** All 52 cards dealt face-up (`8, 8, 8, 7, 7, 7, 7`).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau:** Build down in alternating colors; ordered runs move within FreeCell supermove capacity; any card fills empty spaces.
- **FreeCells:** Each of the 5 cells holds 1 card at a time.

### Win & Loss Conditions
- **Victory:** All 52 cards moved to the 4 Foundations.
- **Loss / Deadlock:** No productive legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..4` | FreeCells | 5 single-card holding cells |
| `5..8` | Foundations | Suit-up A→K |
| `9..15` | Tableau | 7 open columns (`8,8,8,7,7,7,7`), alt-color down, any card to empty |

### Callbacks & Shared Helpers
- `eval_heuristic`: `s5_eval` → `fc_eval(4, 5, 8, 9, 15, False, 25, 30, 20)`.
- `can_pick`: `s5_pick` → `fc_can_pick(4, 9, 15, False, z, i)`.
- `can_drop`: `s5_drop` → `fc_can_drop(4, 5, 8, 9, 15, False, False, fz, i, tz)`.
- `get_status`: `s5_status` → `fc_status(5, 8)`.

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** The 5th FreeCell provides generous early parking capacity, yielding very high solvability and fast native solver convergence.

---

## 5. References

- `[PySolFC]` — PySolFC Rules for *Seven by Five* (`sevenbyfive.html`).
- `[WolterSolitaire]` — Politaire Rules for *Seven by Five* (`politaire.com/help/sevenbyfive`).
- `[GoodsolPGS]` — Pretty Good Solitaire game catalog (*Seven by Five*).

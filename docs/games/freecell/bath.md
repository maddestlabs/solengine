---
id: "bath"
name: "Bath"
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

# Bath

> **One-line summary:** A tight 2-cell FreeCell variant dealt across 10 stair-stepped open columns (`1..8, 8, 8`) with alternating-color building and any card filling empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `bath` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open *(all 52 cards dealt face-up)* |
| **Status** | `implemented` |
| **Seed Status** | `verified` *(seed `2026`)* |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Bath](https://solitaireengine.org/?game=bath) |

---

## 1. History & Lineage

- **Nomenclature & Reference Coverage:** Documented across `[PySolFC]`, `[WolterSolitaire]` (Politaire), and `[GoodsolPGS]`.
- **Lineage:** Directly derived from [FreeCell](./freecell.md), trading two FreeCells for two extra tableau columns arranged in a [Somerset](../klondike/somerset.md)-like stair-step (`1..8, 8, 8`) so the shortest leftmost columns can be emptied early to expand supermove capacity.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **FreeCells (2 slots):** Start empty.
- **Foundations (4 piles):** Start empty.
- **Tableau (10 columns):** All 52 cards dealt face-up in columns of `1, 2, 3, 4, 5, 6, 7, 8, 8, 8` `[PySolFC]`.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau:** Build down in alternating colors. Ordered alternating-color runs move together up to standard FreeCell supermove capacity `(empty_cells + 1) * 2^(empty_non_target_columns)`.
- **Empty Columns:** Any card (or valid supermove run) may fill an empty column.
- **FreeCells:** Each of the 2 cells holds at most 1 card at a time.

### Win & Loss Conditions
- **Victory:** All 52 cards moved to the 4 Foundations.
- **Loss / Deadlock:** No productive legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | FreeCells | 2 single-card temporary holding cells |
| `2..5` | Foundations | Suit-up A→K |
| `6..15` | Tableau | 10 open columns (`1..8, 8, 8`), alt-color down, any card to empty |

### Callbacks & Shared Helpers
- `eval_heuristic`: `bath_eval` → `fc_eval(1, 2, 5, 6, 15, False, 25, 30, 20)`.
- `can_pick`: `bath_pick` → `fc_can_pick(1, 6, 15, False, z, i)`.
- `can_drop`: `bath_drop` → `fc_can_drop(1, 2, 5, 6, 15, False, False, fz, i, tz)`.
- `get_status`: `bath_status` → `fc_status(2, 5)`.

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Clearing the 1-card and 2-card leftmost columns quickly opens empty-column multipliers that compensate for having only 2 FreeCells.

---

## 5. References

- `[PySolFC]` — PySolFC Rules for *Bath* (`bath.html`).
- `[WolterSolitaire]` — Politaire Rules for *Bath* (`politaire.com/help/bath`).
- `[GoodsolPGS]` — Pretty Good Solitaire game catalog (*Bath*).

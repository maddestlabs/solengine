---
id: "seven_by_four"
name: "Seven by Four"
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

# Seven by Four

> **One-line summary:** A tighter FreeCell geometry with 4 FreeCells and only 7 tableau columns (`8, 8, 8, 7, 7, 7, 7`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `seven_by_four` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open *(all 52 cards dealt face-up)* |
| **Status** | `implemented` |
| **Seed Status** | `verified` *(seed `2026`)* |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Seven by Four](https://solitaireengine.org/?game=seven_by_four) |

---

## 1. History & Lineage

- **Nomenclature & Reference Coverage:** Documented in `[PySolFC]`, `[WolterSolitaire]` (Politaire), and `[GoodsolPGS]`.
- **Lineage:** Tighter 7-column variant of [FreeCell](./freecell.md) (one fewer column than standard 8×4 FreeCell, and one fewer FreeCell than [Seven by Five](./seven-by-five.md)).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **FreeCells (4 slots):** Start empty `[PySolFC]`.
- **Foundations (4 piles):** Start empty.
- **Tableau (7 columns):** All 52 cards dealt face-up (`8, 8, 8, 7, 7, 7, 7`).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau:** Build down in alternating colors; ordered runs move within FreeCell supermove capacity; any card fills empty spaces.
- **FreeCells:** Each of the 4 cells holds 1 card at a time.

### Win & Loss Conditions
- **Victory:** All 52 cards moved to the 4 Foundations.
- **Loss / Deadlock:** No productive legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..3` | FreeCells | 4 single-card holding cells |
| `4..7` | Foundations | Suit-up A→K |
| `8..14` | Tableau | 7 open columns (`8,8,8,7,7,7,7`), alt-color down, any card to empty |

### Callbacks & Shared Helpers
- `eval_heuristic`: `s4_eval` → `fc_eval(3, 4, 7, 8, 14, False, 25, 30, 20)`.
- `can_pick`: `s4_pick` → `fc_can_pick(3, 8, 14, False, z, i)`.
- `can_drop`: `s4_drop` → `fc_can_drop(3, 4, 7, 8, 14, False, False, fz, i, tz)`.
- `get_status`: `fc4_status` → `fc_status(4, 7)`.

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Removing one tableau column increases column depth and reduces early maneuver room compared to standard FreeCell, making early empty-column creation the primary strategic pivot.

---

## 5. References

- `[PySolFC]` — PySolFC Rules for *Seven by Four* (`sevenbyfour.html`).
- `[WolterSolitaire]` — Politaire Rules for *Seven by Four* (`politaire.com/help/sevenbyfour`).
- `[GoodsolPGS]` — Pretty Good Solitaire game catalog (*Seven by Four*).

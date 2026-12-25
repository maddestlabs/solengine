---
id: "triple_freecell"
name: "Triple FreeCell"
aka: []
family: "FreeCell"
ancestor: "freecell"
decks: 3
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
---

# Triple FreeCell

> **One-line summary:** Three-deck open FreeCell across 13 columns of 12 cards with 10 FreeCells and 12 suit foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `triple_freecell` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 3 (156 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Triple FreeCell](https://solitaireengine.org/?game=triple_freecell) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Three-deck expansion of [FreeCell](./freecell.md) and [Double FreeCell](./double-freecell.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 3 standard 52-card decks (156 cards).
- **Tableau:** 13 open columns of 12 cards each (all 156 cards face-up).
- **FreeCells:** 10 empty single-card holding cells.
- **Foundations:** 12 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered alternating-color runs move via FreeCell supermove capacity `(empty_cells + 1) × 2^(empty_non_target_columns)`.
- **Empty Columns:** Any card or legal supermove sequence may fill an empty column.
- **FreeCells:** Each cell holds at most 1 card at a time.
- **Foundations:** Build up in suit from Ace to King across 12 piles.

### Win & Loss Conditions
- **Victory:** All 156 cards built onto the 12 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..9` | FreeCells | 10 empty single-card cells |
| `10..21` | Foundations | 12 piles, build up in suit A→K |
| `22..34` | Tableau | 13 open columns × 12 cards |

### Callbacks & Shared Helpers
- `triple_freecell` definition using the shared parameterized FreeCell helpers in [games/freecell.eats](../../../games/freecell.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Fully open (156 visible cards).
- **Search Profile:** Large branching factor (13 columns + 10 cells), though 10 empty FreeCells provide generous maneuverability for uncovering Aces and building long alternating runs.

---

## 5. References

- `[PySolFC]` — *Triple FreeCell* rules (`pysolfc.sourceforge.io/doc/rules/triplefreecell.html`).
- `[WolterSolitaire]` — Politaire *Triple FreeCell* listing (`politaire.com/help/triplefreecell`).
- `[GoodsolPGS]` — *Triple FreeCell* rules (`goodsol.com/games/triplefreecell.html`).

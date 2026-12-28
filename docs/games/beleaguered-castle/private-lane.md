---
id: "private_lane"
name: "Private Lane"
aka: []
family: "Beleaguered Castle"
ancestor: "streets_and_alleys"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
---

# Private Lane

> **One-line summary:** Streets and Alleys with 2 empty Free Cells: all 52 cards open across 8 columns (`7×4, 6×4`), building down regardless of suit.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `private_lane` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Private Lane](https://solitaireengine.org/?game=private_lane) |

---

## 1. History & Lineage

- **Lineage:** Two-cell relaxation of [Streets and Alleys](./streets-and-alleys.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all 52 cards dealt **face-up**.
- **Tableau:** 8 open columns — four columns of 7 cards and four columns of 6 cards (`[7, 7, 7, 7, 6, 6, 6, 6]`).
- **Free Cells:** 2 empty single-card temporary holding cells.
- **Foundations:** 4 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down by rank **regardless of suit**, moving one card at a time. Any single card fills an empty column.
- **Free Cells:** Each cell holds at most 1 single card.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Free Cells | 2 empty single-card cells |
| `2..5` | Foundations | Build up in suit A→K |
| `6..13` | Tableau | 8 open columns (`[7×4, 6×4]`) |

### Callbacks & Shared Helpers
- `pl_eval`, `pl_pick`, `pl_drop`, and `bast_status` in [games/freecell.eats](../../../games/freecell.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Adding 2 Free Cells to Streets and Alleys dramatically increases winnability while keeping native search very fast.

---

## 5. References

- `[PySolFC]` — *Private Lane* rules (`pysolfc.sourceforge.io/doc/rules/privatelane.html`).
- `[WolterSolitaire]` — Politaire *Private Lane* listing (`politaire.com/help/privatelane`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

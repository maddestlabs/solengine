---
id: "ten_by_one"
name: "Ten By One"
aka: []
family: "FreeCell"
ancestor: "bastion"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
---

# Ten By One

> **One-line summary:** Bastion with 1 empty Free Cell: all 52 cards open across 10 columns (`6, 6, 5×8`), building up or down in suit one card at a time.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `ten_by_one` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Ten By One](https://solitaireengine.org/?game=ten_by_one) |

---

## 1. History & Lineage

- **Lineage:** Single-cell variant of [Bastion](./bastion.md) and [Fortress](../beleaguered-castle/fortress.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all 52 cards dealt **face-up**.
- **Tableau:** 10 open columns — two columns of 6 cards and eight columns of 5 cards (`[6, 6, 5×8]`).
- **Free Cell:** 1 empty single-card temporary holding cell.
- **Foundations:** 4 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build **up or down in same suit**, moving one card at a time. Any single card may fill an empty column.
- **Free Cell:** Holds at most 1 card at a time.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Free Cell | 1 empty single-card cell |
| `1..4` | Foundations | Build up in suit A→K |
| `5..14` | Tableau | 10 open columns (`[6, 6, 5×8]`) |

### Callbacks & Shared Helpers
- `tbo_eval`, `tbo_pick`, `tbo_drop`, and `tbo_status` in [games/freecell.eats](../../../games/freecell.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Bidirectional same-suit building plus 1 empty Free Cell yields high tactical maneuverability and fast native solvability.

---

## 5. References

- `[PySolFC]` — *Ten by One* rules (`pysolfc.sourceforge.io/doc/rules/tenbyone.html`).
- `[WolterSolitaire]` — Politaire *Ten By One* listing (`politaire.com/help/tenbyone`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

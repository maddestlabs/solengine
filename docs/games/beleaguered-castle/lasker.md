---
id: "lasker"
name: "Lasker"
aka: []
family: "Beleaguered Castle"
ancestor: "chessboard"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/beleaguered_castle.eats"
---

# Lasker

> **One-line summary:** Chessboard with movable same-suit sequences: dynamic wrapping Foundation base rank and 10 open columns building up or down in suit.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `lasker` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Lasker](https://solitaireengine.org/?game=lasker) |

---

## 1. History & Lineage

- **Lineage:** Sequence-moving variant of [Chessboard](./chessboard.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all 52 cards dealt **face-up**.
- **Tableau:** 10 open columns — two columns of 6 cards and eight columns of 5 cards (`[6, 6, 5×8]`).
- **Foundations:** 4 empty piles; the first card moved to a Foundation sets the **base rank** for all 4 Foundations.

### Play Mechanics
- **Foundations:** Build up in suit from the chosen base rank, wrapping King to Ace.
- **Tableau Building:** Build **up or down in same suit** wrapping King to Ace; valid same-suit sequences move together as a unit. Any card or valid sequence may fill an empty column.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `2..5` | Foundations | Dynamic base rank; build up in suit wrapping K→A |
| `6..15` | Tableau | 10 open columns (`[6, 6, 5×8]`) |

### Callbacks & Shared Helpers
- `lask_pick`, `lask_drop` alongside `bc10_eval` and `bc_std_status` in [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Allowing same-suit sequences to move together makes Lasker markedly more forgiving than single-card Chessboard.

---

## 5. References

- `[PySolFC]` — *Lasker* rules (`pysolfc.sourceforge.io/doc/rules/lasker.html`).
- `[WolterSolitaire]` — Politaire *Lasker* listing (`politaire.com/help/lasker`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

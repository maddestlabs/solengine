---
id: "queen_victoria"
name: "Queen Victoria"
aka: []
family: "Klondike"
ancestor: "king_albert"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Queen Victoria

> **One-line summary:** Open King Albert (9-column triangle + 7-card open reserve) relaxed to allow moving ordered alternating-color sequences together.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `queen_victoria` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Queen Victoria](https://solitaireengine.org/?game=queen_victoria) |

---

## 1. History & Lineage

- **Lineage:** More accessible descendant of [King Albert](./king-albert.md) (the 9-column Belgian-reserve open Klondike) that permits moving properly built alternating-color tableau sequences as a unit, documented in `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all 52 cards dealt **face-up**.
- **Tableau:** 9 columns dealt in a triangle (`[9, 8, 7, 6, 5, 4, 3, 2, 1]` = 45 cards).
- **Reserve:** Remaining 7 cards dealt face-up into 7 single-card open reserve slots (playable at any time; cannot be refilled).
- **Foundations:** 4 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**. Properly ordered alternating-color descending sequences may be moved together as a unit. Any card or valid sequence may fill an empty column.
- **Reserve:** Any of the 7 reserve cards may play onto a Foundation or Tableau column; empty reserve slots stay empty.
- **Foundations:** Build up in suit from Ace to King (single cards).

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..6` | Open Reserve | 7 single-card face-up reserve slots (no drop) |
| `7..10` | Foundations | Build up in suit A→K |
| `11..19` | Tableau | 9 open columns (`[9, 8, 7, 6, 5, 4, 3, 2, 1]`) |

### Callbacks & Shared Helpers
- `qv_can_pick`, `qv_can_drop` alongside `ka_eval` and `ka_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Sequence movement makes Queen Victoria dramatically more solvable than single-card King Albert; the native fast solver handles it directly via `freeCellsNoDrop`.

---

## 5. References

- `[PySolFC]` — *Queen Victoria* rules (`pysolfc.sourceforge.io/doc/rules/queenvictoria.html`).
- `[WolterSolitaire]` — Politaire *Queen Victoria* listing (`politaire.com/help/queenvictoria`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

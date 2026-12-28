---
id: "castles_end"
name: "Castle's End"
aka: ["Castles End"]
family: "Beleaguered Castle"
ancestor: "bastion"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
---

# Castle's End

> **One-line summary:** Bastion with a player-chosen wrapping Foundation base rank and alternating-color up-or-down tableau building.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `castles_end` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Castle's End](https://solitaireengine.org/?game=castles_end) |

---

## 1. History & Lineage

- **Lineage:** Strategic variant of [Bastion](../freecell/bastion.md) documented in `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all 52 cards dealt **face-up**.
- **Tableau:** 10 columns of 5 cards each (50 cards).
- **Free Cells:** 2 single-card reserve cells, each initially dealt 1 of the remaining 2 cards.
- **Foundations:** 4 empty piles.

### Play Mechanics
- **Opening Foundation Choice:** Before any other move is made, the player must move **any one exposed card** to a Foundation pile. That card establishes the **base rank** for all 4 Foundations `[PySolFC]`, `[GoodsolPGS]`.
- **Foundations:** Build up in suit from the chosen base rank, wrapping from King to Ace as needed.
- **Tableau Building:** Build **up or down in alternating colors**, one card at a time. Any single card may fill an empty column.
- **Free Cells:** Each cell holds at most 1 card (usable once the opening Foundation card has been placed).

### Win & Loss Conditions
- **Victory:** All 52 cards are built onto the 4 Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Free Cells | 2 single-card cells (both pre-filled on deal) |
| `2..5` | Foundations | Dynamic base rank (first move); build up in suit wrapping K→A |
| `6..15` | Tableau | 10 open columns of 5 (`[5×10]`); up/down alternating color |

### Callbacks & Shared Helpers
- `ce_base_rank`, `ce_eval`, `ce_pick`, `ce_drop`, and `bast_status` in [games/freecell.eats](../../../games/freecell.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** The opening move branches over up to 12 exposed cards to pick the optimal base rank; choosing a rank whose four copies are shallowly buried yields high solvability.

---

## 5. References

- `[GoodsolPGS]` — *Castle's End* rules (`goodsol.com/games/castlesend.html`).
- `[PySolFC]` — *Castles End* rules (`pysolfc.sourceforge.io/doc/rules/castlesend.html`).
- `[WolterSolitaire]` — Politaire *Castle's End* listing (`politaire.com/help/castlesend`).

---
id: "penelopes_web"
name: "Penelope's Web"
aka: []
family: "Beleaguered Castle"
ancestor: "streets_and_alleys"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/beleaguered_castle.eats"
---

# Penelope's Web

> **One-line summary:** Stricter Streets and Alleys: all 52 cards open across 8 columns (`7×4`, `6×4`), building down regardless of suit with Kings only to empty spaces.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `penelopes_web` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Penelope's Web](https://solitaireengine.org/?game=penelopes_web) |

---

## 1. History & Lineage

- **Lineage:** Tighter variant of [Streets and Alleys](./streets-and-alleys.md) (and [Beleaguered Castle](./beleaguered-castle.md)) that restricts empty tableau columns to Kings only, documented in `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all 52 cards dealt **face-up**.
- **Tableau:** 8 columns — four columns of 7 cards and four columns of 6 cards (`[7, 7, 7, 7, 6, 6, 6, 6]`).
- **Foundations:** 4 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down by rank regardless of suit, moving one card at a time. Only a **King** may fill an empty column.
- **Foundations:** Move Aces to empty Foundations and build up in suit to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `2..5` | Foundations | Build up in suit A→K |
| `6..13` | Tableau | 8 open columns (`[7, 7, 7, 7, 6, 6, 6, 6]`) |

### Callbacks & Shared Helpers
- Uses `pw_drop` alongside `bc8_eval`, `bc8_pick`, and `bc_std_status` in [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Restricting empty columns to Kings significantly lowers the winnability relative to Streets and Alleys; freeing buried Aces and Kings early is essential.

---

## 5. References

- `[PySolFC]` — *Penelope's Web* rules (`pysolfc.sourceforge.io/doc/rules/penelopesweb.html`).
- `[WolterSolitaire]` — Politaire *Penelope's Web* listing (`politaire.com/help/penelopesweb`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

---
id: "eclipse"
name: "Eclipse"
aka: []
family: "Klondike"
ancestor: "easthaven"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Eclipse

> **One-line summary:** Same-suit two-deck Gypsy: 13 open columns of 4 building down in same suit with movable runs, any card to empty, and 4 row-deals of 13.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `eclipse` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Eclipse](https://solitaireengine.org/?game=eclipse) |

---

## 1. History & Lineage

- **Lineage:** Thirteen-column same-suit variant of two-deck *Gypsy* (and [Elba](./elba.md)), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 13 open columns of 4 cards each (52 cards face-up).
- **Stock:** Remaining 52 cards face-down (4 row-deals of 13).
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**; same-suit descending runs move together; any card or valid run fills an empty column.
- **Stock:** Clicking Stock deals 1 face-up card onto each of the 13 columns (empty columns allowed). No redeals.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 52 cards; 4 row-deals of 13 |
| `2..9` | Foundations | Build up in suit A→K |
| `10..22` | Tableau | 13 open columns of 4 (`[4×13]`) |

### Callbacks & Shared Helpers
- `ecl_eval`, `ecl_pick`, `ecl_drop`, `ecl_stock`, and `d2_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (52 open tableau cards + 52 hidden Stock cards).
- **Search Profile:** Thirteen open columns with unrestricted empty fills make same-suit run building smooth and fast to solve.

---

## 5. References

- `[PySolFC]` — *Eclipse* rules (`pysolfc.sourceforge.io/doc/rules/eclipse.html`).
- `[WolterSolitaire]` — Politaire *Eclipse* listing (`politaire.com/help/eclipse`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

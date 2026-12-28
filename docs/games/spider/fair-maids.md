---
id: "fair_maids"
name: "Fair Maids"
aka: []
family: "Spider"
ancestor: "will_o_the_wisp"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
---

# Fair Maids

> **One-line summary:** Alternating-color Will o' the Wisp: 7 columns of 4 (top face-up), building down regardless of suit and completing 4 alternating-color K→A runs.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `fair_maids` |
| **Family** | [Spider](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Fair Maids](https://solitaireengine.org/?game=fair_maids) |

---

## 1. History & Lineage

- **Lineage:** Alternating-color, 4-card-column sibling of [Will o' the Wisp](./will-o-the-wisp.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau:** 7 columns of 4 cards each (28 dealt), only top cards face-up.
- **Stock:** Remaining 24 cards face-down (3 deals of 7 + final deal of 3).
- **Foundations:** 4 empty slots for completed 13-card King-to-Ace alternating-color runs.

### Play Mechanics
- **Tableau Building:** Build down by rank **regardless of suit**, but only **alternating-color** descending runs move together as a unit. Any card or valid alternating-color run fills an empty column.
- **Stock:** Clicking Stock deals 1 face-up card onto each of the 7 columns (all columns must be non-empty). No redeals.
- **Foundations:** Completed 13-card King-to-Ace alternating-color runs automatically sweep to Foundations.

### Win & Loss Conditions
- **Victory:** All 4 complete King-to-Ace alternating-color runs swept to Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 24 cards; deals 7 per click (3×7 + 3) |
| `2..5` | Foundations | 4 slots for completed K→A alternating-color runs |
| `6..12` | Tableau | 7 columns of 4 (`[4×7]`), top face-up |

### Callbacks & Shared Helpers
- `fm_eval`, `fm_pick`, `fm_te` alongside `wow_can_drop`, `wow_on_stock`, and `wow_status` in [games/spider.eats](../../../games/spider.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (21 hidden tableau cards + 24 hidden Stock cards).
- **Search Profile:** Alternating-color runs are twice as easy to assemble as same-suit runs, giving Fair Maids a much higher win rate than Will o' the Wisp.

---

## 5. References

- `[PySolFC]` — *Fair Maids* rules (`pysolfc.sourceforge.io/doc/rules/fairmaids.html`).
- `[WolterSolitaire]` — Politaire *Fair Maids* listing (`politaire.com/help/fairmaids`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

---
id: "lucky_thirteen"
name: "Lucky Thirteen"
aka: []
family: "Baker's Dozen"
ancestor: "bakers_dozen"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/bakers_dozen.eats"
---

# Lucky Thirteen

> **One-line summary:** Thirteen 4-card columns with face-down bases, any-suit downward building, single-card moves, and permanently closed empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `lucky_thirteen` |
| **Family** | [Baker's Dozen](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/bakers_dozen.eats](../../../games/bakers_dozen.eats) |
| **Play Online** | [Play Lucky Thirteen](https://solitaireengine.org/?game=lucky_thirteen) |

---

## 1. History & Lineage

- **Lineage:** Closed-base variant of [Baker's Dozen](./bakers-dozen.md) without sunk Kings, documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Tableau:** 13 columns of 4 cards each (all 52 cards dealt). The bottom 3 cards of each column are dealt face-down and the top card face-up.
- **Foundations:** 4 empty piles built up in suit from Ace to King.
- **Stock / Reserve:** None.

### Play Mechanics
- **Tableau Building:** Build down **regardless of suit**; move **one card at a time**.
- **Empty Columns:** Empty columns **cannot** be filled.
- **Reveal:** Exposing a face-down tableau card automatically flips it face-up.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..3` | Foundations | Build up in suit A→K |
| `4..16` | Tableau | 13 columns × 4 cards (3D + 1U) |

### Callbacks & Shared Helpers
- `lucky_thirteen` definition and single-card any-suit callbacks in [games/bakers_dozen.eats](../../../games/bakers_dozen.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (39 hidden base cards across 13 columns).
- **Search Profile:** Uncovering face-down cards and avoiding burying Aces/low cards are the primary tactical priorities because empty spaces cannot be reused.

---

## 5. References

- `[PySolFC]` — *Lucky Thirteen* rules (`pysolfc.sourceforge.io/doc/rules/luckythirteen.html`).
- `[WolterSolitaire]` — Politaire *Lucky Thirteen* listing (`politaire.com/help/luckythirteen`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

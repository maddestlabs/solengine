---
id: "gloucestershire"
name: "Gloucestershire"
aka: []
family: "Flower Garden"
ancestor: "flower_garden"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/flower_garden.eats"
---

# Gloucestershire

> **One-line summary:** Two-deck Flower Garden expansion with an 8-column staircase (3 to 10 open cards), a 52-card Bouquet Reserve, and 4 double-length (26-card) suit Foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `gloucestershire` |
| **Family** | Flower Garden |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Seed Status** | `placeholder` |
| **Eatscript Source** | [games/flower_garden.eats](../../../games/flower_garden.eats) |
| **Play Online** | [Play Gloucestershire](https://solitaireengine.org/?game=gloucestershire) |

---

## 1. History & Lineage

- **Lineage:** Two-deck staircase expansion of [Flower Garden](./flower-garden.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau (Garden Staircase):** 8 open columns dealt `[3, 4, 5, 6, 7, 8, 9, 10]` face-up cards (52 cards).
- **Bouquet Reserve:** Remaining 52 cards dealt face-up into a Reserve pile (top card playable).
- **Foundations:** 4 empty suit piles.

### Play Mechanics
- **Foundations:** Build **up in suit** from Ace to King **twice** (wrapping K→A, 26 cards per suit).
- **Tableau Building:** Build **down in alternating colors** (wrapping A↔K), moving **one card at a time**; any card fills an empty column.
- **Bouquet Reserve:** Top card plays to Foundations or Tableau; no cards may be returned to the Reserve.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 4 double-length Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `2..5` | Double Foundations | 4 piles; A→K twice in suit (26 cards each) |
| `6..13` | Garden Staircase | 8 open columns `[3..10]` (52 cards) |
| `14` | Bouquet Reserve | 52 face-up cards; top card playable |

### Callbacks & Shared Helpers
- `glo_deal`, `glo_eval`, `glo_pick`, `glo_drop`, `glo_te`, and `glo_status` in [games/flower_garden.eats](../../../games/flower_garden.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Fully open (104 visible cards).
- **Search Profile:** Clearing the short left columns to create working empty spaces is essential for mining the deep right-hand staircase columns and the 52-card Bouquet.

---

## 5. References

- `[PySolFC]` — *Gloucestershire* rules (`pysolfc.sourceforge.io/doc/rules/gloucestershire.html`).
- `[WolterSolitaire]` — Politaire *Gloucestershire* listing (`politaire.com/help/gloucestershire`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

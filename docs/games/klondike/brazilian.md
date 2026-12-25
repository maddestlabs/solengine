---
id: "brazilian"
name: "Brazilian"
aka:
  - "Hypotenuse"
  - "Brazilian Patience"
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Brazilian

> **One-line summary:** Two-deck wasteless Klondike (also known as *Hypotenuse*) with a 10-column triangle (10 down to 1), alternating-color building, Kings on spaces, and 10-card row deals from Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `brazilian` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Brazilian](https://solitaireengine.org/?game=brazilian) |

---

## 1. History & Lineage

- **Lineage:** Two-deck wasteless row-deal cousin of [Klondike](./klondike.md) (cataloged as *Hypotenuse* in `[PySolFC]`), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 10 columns dealt in a triangle (`[10..1]` = 55 cards), only top cards face-up.
- **Stock:** Remaining 49 cards face-down.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered alternating-color runs move together; **Kings only** (or King-led runs) fill empty columns.
- **Stock:** Clicking the Stock deals 1 face-up card onto each of the 10 tableau columns (no Waste pile, no redeals).
- **Foundations:** Build up in suit from Ace to King across 8 piles.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 49 cards; deals 10 per click |
| `2..9` | Foundations | 8 piles, build up in suit A→K |
| `10..19` | Tableau | 10–1 triangle (55 cards) |

### Callbacks & Shared Helpers
- `brz_eval`, `brz_pick`, `brz_drop`, `brz_stock`, `brz_te`, and `d2_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (45 hidden tableau cards + 49 Stock cards).
- **Search Profile:** Uncovering hidden cards in the tall left columns before each 10-card row-deal keeps low cards from getting buried.

---

## 5. References

- `[PySolFC]` — *Hypotenuse* rules (`pysolfc.sourceforge.io/doc/rules/hypotenuse.html`).
- `[WolterSolitaire]` — Politaire *Brazilian* listing (`politaire.com/help/brazilian`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

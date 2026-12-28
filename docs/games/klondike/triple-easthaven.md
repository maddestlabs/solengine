---
id: "triple_easthaven"
name: "Triple Easthaven"
aka:
  - "Gypsy (3 Decks)"
family: "Klondike"
ancestor: "easthaven"
decks: 3
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Triple Easthaven

> **One-line summary:** Three-deck Easthaven / Gypsy across 12 columns of 3 cards with 10 row-deals of 12 from the Stock and unrestricted empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `triple_easthaven` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 3 (156 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Triple Easthaven](https://solitaireengine.org/?game=triple_easthaven) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Three-deck expansion of [Easthaven](./easthaven.md) and [Double Easthaven](./double-easthaven.md) (cataloged as *Gypsy (3 Decks)* in `[PySolFC]`), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 3 standard 52-card decks (156 cards).
- **Tableau:** 12 columns of 3 cards each (36 cards dealt: 2 face-down + 1 face-up per column).
- **Stock:** Remaining 120 cards face-down (10 full row-deals of 12).
- **Foundations:** 12 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered alternating-color runs move together; **any** card or valid sequence fills an empty column.
- **Stock:** Clicking the Stock deals 1 face-up card onto each of the 12 tableau columns (even if some columns are empty); no redeals.
- **Foundations:** Build up in suit from Ace to King across 12 piles.

### Win & Loss Conditions
- **Victory:** All 156 cards built onto the 12 Foundations (A→K in suit).
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 120 cards; deals 12 per click |
| `1` | Waste | Unused (row-deal stock) |
| `2..13` | Foundations | 12 piles, build up in suit A→K |
| `14..25` | Tableau | 12 columns × 3 cards (2D + 1U) |

### Callbacks & Shared Helpers
- `triple_easthaven` definition and 12-column row-deal helpers in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (24 hidden tableau cards + 120 Stock cards).
- **Search Profile:** Consolidating runs and clearing columns before each 12-card row-deal prevents buried Aces and low cards across the 10 stock waves.

---

## 5. References

- `[PySolFC]` — *Gypsy (3 Decks)* rules (`pysolfc.sourceforge.io/doc/rules/gypsy3decks.html`).
- `[WolterSolitaire]` — Politaire *Triple Easthaven* listing (`politaire.com/help/tripleeasthaven`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

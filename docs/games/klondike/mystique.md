---
id: "mystique"
name: "Mystique"
aka: []
family: "Klondike"
ancestor: "minerva"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Mystique

> **One-line summary:** Minerva variant with a 9-card face-up Reserve, no redeals, and any card or sequence allowed to fill empty tableau columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `mystique` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Mystique](https://solitaireengine.org/?game=mystique) |

---

## 1. History & Lineage

- **Lineage:** Balanced sibling of [Minerva](./minerva.md) and [Munger](./munger.md), pairing a 9-card face-up reserve and single-pass Draw-1 Stock with unrestricted empty tableau columns, documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau:** 7 columns of 4 cards each (28 dealt), alternating **face-down, face-up, face-down, face-up**.
- **Reserve:** 9 face-up cards in a single Reserve pile (top card playable to Foundations or Tableau).
- **Stock:** Remaining 15 cards face-down.
- **Foundations:** 4 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered runs move together; **any** card or valid sequence fills an empty column.
- **Stock & Waste:** Draw 1 card at a time to Waste; no redeals.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 15 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..5` | Foundations | Build up in suit A→K |
| `6..12` | Tableau | 7×4 D-U-D-U columns |
| `13` | Reserve | 9 face-up cards; top card playable |

### Callbacks & Shared Helpers
- `mys_deal`, `mys_drop` alongside `minv_eval`, `minv_pick`, `wh_stock`, `minv_te`, `klondike_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (14 interleaved hidden tableau cards + 15 hidden Stock cards).
- **Search Profile:** Allowing any card into empty spaces gives Mystique higher solvability than Munger despite having 0 redeals.

---

## 5. References

- `[PySolFC]` — *Mystique* rules (`pysolfc.sourceforge.io/doc/rules/mystique.html`).
- `[WolterSolitaire]` — Politaire *Mystique* listing (`politaire.com/help/mystique`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

---
id: "munger"
name: "Munger"
aka: []
family: "Klondike"
ancestor: "minerva"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Munger

> **One-line summary:** Tighter Minerva: 7 alternating D-U-D-U four-card columns, a 7-card face-up Reserve, Kings only to empty, and single-pass Draw-1 Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `munger` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Munger](https://solitaireengine.org/?game=munger) |

---

## 1. History & Lineage

- **Lineage:** Stricter single-pass variant of [Minerva](./minerva.md), trimming the face-up Reserve from 11 cards to 7 and removing the redeal, documented in `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau:** 7 columns of 4 cards each (28 dealt), alternating **face-down, face-up, face-down, face-up**.
- **Reserve:** 7 face-up cards in a single Reserve pile (top card playable to Foundations or Tableau).
- **Stock:** Remaining 17 cards face-down.
- **Foundations:** 4 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered runs move together; Kings only fill empty columns.
- **Stock & Waste:** Draw 1 card at a time to Waste; **no redeals**.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 17 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..5` | Foundations | Build up in suit A→K |
| `6..12` | Tableau | 7 columns of 4 (D-U-D-U) |
| `13` | Reserve | 7 face-up cards; top card playable |

### Callbacks & Shared Helpers
- `mung_deal` alongside `minv_eval`, `minv_pick`, `minv_drop`, `wh_stock`, `minv_te`, `klondike_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (14 interleaved hidden tableau cards + 17 hidden Stock cards).
- **Search Profile:** Removing Minerva's redeal makes careful Waste management and Reserve draining decisive.

---

## 5. References

- `[PySolFC]` — *Munger* rules (`pysolfc.sourceforge.io/doc/rules/munger.html`).
- `[WolterSolitaire]` — Politaire *Munger* listing (`politaire.com/help/munger`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

---
id: "irmgard"
name: "Irmgard"
aka: []
family: "Klondike"
ancestor: "easthaven"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Irmgard

> **One-line summary:** Two-deck 9-column Gypsy dealt in a symmetric diamond (`1-2-3-4-5-4-3-2-1`), Kings only to empty spaces, and 79-card row-deal Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `irmgard` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Irmgard](https://solitaireengine.org/?game=irmgard) |

---

## 1. History & Lineage

- **Lineage:** Nine-column diamond-dealt variant of two-deck *Gypsy* (and [Elba](./elba.md)), documented in `[PySolFC]` and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 9 columns dealt in a symmetric diamond (`[1, 2, 3, 4, 5, 4, 3, 2, 1]` = 25 cards), only top cards face-up.
- **Stock:** Remaining 79 cards face-down (8 row-deals of 9 plus a final deal of 7).
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered runs move together; only a **King** (or run headed by a King) may fill an empty column.
- **Stock:** Clicking Stock deals 1 face-up card onto each of the 9 columns (empty columns allowed). No redeals.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 79 cards; deals 9 per click (8×9 + 7) |
| `2..9` | Foundations | Build up in suit A→K |
| `10..18` | Tableau | 9-column diamond (`[1,2,3,4,5,4,3,2,1]`) |

### Callbacks & Shared Helpers
- `d9_eval`, `d9_pick`, `d9_drop_king`, `irm_stock`, `d9_te`, and `d2_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (16 hidden tableau cards + 79 hidden Stock cards).
- **Search Profile:** Shallow initial diamond lets players uncover all hidden cards quickly before dealing from Stock.

---

## 5. References

- `[PySolFC]` — *Irmgard* rules (`pysolfc.sourceforge.io/doc/rules/irmgard.html`).
- `[WolterSolitaire]` — Politaire *Irmgard* listing (`politaire.com/help/irmgard`).

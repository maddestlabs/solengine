---
id: "elba"
name: "Elba"
aka: []
family: "Klondike"
ancestor: "easthaven"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Elba

> **One-line summary:** Two-deck Gypsy across 10 columns of 5 cards with Kings only to empty spaces and row-dealt Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `elba` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Elba](https://solitaireengine.org/?game=elba) |

---

## 1. History & Lineage

- **Lineage:** Expanded 10-column variant of two-deck *Gypsy* (and [Easthaven](./easthaven.md)) that restricts empty spaces to Kings only, documented in `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 10 columns of 5 cards each (50 dealt), only top cards face-up.
- **Stock:** Remaining 54 cards face-down.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered runs move together; only a **King** (or run headed by a King) may fill an empty column.
- **Stock:** Clicking Stock deals 1 face-up card onto each of the 10 tableau columns (5 deals of 10 plus a final deal of 4; empty columns allowed). No redeals.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 54 cards; deals 10 per click (5×10 + 4) |
| `2..9` | Foundations | 8 piles, build up in suit A→K |
| `10..19` | Tableau | 10 columns of 5 (`[5×10]`), top face-up |

### Callbacks & Shared Helpers
- `elba_stock` alongside `d10_eval`, `d10_can_pick`, `d10_can_drop`, `d10_on_turn_end`, `d2_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (40 hidden tableau cards + 54 hidden Stock cards).
- **Search Profile:** Row-dealing across 10 columns with ordered runs keeps the game lively while Kings-only empty columns add crisp tactical discipline.

---

## 5. References

- `[PySolFC]` — *Elba* rules (`pysolfc.sourceforge.io/doc/rules/elba.html`).
- `[WolterSolitaire]` — Politaire *Elba* listing (`politaire.com/help/elba`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

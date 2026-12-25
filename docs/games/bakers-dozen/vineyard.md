---
id: "vineyard"
name: "Vineyard"
aka: []
family: "Baker's Dozen"
ancestor: "bakers_dozen"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/bakers_dozen.eats"
---

# Vineyard

> **One-line summary:** Peter Voke's open 10-column Baker's Dozen variant (two 6s, eight 5s) building down in alternating colors with any card filling empty spaces.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `vineyard` |
| **Family** | [Baker's Dozen](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/bakers_dozen.eats](../../../games/bakers_dozen.eats) |
| **Play Online** | [Play Vineyard](https://solitaireengine.org/?game=vineyard) |

---

## 1. History & Lineage

- **Inventor:** Created by Peter Voke via *Pretty Good Solitaire*'s Solitaire Wizard `[GoodsolPGS]`, and adopted by `[PySolFC]` and `[WolterSolitaire]`.
- **Lineage:** Open 10-column descendant of [Baker's Dozen](./bakers-dozen.md) and [Good Measure](./good-measure.md).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all 52 cards dealt **face-up**.
- **Tableau:** 10 columns — the first 2 columns receive 6 cards each, and the remaining 8 columns receive 5 cards each (`[6, 6, 5, 5, 5, 5, 5, 5, 5, 5]`).
- **Foundations:** 4 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**, moving one card at a time. Any single card may fill an empty column.
- **Foundations:** Move Aces to Foundations and build up in suit to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `2..5` | Foundations | Build up in suit A→K |
| `6..15` | Tableau | 10 open columns (`[6, 6, 5×8]`) |

### Callbacks & Shared Helpers
- `vin_eval`, `vin_pick`, `vin_drop`, and `gm_status` in [games/bakers_dozen.eats](../../../games/bakers_dozen.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Tight single-card alternating-color puzzle with 10 columns; clearing an early empty column is the primary key to unburying Aces and low cards.

---

## 5. References

- `[PySolFC]` — *Vineyard* rules (`pysolfc.sourceforge.io/doc/rules/vineyard.html`).
- `[WolterSolitaire]` — Politaire *Vineyard* listing (`politaire.com/help/vineyard`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

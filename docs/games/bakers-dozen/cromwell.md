---
id: "cromwell"
name: "Cromwell"
aka: []
family: "Baker's Dozen"
ancestor: "bakers_dozen"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/bakers_dozen.eats"
---

# Cromwell

> **One-line summary:** Two-deck open puzzle by Charles Jewell with 26 columns of 4 cards building down in suit (movable same-suit runs) and permanently closed empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `cromwell` |
| **Family** | [Baker's Dozen](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/bakers_dozen.eats](../../../games/bakers_dozen.eats) |
| **Play Online** | [Play Cromwell](https://solitaireengine.org/?game=cromwell) |

---

## 1. History & Lineage

- **Inventor:** Charles Jewell `[GoodsolPGS]`.
- **Lineage:** Two-deck same-suit expansion of [Baker's Dozen](./bakers-dozen.md) (doubling the 13×4 grid to 26×4), documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 26 open columns of 4 face-up cards each (all 104 cards dealt).
- **Foundations:** 8 empty piles built up in suit from Ace to King.
- **Stock / Reserve:** None.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**; **ordered same-suit runs** may be moved together as a unit.
- **Empty Columns:** Empty columns **cannot** be filled.
- **Foundations:** Build up in suit from Ace to King across 8 piles.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal same-suit moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `2..9` | Foundations | 8 piles, build up in suit A→K |
| `10..35` | Tableau | 26 open columns × 4 cards |

### Callbacks & Shared Helpers
- `crmw_eval`, `crmw_pick`, `crmw_drop`, and `crmw_status` in [games/bakers_dozen.eats](../../../games/bakers_dozen.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Fully open (104 visible cards).
- **Search Profile:** Strict same-suit building with no empty-column reuse keeps branching factor low, making full-lookahead planning decisive.

---

## 5. References

- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
- `[PySolFC]` — *Cromwell* rules (`pysolfc.sourceforge.io/doc/rules/cromwell.html`).
- `[WolterSolitaire]` — Politaire *Cromwell* listing (`politaire.com/help/cromwell`).

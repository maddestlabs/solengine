---
id: "waterloo"
name: "Waterloo"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
---

# Waterloo

> **One-line summary:** Spider-style Forty Thieves: 6 open columns starting with 1 card each, building down regardless of suit with movable same-suit runs.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `waterloo` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `placeholder` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Waterloo](https://solitaireengine.org/?game=waterloo) |

---

## 1. History & Lineage

- **Lineage:** Compact 6-column Spider-hybrid descendant of [Forty Thieves](./forty-thieves.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 6 open columns, each starting with **1 face-up card** (`[1, 1, 1, 1, 1, 1]`).
- **Stock:** Remaining 98 cards face-down.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down by rank **regardless of suit**, but only **same-suit** descending sequences may be moved together as a unit (Spider-style group movement). Any single card or valid same-suit run may fill an empty column.
- **Stock & Waste:** Draw 1 card at a time to Waste; no redeals.
- **Foundations:** Build up in suit from Ace to King (single cards).

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 98 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | 8 piles, build up in suit A→K |
| `10..15` | Tableau | 6 open columns (start with 1 card each) |

### Callbacks & Shared Helpers
- `wat_eval`, `wat_pick`, `wat_drop`, `ft_on_stock`, and `ft_status` in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (98-card hidden Stock).
- **Search Profile:** Starting with 6 clean single-card columns and any-suit building gives strong early flexibility; keeping same-suit runs clean prevents the 6 columns from clogging before the Waste is drained.

---

## 5. References

- `[PySolFC]` — *Waterloo* rules (`pysolfc.sourceforge.io/doc/rules/waterloo.html`).
- `[WolterSolitaire]` — Politaire *Waterloo* listing (`politaire.com/help/waterloo`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

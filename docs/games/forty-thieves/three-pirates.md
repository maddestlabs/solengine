---
id: "three_pirates"
name: "Three Pirates"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
---

# Three Pirates

> **One-line summary:** Three-waste Forty Thieves dealing 1 card from the 64-card Stock onto each of 3 separate Waste piles per click (0 redeals), with all 3 Waste tops playable.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `three_pirates` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Three Pirates](https://solitaireengine.org/?game=three_pirates) |

---

## 1. History & Lineage

- **Lineage:** Three-waste cousin of [Forty Thieves](./forty-thieves.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 10 open columns of 4 face-up cards each (40 cards).
- **Stock & Waste:** Remaining 64 cards in Stock; 3 initially empty Waste piles.
- **Foundations:** 8 empty suit piles (A→K).

### Play Mechanics
- **Tableau Building:** Build down in **same suit**, moving **one card at a time**; any card fills an empty column.
- **Stock & 3 Waste Piles:** Clicking the Stock deals 1 face-up card onto each of the 3 Waste piles (0 redeals); top cards of all 3 Waste piles are playable.
- **Foundations:** Build up in suit from Ace to King across 8 piles.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations.
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 64 cards; deals 1 to each of 3 Waste piles |
| `2..9` | Foundations | 8 piles, build up in suit A→K |
| `10..19` | Tableau | 10 open columns × 4 cards |
| `20..22` | 3 Waste Piles | Top cards playable |

### Callbacks & Shared Helpers
- `tp3_eval`, `tp3_pick`, `tp3_drop`, `tp3_stock`, and `ft_status` in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (40 open tableau cards + 64 Stock cards).
- **Search Profile:** Three simultaneous Waste tops reduce burying compared to standard Forty Thieves.

---

## 5. References

- `[PySolFC]` — *Three Pirates* rules (`pysolfc.sourceforge.io/doc/rules/threepirates.html`).
- `[WolterSolitaire]` — Politaire *Three Pirates* listing (`politaire.com/help/threepirates`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

---
id: "dover"
name: "Dover"
aka: []
family: "Fan"
ancestor: "bristol"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
---

# Dover

> **One-line summary:** Two-deck Bristol cousin with 8 dynamic-base wrapping suit Foundations, 8 alternating-color tableau piles (spaces filled from Waste only), and 3 Waste piles dealt 3 at a time.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `dover` |
| **Family** | [Fan](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `placeholder` |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Dover](https://solitaireengine.org/?game=dover) |

---

## 1. History & Lineage

- **Lineage:** Two-deck alternating-color cousin of [Bristol](./bristol.md) with dynamic wrapping suit foundations, documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 8 columns of 1 face-up card each.
- **Waste:** 3 initially empty Waste piles.
- **Stock:** Remaining 96 cards face-down.
- **Foundations:** 8 empty piles.

### Play Mechanics
- **Foundations:** The first card played to any empty Foundation establishes the **base rank** for all 8 Foundations. Foundations build **up in suit** wrapping King to Ace (13 cards each).
- **Tableau Building:** Build down in **alternating colors**, moving **one card at a time**. Empty tableau spaces may be filled **only from the 3 Waste piles**.
- **Stock & Waste:** Clicking the Stock deals 1 face-up card onto each of the 3 Waste piles (no redeals). Top cards of all 3 Waste piles are playable.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations.
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 96 cards; deals 1 to each of 3 Waste piles |
| `2..9` | Foundations | 8 piles; dynamic base rank, up in suit wrap K→A |
| `10..17` | Tableau | 8 piles (1 each); down alt-color single; Waste-only empty |
| `18..20` | 3 Waste Piles | Top cards playable |

### Callbacks & Shared Helpers
- `dov_deal`, `dov_eval`, `dov_pick`, `dov_drop`, `dov_stock`, `dov_te`, and `dov_status` in [games/fan.eats](../../../games/fan.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (96 Stock cards).
- **Search Profile:** Choosing a favorable first foundation base rank and balancing the 3 Waste piles are key to avoiding deadlocks.

---

## 5. References

- `[PySolFC]` — *Dover* rules (`pysolfc.sourceforge.io/doc/rules/dover.html`).
- `[WolterSolitaire]` — Politaire *Dover* listing (`politaire.com/help/dover`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

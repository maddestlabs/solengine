---
id: "big_bertha"
name: "Big Bertha"
aka: []
family: "Klondike"
ancestor: "king_albert"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Big Bertha

> **One-line summary:** Two-deck open King Albert cousin with 15 columns of 6, a 14-card open Reserve, 8 Ace-to-Queen suit Foundations, and a dedicated 9th Foundation for all 8 Kings.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `big_bertha` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Big Bertha](https://solitaireengine.org/?game=big_bertha) |

---

## 1. History & Lineage

- **Lineage:** Two-deck open expansion of [King Albert](./king-albert.md) with a separate King foundation pile, documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 15 open columns of 6 face-up cards each (90 cards).
- **Reserve:** Remaining 14 cards dealt face-up into an open 14-card Reserve (all individually playable).
- **Foundations:** 8 main suit piles (Ace to Queen, 12 cards each) plus 1 dedicated **King Foundation** holding all 8 Kings.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered alternating-color runs move together; **any** card or valid run fills an empty column.
- **Reserve:** Every card in the 14-card open Reserve is playable to Foundations or Tableau; empty Reserve slots cannot be refilled.
- **Foundations:** Main foundations build up in suit from **Ace to Queen**; all 8 **Kings** play directly onto the 9th King Foundation.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 9 Foundations (96 on A→Q suit piles + 8 Kings on the King pile).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..13` | Open Reserve | 14 single-card open reserve slots (no drops back) |
| `14..21` | Main Foundations | 8 piles, build up in suit A→Q |
| `22` | King Foundation | Holds all 8 Kings |
| `23..37` | Tableau | 15 open columns × 6 cards |

### Callbacks & Shared Helpers
- `bbr_eval`, `bbr_pick`, `bbr_drop`, and `bbr_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Fully open (104 visible cards).
- **Search Profile:** Very high natural win rate (~98%) because 15 columns + 14 open Reserve cards + immediate King removal create abundant mobility.

---

## 5. References

- `[PySolFC]` — *Big Bertha* rules (`pysolfc.sourceforge.io/doc/rules/bigbertha.html`).
- `[WolterSolitaire]` — Politaire *Big Bertha* listing (`politaire.com/help/bigbertha`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

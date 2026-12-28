---
id: "triple_interchange"
name: "Triple Interchange"
aka: []
family: "Forty Thieves"
ancestor: "interchange"
decks: 3
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
---

# Triple Interchange

> **One-line summary:** Three-deck Interchange with 9 checkerboard columns of 9 cards (alternating face-up/face-down), same-suit movable runs, any card to empty, and Draw-1 Stock with unlimited redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `triple_interchange` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 3 (156 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Triple Interchange](https://solitaireengine.org/?game=triple_interchange) |

---

## 1. History & Lineage

- **Lineage:** Three-deck scaling of [Interchange](./interchange.md) and [Unlimited](./unlimited.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 3 standard 52-card decks (156 cards).
- **Tableau:** 9 columns of 9 cards each (81 cards), dealt alternating face-up and face-down (`U-D-U-D-U-D-U-D-U`).
- **Stock:** Remaining 75 cards face-down.
- **Foundations:** 12 empty suit piles (A→K).

### Play Mechanics
- **Tableau Building:** Build down in **same suit**; **ordered same-suit runs** move together; **any** card or valid run fills an empty column.
- **Stock & Waste:** Draw 1 card at a time to Waste with **unlimited redeals**.
- **Foundations:** Build up in suit from Ace to King across 12 piles.

### Win & Loss Conditions
- **Victory:** All 156 cards built onto the 12 Foundations.
- **Loss / Deadlock:** No productive moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Stock & Waste | 75 cards; Draw 1, unlimited redeals |
| `2..13` | Foundations | 12 piles, build up in suit A→K |
| `14..22` | Tableau | 9×9 checkerboard columns |

### Callbacks & Shared Helpers
- `tint_deal`, `tint_eval`, `tint_pick`, `tint_drop`, `tint_stock`, `tint_te`, and `tint_status` in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (36 hidden checkerboard cards + 75 Stock cards).
- **Search Profile:** Unrestricted empty columns and unlimited redeals make *Triple Interchange* much more playable than 2-deck single-pass *Interchange*.

---

## 5. References

- `[PySolFC]` — *Triple Interchange* rules (`pysolfc.sourceforge.io/doc/rules/tripleinterchange.html`).
- `[WolterSolitaire]` — Politaire *Triple Interchange* listing (`politaire.com/help/tripleinterchange`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

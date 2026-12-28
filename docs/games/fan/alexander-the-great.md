---
id: "alexander_the_great"
name: "Alexander the Great"
aka: []
family: "Fan"
ancestor: "the_fan"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
---

# Alexander the Great

> **One-line summary:** Open 12-fan patience with pre-placed Aces and bidirectional up-or-down same-suit building (Kings only to empty fans).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `alexander_the_great` |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Alexander the Great](https://solitaireengine.org/?game=alexander_the_great) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Classic open 12-fan patience closely related to *Clover Leaf* (16 fans of 3), documented in `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all cards dealt **face-up**.
- **Foundations:** All 4 Aces are removed and pre-placed on the 4 Foundations.
- **Tableau:** Remaining 48 cards are dealt face-up into **12 fans of 4 cards each**.

### Play Mechanics
- **Tableau Building:** Build **up or down in same suit**, one card at a time (`6♠` onto `7♠` or `5♠`). Only a **King** may fill an empty fan.
- **Foundations:** Build up in suit from the pre-placed Aces to Kings.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `2..5` | Foundations | 4 Aces pre-placed; build up in suit to King |
| `6..17` | Tableau Fans | 12 open fans of 4 cards |

### Callbacks & Shared Helpers
- `atg_deal`, `atg_eval`, `atg_pick`, `atg_drop`, and `cruel_status` in [games/fan.eats](../../../games/fan.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Bidirectional same-suit building provides rich tactical flexibility across the 12 fans, making most deals solvable with careful sequencing.

---

## 5. References

- `[PySolFC]` — *Alexander the Great* rules (`pysolfc.sourceforge.io/doc/rules/alexanderthegreat.html`).
- `[WolterSolitaire]` — Politaire *Alexander the Great* listing (`politaire.com/help/alexanderthegreat`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

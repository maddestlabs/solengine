---
id: "lucky_piles"
name: "Lucky Piles"
aka: []
family: "Fan"
ancestor: "alexander_the_great"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
---

# Lucky Piles

> **One-line summary:** Alexander the Great with Aces shuffled into 13 four-card fans: build up or down in same suit, Kings only to empty fans.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `lucky_piles` |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Lucky Piles](https://solitaireengine.org/?game=lucky_piles) |

---

## 1. History & Lineage

- **Lineage:** Thirteen-fan counterpart of [Alexander the Great](./alexander-the-great.md) leaving all four Aces shuffled in the fans, documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all 52 cards dealt **face-up**.
- **Tableau:** 13 open fans of 4 cards each (`13 × 4 = 52`).
- **Foundations:** 4 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build **up or down in same suit**, moving one card at a time. Only a **King** may fill an empty fan.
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
| `6..18` | Tableau Fans | 13 open fans of 4 |

### Callbacks & Shared Helpers
- `lp_eval`, `lp_drop` alongside `rf_pick` and `cruel_status` in [games/fan.eats](../../../games/fan.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Bidirectional same-suit building across 13 open fans provides brisk, pure-skill tactics.

---

## 5. References

- `[PySolFC]` — *Lucky Piles* rules (`pysolfc.sourceforge.io/doc/rules/luckypiles.html`).
- `[WolterSolitaire]` — Politaire *Lucky Piles* listing (`politaire.com/help/luckypiles`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

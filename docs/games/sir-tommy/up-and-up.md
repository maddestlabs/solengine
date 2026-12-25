---
id: "up_and_up"
name: "Up and Up"
aka: []
family: "Sir Tommy"
ancestor: "trusty_twelve"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
---

# Up and Up

> **One-line summary:** Ascending wrapping Trusty Twelve cousin with 10 single-card piles building UP regardless of suit (wrapping K→A) and auto-refilling from the 42-card Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `up_and_up` |
| **Family** | Sir Tommy |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Up and Up](https://solitaireengine.org/?game=up_and_up) |

---

## 1. History & Lineage

- **Lineage:** Ascending 10-pile wrapping cousin of [Trusty Twelve](./trusty-twelve.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Tableau:** 10 piles (5×2 grid), each dealt 1 face-up card.
- **Stock:** Remaining 42 cards face-down.
- **Foundations:** None.

### Play Mechanics
- **Tableau Building:** Build **up regardless of suit** (**wrapping King to Ace**), moving **one top card at a time**.
- **Auto-Refill:** Emptied piles automatically refill with 1 card from the Stock.

### Win & Loss Conditions
- **Victory:** The 42-card Stock is completely emptied into the tableau.
- **Loss / Deadlock:** No legal ascending wrapping single-card moves remain while Stock still holds cards.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..9` | Tableau | 10 piles; build UP wrapping K→A (any suit, single card) |
| `10` | Stock | 42 cards; auto-refills emptied piles |

### Callbacks & Shared Helpers
- `uau_eval`, `uau_pick`, `uau_drop`, `uau_te`, `uau_stock`, and `uau_status` in [games/sir_tommy.eats](../../../games/sir_tommy.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (10 visible piles + 42 Stock cards).
- **Search Profile:** Tighter than *Trusty Twelve* (10 piles instead of 12), offset by K→A wrapping.

---

## 5. References

- `[PySolFC]` — *Up and Up* rules (`pysolfc.sourceforge.io/doc/rules/upandup.html`).
- `[WolterSolitaire]` — Politaire *Up and Up* listing (`politaire.com/help/upandup`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

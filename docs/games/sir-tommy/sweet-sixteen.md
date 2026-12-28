---
id: "sweet_sixteen"
name: "Sweet Sixteen"
aka: []
family: "Sir Tommy"
ancestor: "trusty_twelve"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
---

# Sweet Sixteen

> **One-line summary:** Fast foundationless Trusty Twelve cousin with 16 single-card tableau piles building down in alternating colors and auto-refilling from the Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `sweet_sixteen` |
| **Family** | Sir Tommy |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Sweet Sixteen](https://solitaireengine.org/?game=sweet_sixteen) |

---

## 1. History & Lineage

- **Lineage:** Sixteen-pile, alternating-color cousin of [Trusty Twelve](./trusty-twelve.md), documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Tableau:** 16 tableau piles arranged in an 8×2 grid, each starting with 1 face-up card.
- **Stock:** Remaining 36 cards face-down.
- **Foundations:** None.

### Play Mechanics
- **Tableau Building:** Build **down in alternating colors**, moving **one top card at a time**.
- **Auto-Refill:** Whenever a tableau pile becomes empty, it is **automatically refilled** with 1 face-up card from the Stock.
- **No Foundations:** All play occurs on the 16 tableau piles.

### Win & Loss Conditions
- **Victory:** The 36-card Stock is completely emptied into the tableau.
- **Loss / Deadlock:** No legal single-card alternating-color moves remain while cards are still left in the Stock.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..15` | Tableau | 16 piles (8×2 grid); build down alt-color (single card) |
| `16` | Stock | 36 cards; auto-refills emptied tableau piles |

### Callbacks & Shared Helpers
- `s16_eval`, `s16_pick`, `s16_drop`, `s16_te`, `s16_stock`, and `s16_status` in [games/sir_tommy.eats](../../../games/sir_tommy.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (16 visible piles + 36 hidden Stock cards).
- **Search Profile:** Short, crisp search space; preferring moves that empty single-card piles immediately draws fresh Stock cards.

---

## 5. References

- `[GoodsolPGS]` — *Sweet Sixteen* rules (`goodsol.com/games/sweetsixteen.html`).
- `[PySolFC]` — *Sweet Sixteen* rules (`pysolfc.sourceforge.io/doc/rules/sweetsixteen.html`).
- `[WolterSolitaire]` — Politaire *Sweet Sixteen* listing (`politaire.com/help/sweetsixteen`).

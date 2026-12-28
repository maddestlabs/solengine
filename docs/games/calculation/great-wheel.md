---
id: "great_wheel"
name: "Great Wheel"
aka: []
family: "Calculation"
ancestor: "calculation"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/calculation.eats"
video: null
---

# Great Wheel

> **One-line summary:** Two-deck odd/even by-twos patience (Kings excluded, 96 cards) with 8 Odd (3-5-7-9-J) and 8 Even (2-4-6-8-10-Q) suit foundations, Ace castoff, and 8 four-card tableau stacks.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `great_wheel` |
| **Family** | Calculation |
| **Decks** | 2 stripped (96 cards: Kings excluded) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; ultra-low natural win rate — see `seed_notes`)* |
| **Eatscript Source** | [games/calculation.eats](../../../games/calculation.eats) |
| **Play Online** | [Play Great Wheel](https://solitaireengine.org/?game=great_wheel) |

---

## 1. History & Lineage

*Great Wheel* removes all eight Kings and divides the remaining cards into odd (`3-5-7-9-J`) and even (`2-4-6-8-10-Q`) suit-building foundations alongside an eight-Ace castoff pile `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 decks with Kings excluded (`exclude_ranks: [13]`, 96 cards).
- <ZoneRef zones="2-9">Odd Foundations (Z2–Z9)</ZoneRef>: 8 wheel piles; build up in suit by +2 (`3-5-7-9-J`).
- <ZoneRef zones="10-17">Even Foundations (Z10–Z17)</ZoneRef>: 8 wheel piles; build up in suit by +2 (`2-4-6-8-10-Q`).
- <ZoneRef zones="18-25">Tableau (Z18–Z25)</ZoneRef>: 8 stacks of 4 open cards (32 cards); emptied stacks immediately refill with up to 4 cards from Waste (then Stock). Once Stock is empty, stacks may build down in suit (single cards), and any card fills empty stacks once Waste is also empty.
- <ZoneRef z="26">Ace Castoff Hub (Z26)</ZoneRef>: Collects all 8 Aces in the center of the wheel.
- <ZoneRef zones="0,1">Stock & Waste (Z0, Z1)</ZoneRef>: Remaining 64 cards in Stock; Draw 1 to Waste, 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/calculation.eats](../../../games/calculation.eats): `gw_eval`, `gw_pick`, `gw_drop`, `gw_stock`, `gw_te`, `gw_status`.

---

## 4. Solver Considerations

- **Seed Status:** `placeholder` — Zero-heap native solver ran 10,000 seeds (4.84s) with 0 wins; 0-redeal single-pass Stock with no tableau building until Stock empties leaves buried Waste cards with <0.01% natural win rate.

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

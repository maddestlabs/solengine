---
id: "clock_patience"
name: "Clock Patience"
aka: ["Clock Solitaire", "Sundial", "Travellers"]
family: "Clock"
ancestor: null
decks: 1
info_type: "hidden"
mechanic: "sequence"
status: "implemented"
eatscript: "../../../games/clock.eats"
video: null
---

# Clock Patience

> **One-line summary:** Classic zero-skill radial patience where cards are tucked beneath their matching clock-hour piles (`1` in `13` win rate).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `clock_patience` |
| **Family** | [Clock](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Hidden |
| **Status** | `implemented` |
| **Eatscript Source** | [games/clock.eats](../../../games/clock.eats) |
| **Play Online** | [Play Clock Patience](https://solitaireengine.org/?game=clock_patience) |

## 1. Formal Rules

<GameLayoutDiagram />
Also known as *Clock Solitaire*, *Sundial*, and *Travellers*, **Clock Patience** deals 12 face-down piles of 4 cards in a circle (A=1 through Q=12) plus a central pile of 4 cards for Kings `[Parlett1979]`, `[MoreheadMottSmith1949]`. Flip the top card of the center pile, tuck it face-up beneath the pile matching its rank, and turn up the top face-down card of that pile. Repeat until either all 52 cards are face-up (victory) or the fourth King is uncovered while face-down cards remain (loss).

## 2. Zone Map & Implementation

- **Zones `0..11`:** 12 hour piles (`0` = 12 o'clock / Q, `1` = 1 o'clock / A, ..., `11` = J).
- **Zone `12`:** Center King pile.
- **Zone `13`:** Hidden scratch/stock pile (empty after deal; avoids self-move aliasing).
- Clicking or dragging the active face-up card tucks it underneath its destination pile.

## 3. Solver Considerations

- **Seed Status:** `not_applicable` (`supports_solver: false` — zero player decisions; exact mathematical win probability is $1/13 \approx 7.69\%$).

## 4. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[MoreheadMottSmith1949]` — See [REFERENCES.md](../REFERENCES.md).

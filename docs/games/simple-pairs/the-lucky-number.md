---
id: "the_lucky_number"
name: "The Lucky Number"
aka: []
family: "Simple Pairs"
ancestor: "elevens"
decks: 2
info_type: "half_open"
mechanic: "pairing"
status: "implemented"
eatscript: "../../../games/simple_pairs.eats"
video: null
---

# The Lucky Number

> **One-line summary:** Two-deck Elevens pairing patience with 12 piles of 4 open cards, sum-to-11 pairing, and 3 Royal staging cells for discarding J–Q–K triples.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `the_lucky_number` |
| **Family** | [Simple Pairs](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/simple_pairs.eats](../../../games/simple_pairs.eats) |
| **Play Online** | [Play The Lucky Number](https://solitaireengine.org/?game=the_lucky_number) |

---

## 1. History & Lineage

*The Lucky Number* scales *Elevens* to two decks with twelve 4-card tableau piles, Waste pairing, and three dedicated J–Q–K staging cells `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Tableau (`1..12`):** 12 piles × 4 face-up cards each (48 cards); empty piles auto-refill from Waste/Stock when no incomplete J–Q–K set is staged.
- **J / Q / K Staging Cells (`13..15`):** Place 1 Jack, 1 Queen, and 1 King to discard all three together to Discard (`0`); Stock draw and auto-refill pause while an incomplete royal triple is staged.
- **Waste (`16`) & Stock (`17`):** Remaining 56 cards in Stock; Draw 1 to Waste, 0 redeals.
- **Victory:** All 104 cards discarded to Zone `0`.

---

## 3. Eatscript Implementation Mapping

Defined in [games/simple_pairs.eats](../../../games/simple_pairs.eats): `lkn_eval`, `lkn_pick`, `lkn_drop`, `lkn_can_target`, `lkn_on_target`, `lkn_stock`, `lkn_te`, `lkn_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

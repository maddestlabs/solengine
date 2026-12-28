---
id: "idle_aces"
name: "Idle Aces"
aka: []
family: "Sir Tommy"
ancestor: "sir_tommy"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Idle Aces

> **One-line summary:** Two-deck Stock-to-Foundation puzzle — 4 Kings build down in suit to Ace, 4 Twos build up in suit to King, and the 4 remaining Aces park in Idle Ace slots across 3 passes.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `idle_aces` |
| **Family** | Sir Tommy |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; ultra-low natural win rate — see `seed_notes`)* |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Idle Aces](https://solitaireengine.org/?game=idle_aces) |

---

## 1. History & Lineage

*Idle Aces* is a brisk two-deck foundation-choice patience where the four spare Aces sit "idle" in dedicated foundation slots while opposing King-down and Two-up suit piles race to clear the Stock in three passes `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **King Foundations (`2..5`):** Pre-seeded with one King of each suit; build **down in suit** to Ace (13 cards each).
- **Two Foundations (`6..9`):** Pre-seeded with one Two of each suit; build **up in suit** to King (12 cards each).
- **Idle Ace Slots (`10..13`):** 4 empty slots holding the remaining 4 Aces (1 card each).
- **Stock (`0`) & Waste (`1`):** Remaining 96 cards in Stock; Draw 1 to Waste with **2 redeals** (3 passes total).

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats): `ia_deal`, `ia_eval`, `ia_pick`, `ia_drop`, `ia_stock`, `ia_status`.

---

## 4. Solver Considerations

- **Seed Status:** `placeholder` — Zero-heap native solver ran 5,000 seeds (57.2s) with 0 wins; completing 8 simultaneous 11–12-card same-suit sequences in 3 passes with 0 tableau piles has an ultra-low natural win rate (<0.02%).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "s_patience"
name: "S Patience"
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

# S Patience

> **One-line summary:** Two-deck Sir Tommy cousin with 13 wrapping suitless foundations seeded A–K (max 8 cards each) and 2 no-build waste piles, Draw 1, 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `s_patience` |
| **Family** | Sir Tommy |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play S Patience](https://solitaireengine.org/?game=s_patience) |

---

## 1. History & Lineage

*S Patience* arranges thirteen foundations (originally laid out in the shape of the letter S) seeded with one card of each rank A–K and built up regardless of suit to a cap of 8 cards each `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **13 Foundations (`2..14`):** Pre-seeded with one card of each rank `A` through `K`; each builds **up by rank regardless of suit (wrapping K → A)** to a maximum of **8 cards** (`13 × 8 = 104`).
- **2 Waste Piles (`15..16`):** Start empty; accept drawn cards from Draw (`1`) only (no building between waste piles); top cards play to Foundations.
- **Stock (`0`) & Draw (`1`):** Remaining 91 cards in Stock; turn 1 card to Draw (must play or park before drawing again; 0 redeals).

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats): `sp2_deal`, `sp2_eval`, `sp2_pick`, `sp2_drop`, `st_stock`, `sp2_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 29` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

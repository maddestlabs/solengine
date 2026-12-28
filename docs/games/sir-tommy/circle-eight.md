---
id: "circle_eight"
name: "Circle Eight"
aka: []
family: "Sir Tommy"
ancestor: "sir_tommy"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Circle Eight

> **One-line summary:** Radial single-deck patience — Stock and Waste sit inside a ring of 8 piles; build UP regardless of suit (wrapping K → A) from Waste onto the ring with 1 redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `circle_eight` |
| **Family** | Sir Tommy |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Circle Eight](https://solitaireengine.org/?game=circle_eight) |

---

## 1. History & Lineage

*Circle Eight* inverts traditional foundation play by ringing the Stock and Waste with eight permanent ascending tableau piles `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Center Stock (`0`) & Waste (`1`):** 44 cards in Stock; Draw 1 to Waste with 1 redeal (2 passes total).
- **Ring of 8 Piles (`3..10`):** 1 card dealt to each ring pile; build UP regardless of suit (wrapping K → A) from the Waste; cards placed on the ring cannot be moved.

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats): `c8_deal`, `c8_layout`, `c8_eval`, `c8_pick`, `c8_drop`, `c8_stock`, `c8_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

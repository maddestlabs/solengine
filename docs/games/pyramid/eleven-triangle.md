---
id: "eleven_triangle"
name: "Eleven Triangle"
aka: []
family: "Pyramid"
ancestor: "pyramid"
decks: 1
info_type: "half_open"
mechanic: "pairing"
status: "implemented"
eatscript: "../../../games/pyramid.eats"
video: null
---

# Eleven Triangle

> **One-line summary:** Sum-to-11 Pyramid variant — clear exposed pairs summing to 11 (A+10 through 5+6) or matching face-card pairs (J+J, Q+Q, K+K), with Draw 1 and 2 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `eleven_triangle` |
| **Family** | [Pyramid](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `9`)* |
| **Eatscript Source** | [games/pyramid.eats](../../../games/pyramid.eats) |
| **Play Online** | [Play Eleven Triangle](https://solitaireengine.org/?game=eleven_triangle) |

---

## 1. History & Lineage

*Eleven Triangle* combines [Pyramid](./pyramid.md)'s 28-card overlapping triangle with sum-to-11 and equal-court pairing `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Pyramid (`3..30`):** 28 cards in 7 overlapping rows; pair exposed cards summing to **11** (`A+10`, `2+9`, `3+8`, `4+7`, `5+6`) or matching court pairs (`J+J`, `Q+Q`, `K+K`).
- **Stock (`0`) & Waste (`1`):** 24 cards; Draw 1 to Waste with 2 redeals (3 passes total).

---

## 3. Eatscript Implementation Mapping

Defined in [games/pyramid.eats](../../../games/pyramid.eats): `eltr_can_target`, `eltr_on_target`, `cheops_no_drop`, `pyramid_eval`, `pyramid_deal`, `pyramid_pick`, `pyramid_stock`, `pyr_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 9`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

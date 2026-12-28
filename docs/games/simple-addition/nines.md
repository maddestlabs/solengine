---
id: "nines"
name: "Nines"
aka: []
family: "Simple Addition"
ancestor: "elevens"
decks: 1
info_type: "half_open"
mechanic: "pairing"
status: "implemented"
eatscript: "../../../games/simple_addition.eats"
video: null
---

# Nines

> **One-line summary:** Classic 3×3 sum-to-9 addition solitaire — clear pairs adding to 9, solo 9s on click, and 10-J-Q-K quartets together with auto-refill from Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `nines` |
| **Family** | [Simple Addition](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/simple_addition.eats](../../../games/simple_addition.eats) |
| **Play Online** | [Play Nines](https://solitaireengine.org/?game=nines) |

---

## 1. History & Lineage

*Nines* is the 3×3 sum-to-9 sibling of *Elevens* and *Tens*, replacing the J-Q-K court triple with a 10-J-Q-K quartet and allowing solo 9s to discard directly `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (52 cards).
- **Discard (`0`):** Cleared cards.
- **3×3 Grid (`1..9`):** 9 single face-up cards; empty spaces auto-refill from Stock.
- **Stock (`10`):** 43 cards face-down.

### Play Mechanics
- Clear pairs summing to **9** (`A+8`, `2+7`, `3+6`, `4+5`), **solo 9s** on click, or a **10-J-Q-K quartet** when all four ranks are present on the grid.

---

## 3. Eatscript Implementation Mapping

Defined in [games/simple_addition.eats](../../../games/simple_addition.eats): `sa_eval`, `el_pick`, `n9_can_drop`, `n9_on_drop`, `n9_can_target`, `n9_on_target`, `n9_click`, `el_turn_end`, `sa_status_52`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 34` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

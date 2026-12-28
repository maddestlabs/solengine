---
id: "simplex"
name: "Simplex"
aka: []
family: "Simple Pairs"
ancestor: "simple_pairs"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/simple_pairs.eats"
video: null
---

# Simplex

> **One-line summary:** Clean single-deck rank-grouping patience — stack matching ranks across 9 tableau piles so complete 4-of-a-kind sets automatically clear to the Foundation.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `simplex` |
| **Family** | [Simple Pairs](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/simple_pairs.eats](../../../games/simple_pairs.eats) |
| **Play Online** | [Play Simplex](https://solitaireengine.org/?game=simplex) |

---

## 1. History & Lineage

*Simplex* is a crisp single-deck rank-grouping patience where nine tableau piles serve as staging columns for assembling all thirteen four-of-a-kind sets `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck.
- **Tableau (`3..11`):** 9 piles dealt 1 face-up card each.
- **Foundation (`2`):** Collects completed 4-of-a-kind sets.
- **Stock (`0`) & Waste (`1`):** Remaining 43 cards in Stock; Draw 1 to Waste, 0 redeals.

### Play Mechanics
- Stack cards of the **same rank** together (the whole matching pile moves as a unit).
- Any card or matching-rank pile may fill an empty tableau space.
- Whenever a tableau pile reaches 4 cards of the same rank, it automatically clears to the Foundation (`2`).

---

## 3. Eatscript Implementation Mapping

Defined in [games/simple_pairs.eats](../../../games/simple_pairs.eats): `smx_eval`, `smx_pick`, `smx_drop`, `smx_stock`, `smx_te`, `smx_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 1` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "four_leaf_clovers"
name: "Four Leaf Clovers"
aka: []
family: "Golf"
ancestor: "black_hole"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/golf.eats"
video: null
---

# Four Leaf Clovers

> **One-line summary:** Open 13 × 4 puzzle — 1 continuous foundation builds A → K four times (wrapping K → A, any suit) while tableau piles build up or down by 1 rank (wrapping).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `four_leaf_clovers` |
| **Family** | [Golf](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/golf.eats](../../../games/golf.eats) |
| **Play Online** | [Play Four Leaf Clovers](https://solitaireengine.org/?game=four_leaf_clovers) |

---

## 1. History & Lineage

*Four Leaf Clovers* deals all 52 cards into 13 four-card "clover" piles with bidirectional wrapping tableau building and a single continuously ascending foundation `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (52 cards).
- **Foundation (`2`):** Empty at start (start with any Ace; build +1 wrapping K → A regardless of suit until all 52 cards are played).
- **Tableau (`3..15`):** 13 columns × 4 cards each, all dealt face-up (52 cards).

### Play Mechanics
- **Tableau Build:** Build **up or down by 1 rank regardless of suit, wrapping K ↔ A**; **single card** moves only; empty spaces **cannot be filled**.

---

## 3. Eatscript Implementation Mapping

Defined in [games/golf.eats](../../../games/golf.eats): `flc_eval`, `air_pick`, `flc_drop`, `air_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 32` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

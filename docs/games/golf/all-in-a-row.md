---
id: "all_in_a_row"
name: "All in a Row"
aka: []
family: "Golf"
ancestor: "black_hole"
decks: 1
info_type: "open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/golf.eats"
video: null
---

# All in a Row

> **One-line summary:** Stockless open Golf puzzle — 13 × 4 open columns cleared onto 1 foundation by ±1 rank (wrapping K ↔ A), starting with any exposed card.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `all_in_a_row` |
| **Family** | [Golf](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/golf.eats](../../../games/golf.eats) |
| **Play Online** | [Play All in a Row](https://solitaireengine.org/?game=all_in_a_row) |

---

## 1. History & Lineage

*All in a Row* is an open, stockless cousin of *Golf* and *Black Hole*: all 52 cards are dealt into 13 four-card columns and cleared onto a single wrapping ±1 foundation `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (52 cards).
- **Foundation (`2`):** Empty at start (any exposed card may start it).
- **Tableau (`3..15`):** 13 columns × 4 cards each, all dealt face-up (52 cards).

### Play Mechanics
- **Foundation:** Build **up or down by 1 rank regardless of suit, wrapping K ↔ A**.
- **Tableau:** Top card of each column is playable to the Foundation; no building on the tableau.

---

## 3. Eatscript Implementation Mapping

Defined in [games/golf.eats](../../../games/golf.eats): `air_eval`, `air_pick`, `air_drop`, `air_click`, `air_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 93` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "kings"
name: "Kings"
aka: []
family: "FreeCell"
ancestor: "freecell"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
video: null
---

# Kings

> **One-line summary:** Two-deck open FreeCell variant with 8 Free Cells and 8 columns each anchored by a King at the base; build down in alternating colors moving ordered runs; empty columns cannot be filled.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `kings` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Kings](https://solitaireengine.org/?game=kings) |

---

## 1. History & Lineage

*Kings* is a two-deck open *FreeCell* puzzle where every tableau column starts with one of the eight Kings at its base and empty columns remain permanently empty `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards, all open, no stock).
- **Free Cells (`0..7`):** 8 single-card holding cells.
- **Foundations (`8..15`):** 8 empty piles; build up in suit from Ace to King.
- **Tableau (`16..23`):** 8 columns of 13 open cards each, with one King anchored at the bottom (index 0) of every column.

### Play Mechanics
- Build down in **alternating colors**; ordered alternating-color sequences move together freely.
- Empty tableau columns **cannot** be refilled.

---

## 3. Eatscript Implementation Mapping

Defined in [games/freecell.eats](../../../games/freecell.eats): `kgs_deal`, `kgs_eval`, `kgs_pick`, `kgs_drop`, `kgs_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 13` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

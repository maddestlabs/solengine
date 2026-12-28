---
id: "napoleon"
name: "Napoleon"
aka: []
family: "FreeCell"
ancestor: "freecell"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
video: null
---

# Napoleon

> **One-line summary:** Deep open 1-deck strategy puzzle (Der kleine Napoleon with 2 blocked cells) — 4 wrapping up/down suit foundations, 8 columns of 5, and 2 reserves of 6 each guarding a Free Cell.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `napoleon` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Napoleon](https://solitaireengine.org/?game=napoleon) |

---

## 1. History & Lineage

*Napoleon* is the two-cell variant of *Der kleine Napoleon*, an open-information single-deck puzzle where every foundation's starting card and build direction (up or down, wrapping A–K) is chosen by the player `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (all 52 cards open, no stock).
- **Foundations (`2..5`):** 4 empty piles (one per suit). Any card may start an empty foundation; the second card played locks that foundation's direction (**UP or DOWN in suit, wrapping A ↔ K**) through 13 cards.
- **Tableau (`6..13`):** 8 columns × 5 cards each (40 cards), all face-up.
- **Reserve Stacks (`14..15`):** 2 stacks × 6 cards each (12 cards), all face-up; top card only plays out (no building on reserves).
- **Blocked Free Cells (`16..17`):** 2 empty single-card cells; any single card may be parked in a Free Cell, but a card can only be moved **out** of Cell 1 (`16`) once Reserve 1 (`14`) is empty, and out of Cell 2 (`17`) once Reserve 2 (`15`) is empty.

### Play Mechanics
- **Tableau Building:** Build **up or down in the same suit**, wrapping continuously between Ace and King (single cards only). Any available single card fills an empty tableau column.

---

## 3. Eatscript Implementation Mapping

Defined in [games/freecell.eats](../../../games/freecell.eats): `nap_eval`, `nap_pick`, `nap_drop`, `nap_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 65` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "thirty"
name: "Thirty"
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

# Thirty

> **One-line summary:** Brisk 32-card Piquet-deck open puzzle (7 through Ace) with 6 columns of 5, 2 reserve cards, any-suit downward building, same-suit sequence moves, and A–7–8–9–10–J–Q–K foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `thirty` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 stripped (32 cards: 7–K, A) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Thirty](https://solitaireengine.org/?game=thirty) |

---

## 1. History & Lineage

*Thirty* is a compact open-information patience played with a 32-card Piquet deck (2s through 6s removed), dealing 30 cards to the tableau and setting the remaining 2 aside as one-way reserve cards `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 stripped 32-card Piquet deck (`exclude_ranks: [2, 3, 4, 5, 6]`).
- **Tableau (`6..11`):** 6 columns × 5 cards each (30 cards), all face-up.
- **Reserve Cards (`0..1`):** Remaining 2 cards dealt 1 per reserve slot (face-up); playable to Tableau or Foundations at any time, cannot be refilled.
- **Foundations (`2..5`):** 4 empty piles; start with **Aces**, followed by **7, 8, 9, 10, J, Q, K** in the same suit.

### Play Mechanics
- **Tableau Building:** Build down by rank **regardless of suit** (K → Q → J → 10 → 9 → 8 → 7).
- **Sequence Movement:** Descending **same-suit** sequences may be moved together as a unit.
- **Empty Spaces:** Any card or valid same-suit sequence may fill an empty tableau column.

---

## 3. Eatscript Implementation Mapping

Defined in [games/freecell.eats](../../../games/freecell.eats): `th30_eval`, `th30_pick`, `th30_drop`, `th30_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

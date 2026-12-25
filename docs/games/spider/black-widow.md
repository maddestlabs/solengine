---
id: "black_widow"
name: "Black Widow"
aka: ["Scarab"]
family: "Spider"
ancestor: "spider_4_suits"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
video: null
---

# Black Widow

> **One-line summary:** Relaxed two-deck Spider (also known as Scarab) where any descending rank sequence — regardless of suit — can be moved together as a unit.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `black_widow` |
| **Also Known As** | Scarab |
| **Family** | [Spider](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Black Widow](https://solitaireengine.org/?game=black_widow) |

---

## 1. History & Lineage

*Black Widow* (titled *Scarab* in `[SolSuite]`) is a classic relaxation of 4-suit *Spider* that permits moving any descending rank run regardless of suit while retaining the same-suit King-to-Ace completion rule `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Tableau (`10..19`):** 10 columns dealt `[6, 6, 6, 6, 5, 5, 5, 5, 5, 5]` (54 cards), only the top card of each column face-up.
- **Foundations (`2..9`):** 8 completed-run slots.
- **Stock (`0`):** Remaining 50 cards; deals 1 face-up card onto each of the 10 tableau columns (all columns must be non-empty).

### Play Mechanics
- **Tableau Building:** Build down by rank regardless of suit. **Any descending rank sequence** (even of mixed suits) may be picked up and moved together.
- **Empty Spaces:** Any single card or descending sequence may fill an empty column.
- **Completed Runs:** Only a complete King-to-Ace **same-suit** sequence clears to a Foundation.

---

## 3. Eatscript Implementation Mapping

Defined in [games/spider.eats](../../../games/spider.eats): `bt_eval`, `bw_can_pick`, `bt_can_drop`, `bw_on_stock`, `bt_on_turn_end`, `bt_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 68` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

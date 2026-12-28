---
id: "double_or_quits"
name: "Double or Quits"
aka: []
family: "Calculation"
ancestor: "calculation"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/calculation.eats"
video: null
---

# Double or Quits

> **One-line summary:** Classic doubling-rank calculation patience — play all 48 non-King cards onto a single Foundation doubling rank mod 13 (A-2-4-8-3-6-Q-J-9-5-10-7-A…) from 7 auto-refill Reserves, with 2 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `double_or_quits` |
| **Family** | Calculation |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/calculation.eats](../../../games/calculation.eats) |
| **Play Online** | [Play Double or Quits](https://solitaireengine.org/?game=double_or_quits) |

---

## 1. History & Lineage

*Double or Quits* (also titled *Doublets* in `[PySolFC]`, distinct from the pairing game [Doublets](../simple-pairs/doublets.md)) leverages the fact that 2 is a primitive root modulo 13, cycling cleanly through all twelve non-King ranks (`A-2-4-8-3-6-Q-J-9-5-10-7-A…`) `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck.
- **Doubling Foundation (`2`):** Starts with 1 non-King card; builds regardless of suit by doubling the top rank mod 13 (`next = (rank * 2) % 13`).
- **7 Auto-Refill Reserves (`3..9`):** Start with 7 non-King cards (any Kings in the first 8 cards sink to the bottom of Stock); emptied reserves refill immediately from Waste/Stock. Kings are permanent blockers once dealt into a reserve.
- **Stock (`0`) & Waste (`1`):** Remaining 44 cards in Stock; Draw 1 to Waste, **2 redeals** (3 passes total).
- **Victory:** All 48 non-King cards played onto the Foundation.

---

## 3. Eatscript Implementation Mapping

Defined in [games/calculation.eats](../../../games/calculation.eats): `doq_deal`, `doq_eval`, `doq_pick`, `doq_drop`, `doq_stock`, `doq_te`, `doq_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "double_dot"
name: "Double Dot"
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

# Double Dot

> **One-line summary:** Mathematical by-twos patience — 2 Aces and 2 Twos build up in suit by +2 (mod 13), 8 tableau columns build down by -2 (any suit, ordered runs), row-dealt stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `double_dot` |
| **Family** | Calculation |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/calculation.eats](../../../games/calculation.eats) |
| **Play Online** | [Play Double Dot](https://solitaireengine.org/?game=double_dot) |

---

## 1. History & Lineage

*Double Dot* applies constant +2 / −2 modular-13 arithmetic across both foundations and tableau, pairing two odd-seeded foundations (A, 3, 5, ..., K, 2, 4, ..., Q) and two even-seeded foundations (2, 4, ..., Q, A, 3, ..., K) with eight row-dealt tableau columns `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (52 cards).
- **Stock (`0`):** 40 cards face-down (deals 1 card onto each of the 8 tableau columns; 5 deals, 0 redeals).
- **Foundations (`2..5`):** 2 Aces and 2 Twos pre-placed (one per suit); build up in suit by **+2 mod 13** (13 cards each).
- **Tableau (`6..13`):** 8 columns × 1 card each, face-up.

### Play Mechanics
- **Tableau Build:** Build down by **−2 mod 13 regardless of suit**; **ordered −2 runs** move together; **any card** fills empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/calculation.eats](../../../games/calculation.eats): `dd_deal`, `dd_eval`, `dd_pick`, `dd_drop`, `dd_stock`, `calc_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "grants_reinforcement"
name: "Grant's Reinforcement"
aka: []
family: "Alhambra"
ancestor: "alhambra"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/alhambra.eats"
video: null
---

# Grant's Reinforcement

> **One-line summary:** Alhambra variant with 4 deep 12-card Reserves that auto-refill from Stock when emptied, plus ±1 wrapping in-suit Waste building and 2 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `grants_reinforcement` |
| **Family** | Alhambra |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/alhambra.eats](../../../games/alhambra.eats) |
| **Play Online** | [Play Grant's Reinforcement](https://solitaireengine.org/?game=grants_reinforcement) |

---

## 1. History & Lineage

*Grant's Reinforcement* reshapes [Alhambra](./alhambra.md) into four 12-card Reserve piles that automatically draw a reinforcement card from the Stock whenever a Reserve is cleared `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`0..7`):** 4 pre-seeded Aces build UP in suit to King; 4 pre-seeded Kings build DOWN in suit to Ace.
- **4 Deep Reserves (`8..11`):** 12 face-up cards each (48 cards); top cards play to Foundations or build ±1 in suit (wrapping K ↔ A) onto the Waste (`12`). Any emptied Reserve immediately draws 1 card from Stock (`13`).
- **Stock (`13`) & Waste (`12`):** Remaining 48 cards in Stock; Draw 1 to Waste, 2 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/alhambra.eats](../../../games/alhambra.eats): `gtr_deal`, `gtr_eval`, `gtr_pick`, `gtr_drop`, `gtr_stock`, `gtr_te`, `alh_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 169` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

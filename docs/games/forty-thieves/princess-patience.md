---
id: "princess_patience"
name: "Princess Patience"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Princess Patience

> **One-line summary:** Two-deck twin-grid patience with 32 tableau piles in two 4×4 wings flanking the foundations — only center-edge unblocked piles are playable; build down in suit, spaces filled from Waste only.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `princess_patience` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `91`)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Princess Patience](https://solitaireengine.org/?game=princess_patience) |

---

## 1. History & Lineage

*Princess Patience* lays out 32 single-card tableau piles in two 4×4 grids flanking the foundations, unlocking inner cards row-by-row as outer center-facing cards are cleared `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** 8 empty piles; build up in suit A → K.
- **Twin 4×4 Wings (`10..41`):** 32 single-card piles (`10..25` left wing, `26..41` right wing). A pile is playable only when no occupied pile sits between it and the center foundation column in its row. Build down in suit (single cards); empty spaces may only be filled from Waste (`1`).
- **Stock (`0`) & Waste (`1`):** Remaining 72 cards in Stock; Draw 1 to Waste, 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `prp_exposed`, `prp_eval`, `prp_pick`, `prp_drop`, `ft_on_stock`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 91`, replay-verified by `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

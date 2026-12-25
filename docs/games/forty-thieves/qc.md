---
id: "qc"
name: "Q.C."
aka: ["Q.C. Patience"]
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Q.C.

> **One-line summary:** Two-deck same-suit Forty Thieves variant with 12 columns of 4 open cards, auto-refilled empty spaces, single-card movement, and 1 redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `qc` |
| **Also Known As** | Q.C. Patience |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Q.C.](https://solitaireengine.org/?game=qc) |

---

## 1. History & Lineage

*Q.C.* (also titled *Q.C. Patience*) is a two-deck, same-suit patience game combining single-card movement and automatic space-filling from the Waste/Stock with a single redeal `[SolSuite]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`) & Waste (`1`):** 56 cards in Stock; draw 1 card at a time to Waste (1 redeal, 2 passes total).
- **Foundations (`2..9`):** 8 empty piles; build up in suit from Ace to King.
- **Tableau (`10..21`):** 12 columns × 4 cards each (48 cards), all face-up.

### Play Mechanics
- **Tableau Building:** Build down in the **same suit** (single cards only).
- **Empty Spaces:** Empty tableau columns are automatically refilled from the top of the Waste (or from the Stock if the Waste is empty). Once both Stock and Waste are exhausted, any available single card may fill an empty column.
- **Stock & Redeal:** Draw 1 card from Stock to Waste; 1 redeal is permitted when the Stock is empty.

### Rule Ambiguities & SolEngine Conventions
- **12×4 vs. 6×4 Deal:** SolEngine follows the `[SolSuite]` 12-column × 4-card layout (48 dealt cards, 56 in Stock), matching sibling 12-column auto-refill games (*Corona*, *Quadrangle*, *Triple Line*). `[PySolFC]` deals a tighter 6-column × 4-card layout (24 dealt cards, 80 in Stock) with the same suit-down, single-card, auto-refill, and 1-redeal rules.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `f8_deal`, `ft_eval_12_ss`, `ft_sg_pick_12`, `ft_ss_drop_12`, `f8_stock`, `ft_refill_12`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 45` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

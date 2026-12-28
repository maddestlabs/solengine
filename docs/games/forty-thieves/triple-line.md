---
id: "triple_line"
name: "Triple Line"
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

# Triple Line

> **One-line summary:** Two-deck Forty Thieves sibling with 12 columns of 3 open cards building down in alternating colors, ordered-run movement, auto-refilled spaces, and 1 redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `triple_line` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Triple Line](https://solitaireengine.org/?game=triple_line) |

---

## 1. History & Lineage

*Triple Line* takes its name from its initial deal of three rows across twelve columns (36 open cards) and relaxes *Forty Thieves* with alternating-color building, movable ordered sequences, automatic space refilling, and a single redeal `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`) & Waste (`1`):** 68 cards in Stock; draw 1 card at a time to Waste (1 redeal, 2 passes total).
- **Foundations (`2..9`):** 8 empty piles; build up in suit from Ace to King.
- **Tableau (`10..21`):** 12 columns × 3 cards each (36 cards), all face-up.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**. Properly ordered alternating-color sequences (or any tail thereof) may be moved together as a unit.
- **Empty Spaces:** Empty tableau columns automatically refill from the Waste (or Stock if the Waste is empty). Once both Stock and Waste are exhausted, any card or valid sequence may fill an empty column.
- **Stock & Redeal:** Draw 1 card from Stock to Waste; 1 redeal is permitted when the Stock is empty.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `f8_deal`, `ft_eval_12_ac`, `ft_ac_pick_12`, `ft_ac_drop_12`, `f8_stock`, `ft_refill_12`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "twin_queens"
name: "Twin Queens"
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

# Twin Queens

> **One-line summary:** Two-deck wrapping Forty Thieves variant where all 8 Foundations build UP in suit from Kings wrapping through Aces to Queens (K–A–2–…–Q), with 8 auto-refilled columns and 1 redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `twin_queens` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Twin Queens](https://solitaireengine.org/?game=twin_queens) |

---

## 1. History & Lineage

*Twin Queens* takes its name from the two Queens of each suit that crown the eight completed King-to-Queen wrapping foundations `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** 8 empty piles; start with **Kings** and build **UP in suit wrapping K → A → 2 → … → Q**.
- **Tableau (`10..17`):** 8 columns × 1 face-up card each; build down in suit wrapping A → K (single cards only); empty spaces auto-refill from Waste/Stock.
- **Stock (`0`) & Waste (`1`):** Remaining 96 cards in Stock; Draw 1 to Waste, 1 redeal (2 passes total).

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `tq_deal`, `tq_eval`, `ft_sg_pick_8`, `tq_drop`, `f8_stock`, `ft_refill_8`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

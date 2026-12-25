---
id: "carre_napoleon"
name: "Carre Napoleon"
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

# Carre Napoleon

> **One-line summary:** Two-deck Forty Thieves variant with 12 columns of 4 open cards building down in alternating colors, single-card movement, and 1 redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `carre_napoleon` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Carre Napoleon](https://solitaireengine.org/?game=carre_napoleon) |

---

## 1. History & Lineage

*Carre Napoleon* is a two-deck *Forty Thieves* sibling using a 12-column, 4-card-deep layout (48 cards dealt face-up) paired with alternating-color tableau building and a single redeal `[SolSuite]`, `[PySolFC]`. It is distinct from [Napoleon's Square](./napoleons-square.md), which builds down in the same suit with ordered-run movement and no redeal.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`) & Waste (`1`):** 56 cards in Stock; turn 1 card at a time to Waste (1 redeal, 2 passes total).
- **Foundations (`2..9`):** 8 empty piles; build up in suit from Ace to King.
- **Tableau (`10..21`):** 12 columns × 4 cards each (48 cards), all face-up.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors** (single cards only).
- **Empty Spaces:** Any available single card may fill an empty tableau column.
- **Stock & Redeal:** Draw 1 card from Stock to Waste. When Stock is exhausted, the Waste may be turned over once without shuffling (`max_redeals: 1`).

### Rule Ambiguities & SolEngine Conventions
- **SolSuite vs. PySolFC Ruleset:** SolEngine implements the `[SolSuite]` ruleset (12×4 alternating-color tableau, single-card moves, any card on empty spaces, 1 redeal), which keeps *Carre Napoleon* mechanically distinct from our existing same-suit [Napoleon's Square](./napoleons-square.md). Note that `[PySolFC]` defines *Carre Napoleon* as a 0-redeal, same-suit, Kings-only-on-spaces variant that auto-promotes playable foundation cards during the initial deal.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `f8_deal`, `ft_eval_12_ac`, `ft_sg_pick_12`, `ft_ac_drop_12`, `f8_stock`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

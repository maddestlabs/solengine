---
id: "hemispheres"
name: "Hemispheres"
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

# Hemispheres

> **One-line summary:** Two-deck polarized patience — 4 Red Aces build UP and 4 Black Kings build DOWN in suit; 6 North piles build Red DOWN and 6 South piles build Black UP, flanked by 4 compass cards.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `hemispheres` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Hemispheres](https://solitaireengine.org/?game=hemispheres) |

---

## 1. History & Lineage

*Hemispheres* divides the tableau into a Red northern hemisphere (building down) and a Black southern hemisphere (building up), anchored by four compass cards (`A♠`, `A♣`, `K♦`, `K♥`) `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Red Ace Foundations (`2..5`):** 4 pre-seeded Red Aces; build **UP in suit** to King.
- **Black King Foundations (`6..9`):** 4 pre-seeded Black Kings; build **DOWN in suit** to Ace.
- **4 Compass Cards (`10..13`):** Pre-seeded with `A♠`, `A♣`, `K♦`, `K♥` (no building; play directly to Foundations when ready).
- **North (`14..19`) & South (`20..25`) Tableau:** 12 single-card piles; North builds Red cards DOWN, South builds Black cards UP (single cards); emptied piles auto-refill from Waste or Stock.
- **Stock (`0`) & Waste (`1`):** Remaining 80 cards in Stock; Draw 1 to Waste, 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `hem_deal`, `hem_eval`, `hem_pick`, `hem_drop`, `ft_on_stock`, `hem_te`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 146` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

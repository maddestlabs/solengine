---
id: "solid_square"
name: "Solid Square"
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

# Solid Square

> **One-line summary:** 20-pile Union Square variant with 4 pre-seeded Ace double foundations building UP (A–K) then DOWN (K–A) in suit and 20 auto-refilling up/down-by-suit tableau piles.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `solid_square` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Solid Square](https://solitaireengine.org/?game=solid_square) |

---

## 1. History & Lineage

*Solid Square* expands *Union Square* to twenty auto-refilling tableau piles and pre-seeds one Ace of each suit onto the four 26-card double foundations `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Double Foundations (`2..5`):** 4 pre-seeded Aces (one per suit); build UP in suit A → K, then place the second King and build DOWN in suit K → A (26 cards each).
- **Tableau (`6..25`):** 20 piles × 1 open card each; build UP or DOWN in suit (direction locked once a second card is placed; single cards only); emptied piles auto-refill from Waste/Stock.
- **Stock (`0`) & Waste (`1`):** Remaining 80 cards in Stock; Draw 1 to Waste, 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `ssq_deal`, `ssq_eval`, `ssq_pick`, `ssq_drop`, `ft_on_stock`, `ssq_te`, `ssq_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

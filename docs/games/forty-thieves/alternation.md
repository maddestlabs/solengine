---
id: "alternation"
name: "Alternation"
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

# Alternation

> **One-line summary:** Two-deck 7×7 patience (alternating-color sibling of Interchange) with alternating face-up and face-down layers, ordered-run movement, Draw 1, and 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `alternation` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Alternation](https://solitaireengine.org/?game=alternation) |

---

## 1. History & Lineage

*Alternation* is the alternating-color counterpart to *Interchange*, dealing 49 cards in seven 7-card columns with alternating face-up and face-down layers `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Tableau (`10..16`):** 7 columns × 7 cards each (49 cards), alternating face-up (even indices `0, 2, 4, 6`) and face-down (odd indices `1, 3, 5`).
- **Foundations (`2..9`):** 8 empty piles; build up in suit from Ace to King.
- **Stock (`0`) & Waste (`1`):** Remaining 55 cards in Stock; Draw 1 to Waste, 0 redeals.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered face-up alternating-color sequences move together; any card or valid sequence fills empty columns. Exposing a face-down card flips it face-up.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `altn_deal`, `altn_eval`, `altn_pick`, `altn_drop`, `ft_on_stock`, `altn_te`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 88` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

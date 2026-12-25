---
id: "fascination_fan"
name: "Fascination Fan"
aka: []
family: "Fan"
ancestor: "la_belle_lucie"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
video: null
---

# Fascination Fan

> **One-line summary:** Hidden-card La Belle Lucie cousin with 18 fans of 3 (only top card face-up), alternating-color building, no empty-fan fills, and 6 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `fascination_fan` |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Fascination Fan](https://solitaireengine.org/?game=fascination_fan) |

---

## 1. History & Lineage

*Fascination Fan* adapts the 18-fan *La Belle Lucie* layout with hidden under-cards, alternating-color tableau building, and a generous six-redeal budget `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** 4 empty piles; build up in suit from Ace to King.
- **Fans (`6..23`):** 17 piles of 3 cards plus 1 pile of 1 card; **only the top card** of each pile starts face-up.
- **Redeal (`0`):** Up to 6 redeals permitted.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors** (single cards only). Exposing a face-down card flips it face-up.
- **Empty Spaces:** Empty fans **cannot** be filled.
- **Redeals:** Clicking the Redeal slot gathers all remaining fan cards and redeals them into fans of 3 with only the top card of each fan face-up (up to 6 times).

---

## 3. Eatscript Implementation Mapping

Defined in [games/fan.eats](../../../games/fan.eats): `ffn_deal`, `ffn_eval`, `ffn_pick`, `ffn_drop`, `ffn_stock`, `ffn_te`, `ffn_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 65` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

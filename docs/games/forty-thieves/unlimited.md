---
id: "unlimited"
name: "Unlimited"
aka: []
family: "Forty Thieves"
ancestor: "interchange"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Unlimited

> **One-line summary:** Accessible sibling of Interchange — 7×7 alternating face-up/face-down columns building down in suit, Kings-only empty columns, Draw 1, and unlimited redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `unlimited` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `5`)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Unlimited](https://solitaireengine.org/?game=unlimited) |

---

## 1. History & Lineage

*Unlimited* grants unlimited Stock redeals to [Interchange](./interchange.md), dramatically raising solvability while preserving its 7×7 alternating tableau `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** 8 piles building up in suit A → K.
- **Tableau (`10..16`):** 7 columns × 7 cards (`U-D-U-D-U-D-U`); build down in suit; same-suit descending runs move together; only Kings fill empty spaces.
- **Stock (`0`) & Waste (`1`):** 55 cards; Draw 1 to Waste, unlimited redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `intc_deal`, `intc_eval`, `intc_pick`, `intc_drop`, `unlim_stock`, `intc_te`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 5`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

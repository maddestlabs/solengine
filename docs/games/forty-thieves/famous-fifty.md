---
id: "famous_fifty"
name: "Famous Fifty"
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

# Famous Fifty

> **One-line summary:** Tougher Forty Thieves dealing 50 open cards (10 columns of 5) instead of 40, building down in suit one card at a time, Draw 1, and 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `famous_fifty` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `45`)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Famous Fifty](https://solitaireengine.org/?game=famous_fifty) |

---

## 1. History & Lineage

*Famous Fifty* deepens [Forty Thieves](./forty-thieves.md)'s initial columns from four cards to five, increasing early congestion while keeping all other classic rules intact `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** 8 piles building up in suit A → K.
- **Tableau (`10..19`):** 10 open columns × 5 cards (50 cards); build down in suit (single cards); any card fills empty spaces.
- **Stock (`0`) & Waste (`1`):** 54 cards; Draw 1 to Waste, 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `ft_eval`, `ft_can_pick`, `ft_can_drop`, `ft_on_stock`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 45`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

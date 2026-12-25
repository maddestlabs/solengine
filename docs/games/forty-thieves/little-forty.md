---
id: "little_forty"
name: "Little Forty"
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

# Little Forty

> **One-line summary:** Relaxed Forty Thieves variant with 10 open columns of 4 building down regardless of suit, movable descending sequences, Draw 3, and 2 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `little_forty` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Little Forty](https://solitaireengine.org/?game=little_forty) |

---

## 1. History & Lineage

*Little Forty* softens [Forty Thieves](./forty-thieves.md) by permitting any-suit descending builds, sequence moves, and three passes through the Stock `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** 8 piles building up in suit A → K.
- **Tableau (`10..19`):** 10 open columns × 4 cards (40 cards); build down regardless of suit; ordered descending runs move together; any card fills empty spaces.
- **Stock (`0`) & Waste (`1`):** 64 cards; Draw 3 to Waste with 2 redeals (3 passes total).

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `lf_deal`, `lf_pick`, `lf_drop`, `lf_stock`, `ft_eval`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

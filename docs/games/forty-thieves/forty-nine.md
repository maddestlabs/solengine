---
id: "forty_nine"
name: "Forty-Nine"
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

# Forty-Nine

> **One-line summary:** Deep 7 × 7 two-deck Forty Thieves variant — 49 open cards, any-suit single-card building, any card on empty columns, Draw 1 / 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `forty_nine` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Forty-Nine](https://solitaireengine.org/?game=forty_nine) |

---

## 1. History & Lineage

*Forty-Nine* deals 49 face-up cards into a deep 7×7 square tableau, offsetting the buried columns with suit-independent single-card building `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 55 cards face-down (draw 1 to Waste, 0 redeals).
- **Foundations (`2..9`):** 8 empty piles (suit-up A → K).
- **Tableau (`10..16`):** 7 columns × 7 cards each, all face-up (49 cards).

### Play Mechanics
- **Tableau Build:** Down **regardless of suit**, **single card** only; **any card** fills empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `f49_eval`, `f49_pick`, `f49_drop`, `ft_on_stock`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 73` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

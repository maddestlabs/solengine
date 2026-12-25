---
id: "squadron"
name: "Squadron"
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

# Squadron

> **One-line summary:** Accessible Forty Thieves variant adding 3 single-card Reserve Cells (each dealt 1 card at start) alongside 10 × 4 open columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `squadron` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Squadron](https://solitaireengine.org/?game=squadron) |

---

## 1. History & Lineage

*Squadron* softens *Forty Thieves* by adding three single-card reserve cells (each dealt one face-up card at start, leaving 61 cards in stock) for temporary parking `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 61 cards face-down (draw 1 to Waste, 0 redeals).
- **Foundations (`2..9`):** 8 empty piles (suit-up A → K).
- **Tableau (`10..19`):** 10 columns × 4 cards each, all face-up (40 cards).
- **Reserve Cells (`20..22`):** 3 single-card cells, each starting with 1 face-up card.

### Play Mechanics
- **Tableau Build:** Down in the **same suit**, **single card** only; **any card** fills empty columns or empty cells.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `sqd_deal`, `sqd_eval`, `sqd_pick`, `sqd_drop`, `ft_on_stock`, `sqd_te`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 40` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "castle_of_indolence"
name: "Castle of Indolence"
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

# Castle of Indolence

> **One-line summary:** Suitless two-deck patience — 4 tall columns of 13 open cards, 8 suitless A → K foundations, single-card downward building, unlimited redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `castle_of_indolence` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Castle of Indolence](https://solitaireengine.org/?game=castle_of_indolence) |

---

## 1. History & Lineage

*Castle of Indolence* was adapted by **Thomas Warfield** from a 19th-century American patience, removing suit restrictions across both foundations and tableau while dealing half the double deck into four tall 13-card columns `[GoodsolPGS]`, `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 52 cards face-down (draw 1 to Waste, unlimited redeals).
- **Foundations (`2..9`):** 8 empty piles (build up A → K **regardless of suit**).
- **Tableau (`10..13`):** 4 columns × 13 cards each, all face-up (52 cards).

### Play Mechanics
- **Tableau Build:** Down **regardless of suit**, **single card** only; **any card** fills empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `coi_eval`, `coi_pick`, `coi_drop`, `ftv_stock_unlimited`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 29` replay-verified via `solcli`).

---

## 5. References

- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "rows_of_four"
name: "Rows of Four"
aka: []
family: "Forty Thieves"
ancestor: "diplomat"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Rows of Four

> **One-line summary:** Two-deck Diplomat sibling — 8 × 4 open tableau, any-suit single-card building, any card on spaces, Draw 1 with 2 redeals (3 passes).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `rows_of_four` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Rows of Four](https://solitaireengine.org/?game=rows_of_four) |

---

## 1. History & Lineage

*Rows of Four* pairs *Diplomat*'s 8×4 open suit-independent tableau with two redeals (three total passes through the stock) `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 72 cards face-down (draw 1 to Waste, 2 redeals / 3 passes).
- **Foundations (`2..9`):** 8 empty piles (suit-up A → K).
- **Tableau (`10..17`):** 8 columns × 4 cards each, all face-up (32 cards).

### Play Mechanics
- **Tableau Build:** Down **regardless of suit**, **single card** only; **any card** fills empty columns.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Redeals | 2 redeals / 3 passes (classic Rows of Four) vs. 0 redeals (SolSuite) | **2 redeals (3 passes)** via `rof_stock` |

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `ft_eval_8_any`, `f8_deal`, `ft_sg_pick_8`, `ft_any_drop_8`, `rof_stock`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 13` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

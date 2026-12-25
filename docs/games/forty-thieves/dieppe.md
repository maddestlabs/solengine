---
id: "dieppe"
name: "Dieppe"
aka: []
family: "Forty Thieves"
ancestor: "congress"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Dieppe

> **One-line summary:** Relaxed two-deck cousin of Congress — 8 × 3 open tableau, any-suit ordered runs, any card on empty columns, Draw 1 / 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `dieppe` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Dieppe](https://solitaireengine.org/?game=dieppe) |

---

## 1. History & Lineage

*Dieppe* loosens *Congress* by dealing three open cards per column across eight columns and allowing descending sequences to move together regardless of suit `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 80 cards face-down (draw 1 to Waste, 0 redeals).
- **Foundations (`2..9`):** 8 empty piles (suit-up A → K).
- **Tableau (`10..17`):** 8 columns × 3 cards each, all face-up (24 cards).

### Play Mechanics
- **Tableau Build:** Down **regardless of suit**; **ordered descending runs** move together; **any card** fills empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `ft_eval_8_any`, `lp_pick`, `ft_any_drop_8`, `ft_on_stock`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 12` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

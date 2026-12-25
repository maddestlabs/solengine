---
id: "colonel"
name: "Colonel"
aka: ["Uncle Walter's"]
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Colonel

> **One-line summary:** Two-deck patience dealing 36 open cards in 12 × 3 columns, same-suit single-card building, any card on spaces, Draw 1 / 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `colonel` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Colonel](https://solitaireengine.org/?game=colonel) |

---

## 1. History & Lineage

*Colonel* (also known as *Uncle Walter's*) deals 36 open cards in three rows of twelve (12 columns of 3) with strict same-suit single-card building and a single-pass stock `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 68 cards face-down (draw 1 to Waste, 0 redeals).
- **Foundations (`2..9`):** 8 empty piles (suit-up A → K).
- **Tableau (`10..21`):** 12 columns × 3 cards each, all face-up (36 cards).

### Play Mechanics
- **Tableau Build:** Down in the **same suit**, **single card** only; **any card** fills empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `ft_eval_12_ss`, `ft_sg_pick_12`, `ft_ss_drop_12`, `ft_on_stock`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 21` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

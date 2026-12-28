---
id: "cheops"
name: "Cheops"
aka: []
family: "Pyramid"
ancestor: "pyramid"
decks: 1
info_type: "half_open"
mechanic: "pairing"
status: "implemented"
eatscript: "../../../games/pyramid.eats"
video: null
---

# Cheops

> **One-line summary:** Pyramid variant where exposed cards are cleared in pairs of equal or consecutive rank (no A–K wrap), with Draw 1 and 2 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `cheops` |
| **Family** | [Pyramid](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/pyramid.eats](../../../games/pyramid.eats) |
| **Play Online** | [Play Cheops](https://solitaireengine.org/?game=cheops) |

---

## 1. History & Lineage

*Cheops* replaces [Pyramid](./pyramid.md)'s sum-to-13 rule with equal-or-consecutive rank pairing across the classic 28-card overlapping triangle `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Pyramid (`3..30`):** 28 cards in 7 overlapping rows; pair exposed cards of **equal rank** or **consecutive rank** (`±1`, no Ace–King wrap).
- **Stock (`0`) & Waste (`1`):** 24 cards; Draw 1 to Waste with 2 redeals (3 passes total).

---

## 3. Eatscript Implementation Mapping

Defined in [games/pyramid.eats](../../../games/pyramid.eats): `cheops_can_target`, `cheops_on_target`, `cheops_no_drop`, `pyramid_eval`, `pyramid_deal`, `pyramid_pick`, `pyramid_stock`, `pyr_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

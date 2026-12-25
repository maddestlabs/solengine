---
id: "double_pyramid"
name: "Double Pyramid"
aka: []
family: "Pyramid"
ancestor: "pyramid"
decks: 2
info_type: "half_open"
mechanic: "pairing"
status: "implemented"
eatscript: "../../../games/pyramid.eats"
video: null
---

# Double Pyramid

> **One-line summary:** Thomas Warfield's two-deck Pyramid — a grand 9-row, 45-card overlapping triangle cleared via sum-to-13 pairs and solo Kings, with Draw 1 and 2 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `double_pyramid` |
| **Family** | [Pyramid](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/pyramid.eats](../../../games/pyramid.eats) |
| **Play Online** | [Play Double Pyramid](https://solitaireengine.org/?game=double_pyramid) |

---

## 1. History & Lineage

Invented by Thomas Warfield, *Double Pyramid* scales classic [Pyramid](./pyramid.md) to two full decks and a nine-row, 45-card overlapping triangle `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Double Pyramid (`3..47`):** 45 cards in 9 overlapping rows; remove exposed pairs summing to **13** or click solo **Kings**.
- **Stock (`0`) & Waste (`1`):** 59 cards; Draw 1 to Waste with 2 redeals (3 passes total).

---

## 3. Eatscript Implementation Mapping

Defined in [games/pyramid.eats](../../../games/pyramid.eats): `dpyr_layout`, `dpyr_eval`, `dpyr_pick`, `dpyr_drop`, `dpyr_can_target`, `dpyr_on_target`, `dpyr_click`, `dpyr_status`, `pyramid_deal`, `pyramid_stock`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

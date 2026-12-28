---
id: "double_trigon"
name: "Double Trigon"
aka: []
family: "Klondike"
ancestor: "trigon"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Double Trigon

> **One-line summary:** Two-deck same-suit Klondike — 9-column triangle (1 to 9, 45 cards) building down in the same suit, Kings only to empty spaces, Draw 1 with unlimited redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `double_trigon` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented & seed verified)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Double Trigon](https://solitaireengine.org/?game=double_trigon) |

---

## 1. History & Lineage

*Double Trigon* expands [Trigon](./trigon.md) to two full decks and a nine-column triangle `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** 8 piles building up in suit A → K.
- **Tableau (`10..18`):** 1–9 triangle (45 cards, top face-up); build down in the **same suit**; same-suit descending runs move together; Kings only fill empty spaces.
- **Stock (`0`) & Waste (`1`):** 59 cards; Draw 1 to Waste, unlimited redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/klondike.eats](../../../games/klondike.eats): `trig2_pick`, `trig2_drop`, `trig2_te`, `etr_eval`, `k1_stock`, `etr_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (replay-verified solvable seed: `2026`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

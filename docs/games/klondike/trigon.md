---
id: "trigon"
name: "Trigon"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Trigon

> **One-line summary:** Same-suit Klondike — 1–7 triangle building down in the same suit (ordered runs move together), Kings only to empty spaces, Draw 1 with unlimited redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `trigon` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented & seed verified)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Trigon](https://solitaireengine.org/?game=trigon) |

---

## 1. History & Lineage

*Trigon* tightens [Klondike (Draw 1)](./klondike.md) from alternating-color to strict same-suit tableau building `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** 4 piles building up in suit A → K.
- **Tableau (`6..12`):** 1–7 triangle (top face-up); build down in the **same suit**; same-suit descending runs move together; Kings only fill empty spaces.
- **Stock (`0`) & Waste (`1`):** 24 cards; Draw 1 to Waste, unlimited redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/klondike.eats](../../../games/klondike.eats): `trig1_pick`, `trig1_drop`, `klondike_eval`, `k1_stock`, `klondike_on_turn_end`, `klondike_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (replay-verified solvable seed: `9`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

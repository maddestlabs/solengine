---
id: "saratoga"
name: "Saratoga"
aka: []
family: "Klondike"
ancestor: "klondike_draw_3"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Saratoga

> **One-line summary:** Open-tableau Klondike — all 28 triangle cards are dealt face-up, with Draw 3, unlimited redeals, and Kings-only empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `saratoga` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `33`)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Saratoga](https://solitaireengine.org/?game=saratoga) |

---

## 1. History & Lineage

*Saratoga* (distinct from [Saratoga Canfield](../canfield/saratoga-canfield.md)) deals [Klondike (Draw 3)](./klondike.md)'s entire 28-card tableau face-up `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** 4 piles building up in suit A → K.
- **Tableau (`6..12`):** 1–7 triangle (28 cards) dealt **all face-up**; build down alternating colors; ordered runs move together; Kings only fill empty columns.
- **Stock (`0`) & Waste (`1`):** Draw 3 to Waste, unlimited redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/klondike.eats](../../../games/klondike.eats): `srtg_pick`, `klondike_eval`, `klondike_can_drop`, `k3_stock`, `klondike_on_turn_end`, `klondike_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 33`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

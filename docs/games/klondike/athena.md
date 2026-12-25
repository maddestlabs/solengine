---
id: "athena"
name: "Athena"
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

# Athena

> **One-line summary:** Klondike variant with 7 four-card columns dealt in alternating face-down / face-up layers (D-U-D-U), Draw 1, unlimited redeals, and Kings-only empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `athena` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Athena](https://solitaireengine.org/?game=athena) |

---

## 1. History & Lineage

*Athena* reshapes [Klondike](./klondike.md)'s 28-card tableau into seven uniform four-card columns alternating face-down and face-up `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** 4 piles building up in suit A → K.
- **Tableau (`6..12`):** 7 columns × 4 cards (`D-U-D-U`); build down alternating colors; ordered face-up runs move together; Kings only fill empty columns.
- **Stock (`0`) & Waste (`1`):** 24 cards in Stock; Draw 1 to Waste, unlimited redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/klondike.eats](../../../games/klondike.eats): `athena_deal`, `srtg_pick`, `klondike_eval`, `klondike_can_drop`, `k1_stock`, `klondike_on_turn_end`, `klondike_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

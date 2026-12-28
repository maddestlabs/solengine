---
id: "minerva"
name: "Minerva"
aka: []
family: "Klondike"
ancestor: "athena"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Minerva

> **One-line summary:** Athena with an 11-card face-up Reserve — 7 four-card alternating (D-U-D-U) columns, Kings only to empty, Draw 1 with 1 redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `minerva` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `38`)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Minerva](https://solitaireengine.org/?game=minerva) |

---

## 1. History & Lineage

*Minerva* extends [Athena](./athena.md) by adding an 11-card Canfield-style Reserve pile and tightening the Stock to one redeal `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** 4 piles building up in suit A → K.
- **Tableau (`6..12`):** 7 columns × 4 cards (`D-U-D-U`); build down alternating colors; ordered face-up runs move together; Kings only fill empty columns.
- **Reserve (`13`):** 11 face-up cards; top card plays to Foundations or Tableau.
- **Stock (`0`) & Waste (`1`):** 13 cards in Stock; Draw 1 to Waste, 1 redeal (2 passes total).

---

## 3. Eatscript Implementation Mapping

Defined in [games/klondike.eats](../../../games/klondike.eats): `minv_deal`, `minv_eval`, `minv_pick`, `minv_drop`, `minv_stock`, `minv_te`, `klondike_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 38`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "roosevelt"
name: "Roosevelt"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Roosevelt

> **One-line summary:** Tight 7-column alternating-color Forty Thieves variant with 7 open columns of 4 cards, single-card movement, any card to empty spaces, Draw 1, and 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `roosevelt` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; low-win-rate solver blocker logged)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Roosevelt](https://solitaireengine.org/?game=roosevelt) |

---

## 1. History & Lineage

*Roosevelt* (distinct from 10-column [Roosevelt at San Juan](./roosevelt-at-san-juan.md)) compresses the tableau to just seven columns of four cards with alternating-color single-card building `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** 8 piles building up in suit A → K.
- **Tableau (`10..16`):** 7 open columns × 4 cards (28 cards); build down in alternating colors (single cards); any card fills empty spaces.
- **Stock (`0`) & Waste (`1`):** 76 cards; Draw 1 to Waste, 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `rsv_eval`, `rsv_pick`, `rsv_drop`, `ft_on_stock`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `placeholder` — native generic solver scanned 750 seeds with 0 wins (ultra-low natural win rate for 7×4 single-card 76-stock 0-redeal; logged in `catalog.json` `seed_notes`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

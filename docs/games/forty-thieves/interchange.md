---
id: "interchange"
name: "Interchange"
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

# Interchange

> **One-line summary:** Challenging two-deck patience with 7×7 alternating face-up/face-down columns (U-D-U-D-U-D-U), same-suit building, Kings-only empty columns, Draw 1, and 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `interchange` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; low-win-rate solver blocker logged)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Interchange](https://solitaireengine.org/?game=interchange) |

---

## 1. History & Lineage

*Interchange* pairs [Alternation](./alternation.md)'s 7×7 alternating face-up/face-down tableau with strict same-suit building and Kings-only empty columns `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** 8 piles building up in suit A → K.
- **Tableau (`10..16`):** 7 columns × 7 cards (`U-D-U-D-U-D-U`); build down in suit; same-suit descending runs move together; only Kings fill empty spaces.
- **Stock (`0`) & Waste (`1`):** 55 cards; Draw 1 to Waste, 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `intc_deal`, `intc_eval`, `intc_pick`, `intc_drop`, `ft_on_stock`, `intc_te`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `placeholder` — native generic solver scanned 750 seeds with 0 wins (notoriously <0.5% natural win rate for 7×7 alternating same-suit Kings-only 0-redeal; logged in `catalog.json` `seed_notes`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

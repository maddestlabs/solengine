---
id: "shady_lanes"
name: "Shady Lanes"
aka: []
family: "Terrace"
ancestor: "terrace"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/terrace.eats"
video: null
---

# Shady Lanes

> **One-line summary:** Compact two-deck patience — 4 tableau lanes linked to 4 auto-refilling Reserve slots, 8 alternating-color A → K foundations, Draw 1 / 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `shady_lanes` |
| **Family** | Terrace |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/terrace.eats](../../../games/terrace.eats) |
| **Play Online** | [Play Shady Lanes](https://solitaireengine.org/?game=shady_lanes) |

---

## 1. History & Lineage

*Shady Lanes* pairs four alternating-color tableau columns with four linked single-card reserve slots that automatically feed emptied columns from the waste/stock `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 96 cards face-down (draw 1 to Waste, 0 redeals).
- **Foundations (`2..9`):** 8 empty piles (build up in **alternating colors**, A → K).
- **Tableau (`10..13`):** 4 columns × 1 card each, face-up; build down in alternating colors (single cards).
- **Reserves (`14..17`):** 4 linked single-card reserves; play only to Tableau; empty column pulls from its linked reserve, and empty reserve pulls from Waste/Stock.

---

## 3. Eatscript Implementation Mapping

Defined in [games/terrace.eats](../../../games/terrace.eats): `sl_deal`, `sl_eval`, `sl_pick`, `sl_drop`, `t2_stock`, `sl_te`, `t2_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 90` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

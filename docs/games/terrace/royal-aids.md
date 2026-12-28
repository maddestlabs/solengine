---
id: "royal_aids"
name: "Royal Aids"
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

# Royal Aids

> **One-line summary:** Two-deck alternating-color patience with 8 pre-placed Aces, 4 ten-card Reserves, 2 working Tableau piles building down in alternating colors, Draw 1, and unlimited redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `royal_aids` |
| **Family** | Terrace |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/terrace.eats](../../../games/terrace.eats) |
| **Play Online** | [Play Royal Aids](https://solitaireengine.org/?game=royal_aids) |

---

## 1. History & Lineage

*Royal Aids* combines eight pre-placed alternating-color foundations with four deep 10-card reserves, two alternating-color working piles, and unlimited Stock redeals `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** All 8 Aces pre-dealt; build **UP in alternating colors** (A → K).
- **4 Reserves (`10..13`):** 10 face-up cards each (40 cards); no building; top cards play to Foundations or Working Piles.
- **2 Working Piles (`14..15`):** Start empty; build down in alternating colors (single cards; any card fills empty piles).
- **Stock (`0`) & Waste (`1`):** Remaining 56 cards in Stock; Draw 1 to Waste, unlimited redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/terrace.eats](../../../games/terrace.eats): `ra_deal`, `ra_eval`, `ra_pick`, `ra_drop`, `ra_stock`, `t2_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

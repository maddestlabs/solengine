---
id: "octagon"
name: "Octagon"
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

# Octagon

> **One-line summary:** Classic two-deck corner-tableau patience with 8 pre-placed Aces, 4 open columns of 5 building down in suit, Draw 1, and 3 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `octagon` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `21`)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Octagon](https://solitaireengine.org/?game=octagon) |

---

## 1. History & Lineage

*Octagon* arranges eight pre-seeded Ace foundations around four five-card corner tableau piles, giving players four passes through the Stock (3 redeals) to assemble all eight suits `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- <ZoneRef zones="2-9">Octagon Foundations (Z2–Z9)</ZoneRef>: All 8 Aces pre-dealt around the perimeter; build up in suit `A → K`.
- <ZoneRef zones="10-13">Corner Tableaus (Z10–Z13)</ZoneRef>: 4 corner piles × 5 face-up cards each (20 cards); build down in suit (single cards; any card fills empty piles).
- <ZoneRef zones="0,1">Central Stock & Waste (Z0, Z1)</ZoneRef>: Remaining 76 cards in the center of the octagon; Draw 1 to Waste with **3 redeals** (4 passes total).

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `octg_deal`, `octg_eval`, `octg_pick`, `octg_drop`, `octg_stock`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 21`, replay-verified by `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "eagle_wing"
name: "Eagle Wing"
aka: []
family: "Canfield"
ancestor: "canfield"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/canfield.eats"
video: null
---

# Eagle Wing

> **One-line summary:** 1-deck Canfield variant — 13 (Trunk) reserve, same suit (wrap), Draw 1, 2 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `eagle_wing` |
| **Family** | [Canfield](./README.md) |
| **Decks** | 1 (52 cards) |
| **Reserve** | 13 (Trunk) |
| **Tableau Build** | Same suit (wrap) |
| **Move Group** | Ordered same-suit |
| **Stock / Redeals** | Draw 1, 2 redeals |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats) |
| **Play Online** | [Play Eagle Wing](https://solitaireengine.org/?game=eagle_wing) |

## 1. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck (52 cards).
- <ZoneRef zones="2-5">Foundations (Z2–Z5)</ZoneRef>: 4 piles above the body; the first dealt card sets the base rank, and all 4 build **up in suit** (wrapping `K → A`).
- <ZoneRef z="14">Trunk Reserve (Z14)</ZoneRef>: 13 cards dealt to the central body; the top card automatically refills any emptied wing.
- <ZoneRef zones="6-13">Wing Columns (Z6–Z13)</ZoneRef>: 8 face-up columns sweeping outward (4 left, 4 right), each capped at **3 cards max**, built down in suit (wrapping `A → K`).
- <ZoneRef zones="0,1">Stock & Waste (Z0, Z1)</ZoneRef>: Remaining 30 cards; Draw 1 to Waste with **2 redeals** `[BVSSolitaire]`, `[Parlett1979]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find eagle_wing --write`.

## 3. References

- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

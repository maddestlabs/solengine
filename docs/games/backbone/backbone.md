---
id: "backbone"
name: "Backbone"
aka: []
family: "Backbone"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/backbone.eats"
video: null
---

# Backbone

> **One-line summary:** Two-deck patience with two slanted 11-card Backbone columns locked beneath a horizontal Cap card and 8 outward-fanning same-suit Rib piles (1 redeal).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `backbone` |
| **Family** | Backbone |
| **Decks** | 2 (104 cards) |
| **Eatscript Source** | [games/backbone.eats](../../../games/backbone.eats) |
| **Play Online** | [Play Backbone](https://solitaireengine.org/?game=backbone) |

## Formal Rules

<GameLayoutDiagram />

### Setup & Deal
- **Center Backbone & Cap (Zones `8–10`):** Deal two face-up 11-card reserve columns down the center, slanted symmetrically (`-45°` left, `+45°` right) like interlocking vertebrae (22 cards). Place a single horizontal (`90°`) **Cap / Coccyx** card (Zone `10`) bridging the bottom tips of both columns, locking them until played (23 cards total).
- **Flanking Rib Tableau (Zones `11–18`):** Deal 8 single face-up horizontal (`90°`) tableau piles flanking the Backbone — 4 on the left (Zones `11–14`, fanning leftward) and 4 on the right (Zones `15–18`, fanning rightward).
- **Bottom Rail — Foundations, Stock & Waste (Zones `0–7`, `20`, `19`):** Eight empty Foundations split evenly (4 bottom-left, 4 bottom-right) flanking the 73-card Stock (Zone `20`) and Waste pile (Zone `19`).

### Play Mechanics
- **Foundations (Zones `0–7`):** Build up in suit from Ace to King.
- **Cap / Coccyx & Backbone (Zones `10`, `8–9`):** The horizontal Cap card must be played (to a Foundation or Rib) before the exposed bottom cards of the two Backbone columns become playable. Once unlocked, the bottom card of each Backbone column may be played to any Foundation or Rib. No cards may be built onto the Backbone or Cap.
- **Rib Tableau Piles (Zones `11–18`):** Build down in suit, one card at a time. Any available card (from another Rib, Waste, Cap, or unlocked Backbone) may fill an empty Rib space.
- **Stock & Waste (Zones `20` & `19`):** Turn 1 card at a time from Stock to Waste. When the Stock is empty, you may turn the Waste back over for **1 redeal** (2 passes total).
- **Victory:** Build all 8 Foundations up in suit to King (all 104 cards).

## Solver Considerations
- **Seed Status:** `verified` (seed `14` verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

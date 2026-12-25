---
id: "braid"
name: "Braid"
aka: ["Plait"]
family: "Braid"
ancestor: null
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/braid.eats"
video: null
---

# Braid

> **One-line summary:** Two-deck patience (*Plait*) with a 20-card central Braid, 4 braid-refilled + 4 Waste-only reserve cells, and 8 wrapping foundations (2 redeals).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `braid` |
| **Family** | [Braid](./README.md) |
| **Decks** | 2 (104 cards) |
| **Eatscript Source** | [games/braid.eats](../../../games/braid.eats) |

## Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards). Also known as *Plait*, *Herring-Bone*, or *Pigtail* `[Parlett1979]`, `[BVSSolitaire]`.
- <ZoneRef zones="0-7">Foundations (Z0–Z7)</ZoneRef>: 8 flanking piles (4 left, 4 right); the first dealt card sets the base rank, and all 8 build **up in suit** (wrapping `K → A`).
- <ZoneRef z="8">Central Braid (Z8)</ZoneRef>: 20 overlapping face-up cards forming the central column; only the top card is playable.
- <ZoneRef zones="9-12">Left Reserve Cells (Z9–Z12)</ZoneRef>: 4 cells flanking the left of the Braid; automatically refill from the Braid (or Waste once empty).
- <ZoneRef zones="13-16">Right Reserve Cells (Z13–Z16)</ZoneRef>: 4 cells flanking the right of the Braid; accept Waste cards manually when empty.
- <ZoneRef zones="17,18">Stock & Waste (Z18, Z17)</ZoneRef>: Draw 1 card at a time from Stock to Waste with **2 redeals**.

## Solver Considerations
- **Seed Status:** `verified` (seed `28` verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

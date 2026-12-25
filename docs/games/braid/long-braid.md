---
id: "long_braid"
name: "Long Braid"
aka: []
family: "Braid"
ancestor: "braid"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/braid.eats"
video: null
---

# Long Braid

> **One-line summary:** Braid variant with a 24-card central Braid and 8 universal reserve cells (2 redeals).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `long_braid` |
| **Family** | [Braid](./README.md) |
| **Decks** | 2 (104 cards) |
| **Eatscript Source** | [games/braid.eats](../../../games/braid.eats) |

## Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards); relaxed variant of [Braid](./braid.md) `[BVSSolitaire]`.
- <ZoneRef zones="0-7">Foundations (Z0–Z7)</ZoneRef>: 8 flanking piles (4 left, 4 right); the first dealt card sets the base rank, building **up in suit** (wrapping `K → A`).
- <ZoneRef z="8">Central Braid (Z8)</ZoneRef>: Expanded **24-card** vertical central reserve; only the top card is playable.
- <ZoneRef zones="9-16">Universal Reserve Cells (Z9–Z16)</ZoneRef>: All 8 side cells auto-refill from the Braid/Waste and accept any exposed card when empty.
- <ZoneRef zones="17,18">Stock & Waste (Z18, Z17)</ZoneRef>: Draw 1 card at a time from Stock to Waste with **2 redeals**.

## Solver Considerations
- **Seed Status:** `verified` (seed `94` verified via `solcli`).

## References
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

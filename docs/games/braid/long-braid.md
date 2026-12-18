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

## Overview & Rules
Expands the central Braid of [Braid](./braid.md) from 20 to 24 cards and makes all 8 side reserve cells universal (all auto-refill from Braid/Waste and accept any exposed card when empty) `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (seed `94` verified via `solcli`).

## References
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

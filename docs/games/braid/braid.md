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

## Overview & Rules
Also called *Plait*, the first dealt card sets the base rank for all 8 wrapping foundations (`0..7`). Twenty cards form the central Braid (`8`), 4 left cells (`9..12`) auto-refill from Braid/Waste, and 4 right cells (`13..16`) accept Waste cards manually when empty. Draw 1 from Stock (`18`) to Waste (`17`), 2 redeals `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (seed `28` verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

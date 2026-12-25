---
id: "german_patience"
name: "German Patience"
aka: []
family: "St. Helena"
ancestor: null
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/st_helena.eats"
video: null
---

# German Patience

> **One-line summary:** 2-deck patience where 8 tableau piles ARE the foundations: build UP regardless of suit (wrapping K→A, max 13 cards each), 1 redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `german_patience` |
| **Family** | St. Helena |
| **Decks** | 2 |
| **Eatscript Source** | [games/st_helena.eats](../../../games/st_helena.eats) |

## Formal Rules

<GameLayoutDiagram />
2-deck patience where 8 tableau piles ARE the foundations: build UP regardless of suit (wrapping K→A, max 13 cards each), 1 redeal. `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

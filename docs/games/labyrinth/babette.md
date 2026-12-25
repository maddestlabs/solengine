---
id: "babette"
name: "Babette"
aka: []
family: "Labyrinth"
ancestor: "labyrinth"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/labyrinth.eats"
video: null
---

# Babette

> **One-line summary:** 2-deck *Labyrinth* cousin: 8 columns dealt in rows of 8 feeding 4 A-up and 4 K-down suit foundations (1 redeal).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `babette` |
| **Family** | Labyrinth |
| **Decks** | 2 |
| **Eatscript Source** | [games/labyrinth.eats](../../../games/labyrinth.eats) |

## Formal Rules

<GameLayoutDiagram />
2-deck *Labyrinth* cousin: 8 columns dealt in rows of 8 feeding 4 A-up and 4 K-down suit foundations (1 redeal). `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

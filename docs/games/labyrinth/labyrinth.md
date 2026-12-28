---
id: "labyrinth"
name: "Labyrinth"
aka: []
family: "Labyrinth"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/labyrinth.eats"
video: null
---

# Labyrinth

> **One-line summary:** Tarbart's 1905 blockade patience: 4 pre-placed Aces, 8 columns where both top and bottom cards are playable, empty columns auto-refill.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `labyrinth` |
| **Family** | Labyrinth |
| **Decks** | 1 |
| **Eatscript Source** | [games/labyrinth.eats](../../../games/labyrinth.eats) |

## Formal Rules

<GameLayoutDiagram />
Tarbart's 1905 blockade patience: 4 pre-placed Aces, 8 columns where both top and bottom cards are playable, empty columns auto-refill. `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "british_square"
name: "British Square"
aka: []
family: "Algerian"
ancestor: null
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/algerian.eats"
video: null
---

# British Square

> **One-line summary:** 2-deck switchback patience: 4 foundations build A→K→K→A in suit (26 cards each); 4×4 grid builds up or down in suit (direction locked).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `british_square` |
| **Family** | Algerian |
| **Decks** | 2 |
| **Eatscript Source** | [games/algerian.eats](../../../games/algerian.eats) |

## Formal Rules

<GameLayoutDiagram />
2-deck switchback patience: 4 foundations build A→K→K→A in suit (26 cards each); 4×4 grid builds up or down in suit (direction locked). `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

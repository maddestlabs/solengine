---
id: "faerie_queen"
name: "Faerie Queen"
aka: ["Spenser's Faerie Queen"]
family: "Salic Law"
ancestor: "salic_law"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/salic_law.eats"
video: null
---

# Faerie Queen

> **One-line summary:** *Salic Law* cousin where Queens stay in play, 8 foundations build A→Q regardless of suit, and columns build down regardless of suit.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `faerie_queen` |
| **Family** | Salic Law |
| **Decks** | 2 |
| **Eatscript Source** | [games/salic_law.eats](../../../games/salic_law.eats) |

## Formal Rules

<GameLayoutDiagram />
*Salic Law* cousin where Queens stay in play, 8 foundations build A→Q regardless of suit, and columns build down regardless of suit. `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

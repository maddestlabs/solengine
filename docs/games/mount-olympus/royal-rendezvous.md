---
id: "royal_rendezvous"
name: "Royal Rendezvous"
aka: ["Royal Appointment"]
family: "Mount Olympus"
ancestor: null
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/mount_olympus.eats"
video: null
---

# Royal Rendezvous

> **One-line summary:** 2-deck patience: 16 foundations (4 A→Q +1, 4 solo Kings, 4 A→K +2, 4 2→Q +2 in suit) fed by 16 auto-refilling reserves.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `royal_rendezvous` |
| **Family** | Mount Olympus |
| **Decks** | 2 |
| **Eatscript Source** | [games/mount_olympus.eats](../../../games/mount_olympus.eats) |

## Formal Rules

<GameLayoutDiagram />
2-deck patience: 16 foundations (4 A→Q +1, 4 solo Kings, 4 A→K +2, 4 2→Q +2 in suit) fed by 16 auto-refilling reserves. `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

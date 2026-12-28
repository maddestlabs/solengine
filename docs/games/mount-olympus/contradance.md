---
id: "contradance"
name: "Contradance"
aka: ["Cotillion", "Round Dance"]
family: "Mount Olympus"
ancestor: null
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/mount_olympus.eats"
video: null
---

# Contradance

> **One-line summary:** 2-deck *Cotillion*: 8 pre-placed 5s build down (5→K) and 8 Sixes build up (6→Q) in suit so Kings face Queens (1 redeal).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `contradance` |
| **Family** | Mount Olympus |
| **Decks** | 2 |
| **Eatscript Source** | [games/mount_olympus.eats](../../../games/mount_olympus.eats) |

## Formal Rules

<GameLayoutDiagram />
2-deck *Cotillion*: 8 pre-placed 5s build down (5→K) and 8 Sixes build up (6→Q) in suit so Kings face Queens (1 redeal). `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

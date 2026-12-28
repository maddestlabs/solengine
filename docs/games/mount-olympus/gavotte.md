---
id: "gavotte"
name: "Gavotte"
aka: []
family: "Mount Olympus"
ancestor: null
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/mount_olympus.eats"
video: null
---

# Gavotte

> **One-line summary:** 2-deck interval-2 patience: four 10s and four Jacks build up +2 in suit mod 13, fed by 8 alternating-color rails (1 redeal).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `gavotte` |
| **Family** | Mount Olympus |
| **Decks** | 2 |
| **Eatscript Source** | [games/mount_olympus.eats](../../../games/mount_olympus.eats) |

## Formal Rules

<GameLayoutDiagram />
2-deck interval-2 patience: four 10s and four Jacks build up +2 in suit mod 13, fed by 8 alternating-color rails (1 redeal). `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

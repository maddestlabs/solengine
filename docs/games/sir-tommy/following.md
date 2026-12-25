---
id: "following"
name: "Following"
aka: []
family: "Sir Tommy"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Following

> **One-line summary:** Cyclic-suit patience: foundations (up) and 6 tableau columns (down, ordered runs) follow the strict H→C→D→S→H suit cycle (1 redeal).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `following` |
| **Family** | Sir Tommy |
| **Decks** | 1 |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |

## Formal Rules

<GameLayoutDiagram />
Cyclic-suit patience: foundations (up) and 6 tableau columns (down, ordered runs) follow the strict H→C→D→S→H suit cycle (1 redeal). `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

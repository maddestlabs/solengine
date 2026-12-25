---
id: "tableau"
name: "Tableau"
aka: []
family: "Beleaguered Castle"
ancestor: null
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/beleaguered_castle.eats"
video: null
---

# Tableau

> **One-line summary:** Open 2-deck patience: 16 columns (eight of 7, eight of 6) built down by suit with movable runs; any card fills empty spaces.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `tableau` |
| **Family** | Beleaguered Castle |
| **Decks** | 2 |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |

## Formal Rules

<GameLayoutDiagram />
Open 2-deck patience: 16 columns (eight of 7, eight of 6) built down by suit with movable runs; any card fills empty spaces. `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

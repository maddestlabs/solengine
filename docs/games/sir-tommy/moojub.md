---
id: "moojub"
name: "Moojub"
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

# Moojub

> **One-line summary:** Morehead & Mott-Smith (1950): 4 dynamic wrapping suit foundations fed by 4 row-dealt reserve piles with unlimited non-shuffled redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `moojub` |
| **Family** | Sir Tommy |
| **Decks** | 1 |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |

## Formal Rules

<GameLayoutDiagram />
Morehead & Mott-Smith (1950): 4 dynamic wrapping suit foundations (K→A) fed by 4 row-dealt reserve piles. Note: SolEngine adopts unlimited non-shuffled redeals (gathering piles 4→1 back into stock when exhausted) for playability until a full pass makes no progress. `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

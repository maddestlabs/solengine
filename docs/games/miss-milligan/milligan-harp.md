---
id: "milligan_harp"
name: "Milligan Harp"
aka: []
family: "Miss Milligan"
ancestor: "miss_milligan"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/miss_milligan.eats"
video: null
---

# Milligan Harp

> **One-line summary:** Two-deck Miss Milligan × Harp hybrid: 8 columns dealt 1..8 (tops face-up), any card/run fills spaces, row-dealt Stock, and Weaving pocket.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `milligan_harp` |
| **Family** | [Miss Milligan](./README.md) |
| **Decks** | 2 (104 cards) |
| **Eatscript Source** | [games/miss_milligan.eats](../../../games/miss_milligan.eats) |

## Formal Rules

<GameLayoutDiagram />
Combines [Miss Milligan](./miss-milligan.md)'s row-dealt Stock and Weaving pocket with Harp's triangular 1..8 tableau deal (`[1,2,3,4,5,6,7,8]`, tops face-up) and relaxed empty-column fill (any card or ordered run) `[Parlett1979]`.

## Solver Considerations
- **Seed Status:** `verified` (seed `17` verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

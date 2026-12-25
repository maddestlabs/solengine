---
id: "little_milligan"
name: "Little Milligan"
aka: []
family: "Miss Milligan"
ancestor: "miss_milligan"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/miss_milligan.eats"
video: null
---

# Little Milligan

> **One-line summary:** Single-deck Miss Milligan with 7 open columns, row-dealt Stock, Kings-only spaces, and an end-game Weaving pocket.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `little_milligan` |
| **Family** | [Miss Milligan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Eatscript Source** | [games/miss_milligan.eats](../../../games/miss_milligan.eats) |

## Formal Rules

<GameLayoutDiagram />
Single-deck version of [Miss Milligan](./miss-milligan.md): 7 columns start with 1 face-up card each, build down in alternating colors, move ordered runs, Kings only to empty spaces `[WolterSolitaire]`. Once Stock (`0`) is empty, the Weaving pocket (`13`) unlocks.

## Solver Considerations
- **Seed Status:** `verified` (seed `29` verified via `solcli`).

## References
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

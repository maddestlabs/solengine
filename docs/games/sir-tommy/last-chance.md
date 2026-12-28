---
id: "last_chance"
name: "Last Chance"
aka: []
family: "Sir Tommy"
ancestor: "lady_betty"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Last Chance

> **One-line summary:** *Lady Betty* variant with 7 waste piles and 1 face-down 'Last Chance' reserve card revealed when Stock empties.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `last_chance` |
| **Family** | Sir Tommy |
| **Decks** | 1 |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |

## Formal Rules

<GameLayoutDiagram />
Variant of *Lady Betty* `[BVSSolitaire]`. Build 4 foundations up by suit (`A → K`) using 7 waste piles (`6..12`) and a single face-down reserve card (`13`) that automatically flips face-up once Stock (`0`) is exhausted. No redeals.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

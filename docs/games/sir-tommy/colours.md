---
id: "colours"
name: "Colours"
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

# Colours

> **One-line summary:** *Lady Betty* cousin built up by color (wrapping K→A) from red 2, black 3, red 4, and black 5 across 6 waste piles.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `colours` |
| **Family** | Sir Tommy |
| **Decks** | 1 |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |

## Formal Rules

<GameLayoutDiagram />
Related to *Lady Betty* `[BVSSolitaire]`. Four foundations start with Red 2, Black 3, Red 4, and Black 5 and build up **by color** (wrapping `K → A`) to 13 cards each. Draw 1 card at a time and park on any of 6 waste piles (`6..11`). No redeals.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

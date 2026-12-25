---
id: "puss_in_the_corner"
name: "Puss in the Corner"
aka: ["Puss in Corner"]
family: "Sir Tommy"
ancestor: "sir_tommy"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Puss in the Corner

> **One-line summary:** *Sir Tommy* variant with 4 pre-placed Aces built up by color, 4 waste piles, and 1 redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `puss_in_the_corner` |
| **Family** | Sir Tommy |
| **Decks** | 1 |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |

## Formal Rules

<GameLayoutDiagram />
All 4 Aces start on the foundations (`2..5`) and build up **by color** (red on red, black on black) to King `[Parlett1979]`. Draw 1 card at a time and play to a foundation or park on any of the 4 waste piles (`6..9`). One non-shuffled redeal is allowed.

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

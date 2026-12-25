---
id: "kings_in_the_corners"
name: "Kings in the Corners"
aka: ["Kings Corner Patience"]
family: "Four Seasons"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/four_seasons.eats"
video: null
---

# Kings in the Corners

> **One-line summary:** 4×4 grid royal-placement puzzle: seat Kings in corners, Queens on top/bottom edges, Jacks on side edges, and clear solo 10s / sum-to-10 pairs when the grid fills.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `kings_in_the_corners` |
| **Family** | [Four Seasons](./README.md) |
| **Decks** | 1 (52 cards) |
| **Eatscript Source** | [games/four_seasons.eats](../../../games/four_seasons.eats) |

## Formal Rules

<GameLayoutDiagram />
Draw cards one by one into the active slot (`17`) and place them onto empty slots in the 4×4 grid (`1..16`): Kings only in corners, Queens only in top/bottom middles, Jacks only in left/right middles, and `A–10` anywhere `[GoodsolPGS]`. Whenever the grid is full (or Stock is empty), clear solo `10`s and `A–9` pairs summing to `10` into Discard (`0`).

## Solver Considerations
- **Seed Status:** `not_applicable` (`supports_solver: false` — two-phase royal placement + pairing puzzle).

## References
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

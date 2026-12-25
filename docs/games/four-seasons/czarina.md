---
id: "czarina"
name: "Czarina"
aka: ["Czarina Patience"]
family: "Four Seasons"
ancestor: "four_seasons"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/four_seasons.eats"
video: null
---

# Czarina

> **One-line summary:** Automatic-refill variant of *Four Seasons* where empty cross spaces are immediately filled from the Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `czarina` |
| **Family** | [Four Seasons](./README.md) |
| **Decks** | 1 (52 cards) |
| **Eatscript Source** | [games/four_seasons.eats](../../../games/four_seasons.eats) |

## Formal Rules

<GameLayoutDiagram />
Published by Mary Whitmore Jones in 1898 as a variation of *Four Seasons* `[Jones1888]`, `[Parlett1979]`, **Czarina** uses the same 3×3 cross-and-corners layout: 5 cross piles (`4..8`) built down regardless of suit (wrapping K on A, single cards only) and 4 corner foundations (`0..3`) built up by suit from the 6th card's base rank (wrapping K → A). Unlike *Four Seasons*, any empty cross pile is **automatically** refilled from Stock (`10`) while cards remain (shifting tactical space management toward luck). Draw 1 to Waste (`9`), 0 redeals.

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[Jones1888]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

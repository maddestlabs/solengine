---
id: "eight_cards"
name: "Eight Cards"
aka: ["Acht Karten"]
family: "Simple Addition"
ancestor: "elevens"
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/simple_addition.eats"
video: null
---

# Eight Cards

> **One-line summary:** German patience (*Acht Karten*): clear pairs summing to 11 and matching court pairs from an 8-card tableau.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `eight_cards` |
| **Family** | Simple Addition |
| **Decks** | 1 |
| **Eatscript Source** | [games/simple_addition.eats](../../../games/simple_addition.eats) |

## Formal Rules

<GameLayoutDiagram />
Deals 8 face-up cards in a 4×2 grid (`1..8`) `[Parlett1979]`. Remove pairs summing to 11 (`A+10` through `5+6`) and matching-rank court pairs (`J+J`, `Q+Q`, `K+K`). Empty slots automatically refill from Stock (`9`).

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

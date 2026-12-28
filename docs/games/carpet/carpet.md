---
id: "carpet"
name: "Carpet"
aka: ["Carpet Solitaire"]
family: "Carpet"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/carpet.eats"
video: null
---

# Carpet

> **One-line summary:** Single-deck 5×4 carpet grid with 4 pre-seeded Ace-up foundations; gaps immediately refill from Waste or Stock (no redeals).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `carpet` |
| **Family** | [Carpet](./README.md) |
| **Decks** | 1 (52 cards) |
| **Eatscript Source** | [games/carpet.eats](../../../games/carpet.eats) |

## Formal Rules

<GameLayoutDiagram />
Remove the 4 Aces to start Foundations (`0..3`), deal 20 face-up cards into a 5×4 carpet (`4..23`), and draw 1 card at a time from Stock (`25`) to Waste (`24`) with no redeals `[Parlett1979]`. Empty carpet spaces immediately refill from the top of Waste (or Stock if Waste is empty).

## Solver Considerations
- **Seed Status:** `verified` (seed `2026` verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

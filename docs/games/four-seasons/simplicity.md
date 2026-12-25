---
id: "simplicity"
name: "Simplicity"
aka: []
family: "Four Seasons"
ancestor: "four_seasons"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/four_seasons.eats"
video: null
---

# Simplicity

> **One-line summary:** Forgiving 12-column *Four Seasons* variant with alternating-color wrapping builds and movable sequences.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `simplicity` |
| **Family** | [Four Seasons](./README.md) |
| **Decks** | 1 (52 cards) |
| **Eatscript Source** | [games/four_seasons.eats](../../../games/four_seasons.eats) |

## Formal Rules

<GameLayoutDiagram />
**Simplicity** expands the *Four Seasons* tableau to 12 single-card columns (`6..17`) `[BVSSolitaire]`, `[GoodsolPGS]`. The first card dealt to Foundation `2` sets the base rank for all 4 foundations (`2..5`), which build up by suit (wrapping K → A). Tableau columns build down in **alternating colors** (wrapping K on A); valid alternating sequences may be moved together, and any card or sequence fills an empty column. Draw 1 from Stock (`0`) to Waste (`1`), 0 redeals.

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

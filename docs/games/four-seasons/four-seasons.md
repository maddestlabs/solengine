---
id: "four_seasons"
name: "Four Seasons"
aka: ["Corners", "Corner Card", "Vanishing Cross"]
family: "Four Seasons"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/four_seasons.eats"
video: null
---

# Four Seasons

> **One-line summary:** Classic 5-card cross builder with 4 wrapping corner foundations anchored by a dynamic dealt base rank (no redeals).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `four_seasons` |
| **Family** | [Four Seasons](./README.md) |
| **Decks** | 1 (52 cards) |
| **Eatscript Source** | [games/four_seasons.eats](../../../games/four_seasons.eats) |

## Formal Rules

<GameLayoutDiagram />
Also known as *Corners* and *Corner Card*, deal 5 face-up cards in a cross (`4..8`) and a 6th card to the upper-left corner (`0`) setting the base rank for all 4 corner foundations `[Parlett1979]`, `[MoreheadMottSmith1949]`. Foundations build **up by suit** (wrapping K → A); cross piles build **down regardless of suit** (wrapping K on A), single cards only, any card fills an empty cross pile. Draw 1 from Stock (`10`) to Waste (`9`), 0 redeals.

## Solver Considerations
- **Seed Status:** `verified` (seed `65` verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[MoreheadMottSmith1949]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "six_by_six"
name: "Six By Six"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Six By Six

> **One-line summary:** Single-deck *Forty Thieves* variant with 6 open columns of 6 cards and movable same-suit runs.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `six_by_six` |
| **Family** | Forty Thieves |
| **Decks** | 1 |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |

## Formal Rules

<GameLayoutDiagram />
Deals 36 face-up cards into 6 columns of 6 (`6..11`) `[BVSSolitaire]`, `[Parlett1979]`. Build down by suit and move valid same-suit runs together; any card fills empty columns. Draw 1 from the remaining 16-card Stock (`0`) to Waste (`1`), 0 redeals.

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

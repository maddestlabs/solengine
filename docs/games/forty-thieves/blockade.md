---
id: "blockade"
name: "Blockade"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Blockade

> **One-line summary:** Two-deck *Forty Thieves* variant with 12 columns, movable same-suit runs, auto-refill, and row dealing.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `blockade` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |

## Formal Rules

<GameLayoutDiagram />
**Blockade** deals 1 face-up card onto each of 12 tableau columns (`10..21`) with 8 empty suit-up foundations (`2..9`) `[MoreheadMottSmith1949]`, `[Parlett1979]`. Build down by suit and move single cards or valid same-suit descending runs together. Empty columns immediately auto-refill from Stock (`0`) while cards remain (afterward any card or run may fill them). Clicking Stock deals 1 face-up card onto every tableau column (0 redeals).

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[MoreheadMottSmith1949]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

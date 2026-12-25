---
id: "seven_devils"
name: "Seven Devils"
aka: []
family: "Canfield"
ancestor: null
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/canfield.eats"
video: null
---

# Seven Devils

> **One-line summary:** Tough 2-deck patience with 7 Klondike columns and a 7-card 'Devils' reserve that plays only to foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `seven_devils` |
| **Family** | Canfield |
| **Decks** | 2 |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats) |

## Formal Rules

<GameLayoutDiagram />
Deals 7 Klondike-style columns (`1..7`, top face-up) plus a 7-card face-up 'Devils' reserve (`17`) `[MoreheadMottSmith1949]`, `[Parlett1979]`. Build 8 foundations up by suit (`A → K`). Tableau builds down in alternating colors (single cards, any card fills empty columns). The top of the Devils reserve plays **only** to foundations. Draw 1, 0 redeals.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[MoreheadMottSmith1949]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "betsy_ross"
name: "Betsy Ross"
aka: ["Musical Patience", "Quadruple Alliance", "Plus Belle"]
family: "Calculation"
ancestor: "calculation"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/calculation.eats"
video: null
---

# Betsy Ross

> **One-line summary:** Single-waste *Calculation* variant (also *Musical Patience*): build +1, +2, +3, +4 mod 13 to King with 2 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `betsy_ross` |
| **Family** | Calculation |
| **Decks** | 1 |
| **Eatscript Source** | [games/calculation.eats](../../../games/calculation.eats) |

## Formal Rules

<GameLayoutDiagram />
Also known as *Musical Patience* or *Quadruple Alliance* `[MoreheadMottSmith1949]`, `[Parlett1979]`. Pre-seed foundations `2..5` with `A-2`, `2-4`, `3-6`, `4-8` (8 cards); build up regardless of suit by `+1`, `+2`, `+3`, and `+4` mod 13 until each reaches King. Draw 1 to a single Waste pile (`1`), **2 redeals**.

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[MoreheadMottSmith1949]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

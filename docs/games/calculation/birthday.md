---
id: "birthday"
name: "Birthday"
aka: ["Der Geburtstag"]
family: "Calculation"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/calculation.eats"
video: null
---

# Birthday

> **One-line summary:** German patience (*Der Geburtstag*): 4 suit foundations seeded with 2, 10, 6, 7 build up by suit wrapping K→A across 4 waste piles (2 redeals).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `birthday` |
| **Family** | Calculation |
| **Decks** | 1 |
| **Eatscript Source** | [games/calculation.eats](../../../games/calculation.eats) |

## Formal Rules

<GameLayoutDiagram />
German patience (*Der Geburtstag*): 4 suit foundations seeded with 2, 10, 6, 7 build up by suit wrapping K→A across 4 waste piles (2 redeals). `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

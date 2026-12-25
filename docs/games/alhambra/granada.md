---
id: "granada"
name: "Granada"
aka: []
family: "Alhambra"
ancestor: "alhambra"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/alhambra.eats"
video: null
---

# Granada

> **One-line summary:** Forgiving variant of *Alhambra* allowing ±1 wrapping suit builds on the 8 reserve piles as well as the Waste (2 redeals).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `granada` |
| **Family** | Alhambra |
| **Decks** | 2 |
| **Eatscript Source** | [games/alhambra.eats](../../../games/alhambra.eats) |

## Formal Rules

<GameLayoutDiagram />
A 2-deck variant of *Alhambra* `[Parlett1979]`, `[BVSSolitaire]`. Four Aces build up and four Kings build down in suit from 8 four-card reserve piles (`8..15`) and Waste (`16`). Unlike base *Alhambra*, reserve tops may also build `±1` in suit (wrapping `K ↔ A`) onto other non-empty reserve piles. Draw 1, 2 redeals.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

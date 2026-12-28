---
id: "grandmothers_patience"
name: "Grandmother's Patience"
aka: ["Grandmamma's Patience"]
family: "Sir Tommy"
ancestor: "grandfathers_patience"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Grandmother's Patience

> **One-line summary:** 22 tableau piles (max 2 cards each) + 4 free cells feeding 4 down-from-base and 4 up-from-(base+1) wrapping suit foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `grandmothers_patience` |
| **Family** | Sir Tommy |
| **Decks** | 2 |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |

## Formal Rules

<GameLayoutDiagram />
22 tableau piles (max 2 cards each) + 4 free cells feeding 4 down-from-base and 4 up-from-(base+1) wrapping suit foundations. `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

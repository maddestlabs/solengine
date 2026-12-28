---
id: "precedence"
name: "Precedence"
aka: ["Order of Precedence", "Panama"]
family: "Mount Olympus"
ancestor: null
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/mount_olympus.eats"
video: null
---

# Precedence

> **One-line summary:** Unlock 8 suitless foundations strictly in order (K, Q, J, 10, 9, 8, 7, 6) and build each down wrapping A→K to 13 cards (2 redeals).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `precedence` |
| **Family** | Mount Olympus |
| **Decks** | 2 |
| **Eatscript Source** | [games/mount_olympus.eats](../../../games/mount_olympus.eats) |

## Formal Rules

<GameLayoutDiagram />
Unlock 8 suitless foundations strictly in order (K, Q, J, 10, 9, 8, 7, 6) and build each down wrapping A→K to 13 cards (2 redeals). `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "tournament"
name: "Tournament"
aka: ["Marechal Saxe"]
family: "Nivernaise"
ancestor: "nivernaise"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/nivernaise.eats"
video: null
---

# Tournament

> **One-line summary:** Morehead & Mott-Smith's refinement of *Nivernaise* guaranteeing at least one Ace or King in the initial 8 reserve cells (2 redeals).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `tournament` |
| **Family** | Nivernaise |
| **Decks** | 2 |
| **Eatscript Source** | [games/nivernaise.eats](../../../games/nivernaise.eats) |

## Formal Rules

<GameLayoutDiagram />
Morehead & Mott-Smith's refinement of *Nivernaise* guaranteeing at least one Ace or King in the initial 8 reserve cells (2 redeals). `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

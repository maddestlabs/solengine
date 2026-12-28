---
id: "glencoe"
name: "Glencoe"
aka: []
family: "Salic Law"
ancestor: "intrigue"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/salic_law.eats"
video: null
---

# Glencoe

> **One-line summary:** *Intrigue* variant: 8 Queens head the columns; 5s and 6s start foundations above a matching-suit Queen (staying inside the columns if dealt before that Queen) and build down 5→K / up 6→J regardless of suit.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `glencoe` |
| **Family** | Salic Law |
| **Decks** | 2 |
| **Eatscript Source** | [games/salic_law.eats](../../../games/salic_law.eats) |

## Formal Rules

<GameLayoutDiagram />
Authentic *Glencoe* (*Salic Law* / *Intrigue* family): 8 Queens head the 8 tableau columns. Whenever a 5 or 6 is dealt while a Queen of its matching suit is already on the table, it starts the foundation directly above that Queen; otherwise it stays in the tableau column. Once started, Fives build down 5-4-3-2-A-K and Sixes build up 6-7-8-9-10-J **regardless of suit**. `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

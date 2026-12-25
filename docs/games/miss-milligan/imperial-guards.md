---
id: "imperial_guards"
name: "Imperial Guards"
aka: []
family: "Miss Milligan"
ancestor: "miss_milligan"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/miss_milligan.eats"
video: null
---

# Imperial Guards

> **One-line summary:** *Miss Milligan* without the weaving pocket, allowing any card or run to fill empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `imperial_guards` |
| **Family** | Miss Milligan |
| **Decks** | 2 |
| **Eatscript Source** | [games/miss_milligan.eats](../../../games/miss_milligan.eats) |

## Formal Rules

<GameLayoutDiagram />
Derived from *Miss Milligan* `[GoodsolPGS]`. Eight open columns (`10..17`) build down in alternating colors with movable ordered runs; any card or valid run may fill an empty column. Stock (`0`) deals 1 card onto each of the 8 columns (0 redeals).

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

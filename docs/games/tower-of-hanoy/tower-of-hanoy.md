---
id: "tower_of_hanoy"
name: "Tower of Hanoy"
aka: ["Tower of Pisa"]
family: "Tower of Hanoy"
ancestor: null
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/tower_of_hanoy.eats"
video: null
---

# Tower of Hanoy

> **One-line summary:** Classic 9-card Tower of Hanoi puzzle (also *Tower of Pisa*): sort A–9 of Spades into a single 9→A stack across 3 piles.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `tower_of_hanoy` |
| **Family** | Tower of Hanoy |
| **Decks** | 1 |
| **Eatscript Source** | [games/tower_of_hanoy.eats](../../../games/tower_of_hanoy.eats) |

## Formal Rules

<GameLayoutDiagram />
Uses only Ace through 9 of Spades dealt into 3 face-up piles of 3 (`1..3`; other 43 cards set aside) `[Parlett1979]`. Move single top cards onto an empty pile or any strictly higher-ranked card until one pile holds `9, 8, 7, 6, 5, 4, 3, 2, A`.

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

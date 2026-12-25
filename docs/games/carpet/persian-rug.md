---
id: "persian_rug"
name: "Persian Rug"
aka: []
family: "Carpet"
ancestor: "indian_carpet"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/carpet.eats"
video: null
---

# Persian Rug

> **One-line summary:** Open variant of Indian Carpet trading the Stock/Waste for 8 open 4-card reserve piles built ±1 by suit.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `persian_rug` |
| **Family** | [Carpet](./README.md) |
| **Decks** | 2 (104 cards) |
| **Eatscript Source** | [games/carpet.eats](../../../games/carpet.eats) |

## Formal Rules

<GameLayoutDiagram />
Pre-seed 4 Aces and 4 Kings, deal 64 cards into the 8×8 woven rug (`8..71`), and deal the remaining 32 cards into 8 open reserve piles of 4 (`72..79`) `[GoodsolPGS]`. Build ±1 by suit on reserves; any free card fills an empty reserve.

## Solver Considerations
- **Seed Status:** `verified` (seed `2026` verified via `solcli`).

## References
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

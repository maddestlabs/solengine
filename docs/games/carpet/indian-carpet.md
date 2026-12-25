---
id: "indian_carpet"
name: "Indian Carpet"
aka: ["Japanese Rug"]
family: "Carpet"
ancestor: null
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/carpet.eats"
video: null
---

# Indian Carpet

> **One-line summary:** Two-deck 8×8 woven quilt patience; free cards with an unobstructed short edge play to 8 foundations (4 Ace-up / 4 King-down) or ±1 by suit onto Waste (2 redeals).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `indian_carpet` |
| **Family** | [Carpet](./README.md) |
| **Decks** | 2 (104 cards) |
| **Eatscript Source** | [games/carpet.eats](../../../games/carpet.eats) |

## Formal Rules

<GameLayoutDiagram />
Pre-seed 4 Aces (up by suit) and 4 Kings (down by suit), deal 64 cards into an alternating vertical/horizontal 8×8 weave (`8..71`), and keep 32 cards in Stock (`73`) with 1 redeal `[Parlett1979]`, `[SolitaireForever2]`. A quilt card is playable when at least one of its two short edges is free.

## Solver Considerations
- **Seed Status:** `verified` (seed `37` verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).

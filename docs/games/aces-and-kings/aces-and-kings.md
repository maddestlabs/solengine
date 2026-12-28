---
id: "aces_and_kings"
name: "Aces and Kings"
aka: []
family: "Aces and Kings"
ancestor: null
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/aces_and_kings.eats"
video: null
---

# Aces and Kings

> **One-line summary:** Two-deck dual suitless foundation builder with two 13-card reserves, four single-card tableau slots, and cross-foundation transfers.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `aces_and_kings` |
| **Family** | Aces and Kings |
| **Decks** | 2 (104 cards) |
| **Eatscript Source** | [games/aces_and_kings.eats](../../../games/aces_and_kings.eats) |

## Formal Rules

<GameLayoutDiagram />
Created by Thomas Warfield for *Pretty Good Solitaire* `[GoodsolPGS]`, `[BVSSolitaire]`, **Aces and Kings** features 8 suitless foundations: 4 building up (`A → K`, `2..5`) and 4 building down (`K → A`, `6..9`). Top cards may be transferred freely between Up and Down foundations when ranks match. Two 13-card reserves (`10..11`) and 4 single-card tableau slots (`12..15`, no stacking, refilled manually from Waste) feed the foundations. Draw 1 from Stock (`0`) to Waste (`1`), 0 redeals.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

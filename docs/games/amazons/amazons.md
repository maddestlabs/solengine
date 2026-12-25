---
id: "amazons"
name: "Amazons"
aka: ["Amazon Solitaire"]
family: "Amazons"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/amazons.eats"
video: null
---

# Amazons

> **One-line summary:** Stripped 28-card patience (A, 7–Q): build 4 suit foundations A-7-8-9-10-J-Q with unlimited redeals; Queens play from anywhere.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `amazons` |
| **Family** | Amazons |
| **Decks** | 1 |
| **Eatscript Source** | [games/amazons.eats](../../../games/amazons.eats) |

## Formal Rules

<GameLayoutDiagram />
Uses a stripped 28-card pack (`2..6` and `K` removed into `4`) `[Parlett1979]`, `[BVSSolitaire]`. Build 4 suit foundations (`0..3`) in order `A, 7, 8, 9, 10, J, Q`. Deal 1 card onto each of 4 reserve piles (`5..8`); top cards play to foundations (Queens may be played even when buried). Unlimited non-shuffled redeals.

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

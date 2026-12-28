---
id: "frustration"
name: "Frustration"
aka: []
family: "Hit or Miss"
ancestor: "hit_or_miss"
decks: 1
info_type: "hidden"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/hit_or_miss.eats"
video: null
---

# Frustration

> **One-line summary:** Pure-luck inverse of *Hit or Miss* — deal all 52 cards against a repeating A–K count without a single match (~1.623% win rate).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `frustration` |
| **Family** | [Hit or Miss](./README.md) |
| **Decks** | 1 (52 cards) |
| **Eatscript Source** | [games/hit_or_miss.eats](../../../games/hit_or_miss.eats) |

## Formal Rules

<GameLayoutDiagram />
An early 20th-century Eastern European patience game famous in combinatorics as a 4-suit derangement problem `[Parlett1979]`. Click Stock (`2`) to turn 1 card at a time while counting `A` through `K` four consecutive times. Every non-matching card moves to the safe pile (`0`); a single match moves to `1` and ends the game in defeat. The exact win probability (computed via rook polynomials and inclusion-exclusion) is approximately **1.6233%** (about 1 in 62).

## Solver Considerations
- **Seed Status:** `not_applicable` (pure-luck, zero-branching game; `supports_solver: false`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

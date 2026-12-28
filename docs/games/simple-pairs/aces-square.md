---
id: "aces_square"
name: "Aces Square"
aka: ["Miner Solitaire"]
family: "Simple Pairs"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/simple_pairs.eats"
video: null
---

# Aces Square

> **One-line summary:** Clear pairs of same-suit non-Ace cards sharing a row or column in a 4×4 grid until only the four Aces remain.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `aces_square` |
| **Family** | [Simple Pairs](./README.md) |
| **Decks** | 1 (52 cards) |
| **Eatscript Source** | [games/simple_pairs.eats](../../../games/simple_pairs.eats) |

## Formal Rules

<GameLayoutDiagram />
Also known as **Miner Solitaire**, **Aces Square** deals 16 face-up cards into a 4×4 grid (`1..16`) `[GoodsolPGS]`. Pair and discard any two **non-Ace** cards of the **same suit** that lie in the **same row or column**. Empty grid slots immediately auto-refill from Stock (`17`). Aces cannot be discarded; win by clearing all 48 other cards to Discard (`0`).

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

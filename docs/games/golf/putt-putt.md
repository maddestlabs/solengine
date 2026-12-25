---
id: "putt_putt"
name: "Putt Putt"
aka: ["Hole in One"]
family: "Golf"
ancestor: "golf"
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/golf.eats"
video: null
---

# Putt Putt

> **One-line summary:** Classic 7×5 Golf Solitaire with King-to-Ace wrapping enabled (`Hole in One`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `putt_putt` |
| **Family** | [Golf](./README.md) |
| **Decks** | 1 (52 cards) |
| **Eatscript Source** | [games/golf.eats](../../../games/golf.eats) |

## Formal Rules

<GameLayoutDiagram />
Plays identically to [Golf](./golf.md) (7 columns of 5 face-up cards, 1 starter Foundation card, 16-card Stock), except **wrapping is allowed** (`A` plays on `K` and `K` plays on `A`) `[WolterSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (seed `29` verified via `solcli`).

## References
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

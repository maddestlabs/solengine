---
id: "maze"
name: "Maze"
aka: ["Maze Solitaire"]
family: "Gaps"
ancestor: "gaps"
decks: 1
info_type: "open"
mechanic: "sequence"
status: "implemented"
eatscript: "../../../games/gaps.eats"
video: null
---

# Maze

> **One-line summary:** Open 6×9 cyclic gap-sliding puzzle with Kings removed; arrange 48 cards into four Ace-to-Queen suit runs with no redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `maze` |
| **Family** | [Gaps](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Eatscript Source** | [games/gaps.eats](../../../games/gaps.eats) |
| **Play Online** | [Play Maze](https://solitaireengine.org/?game=maze) |

## 1. Formal Rules

<GameLayoutDiagram />
Deal 52 cards face-up into a 6×9 grid (`8, 8, 9, 9, 9, 9`, leaving the final slot of rows 1 and 2 empty) and discard all 4 Kings into Zone `0`, creating 6 initial gaps across the 54-slot track `[BVSSolitaire]`, `[SolitaireForever2]`.

- The 54 slots wrap continuously left-to-right, top-to-bottom (slot 54 connects back to slot 1).
- Fill any empty gap with a card that is **+1 same suit** of its left neighbor, **−1 same suit** of its right neighbor (not left of an Ace), or **any Ace** immediately to the right of a Queen.
- **Victory:** Ignoring the 6 gaps, the 48 remaining cards form four complete `A..Q` same-suit sequences in cyclic order.

## 2. Solver Considerations

- **Seed Status:** `verified` (seed `49` verified via `solcli`).

## 3. References

- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).

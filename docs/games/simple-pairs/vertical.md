---
id: "vertical"
name: "Vertical"
aka: []
family: "Simple Pairs"
ancestor: "nestor"
decks: 1
info_type: "open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/simple_pairs.eats"
video: null
---

# Vertical

> **One-line summary:** Open Nestor variant with 7 columns of 6 cards (no duplicate ranks per column) and a 10-card Reserve.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `vertical` |
| **Family** | [Simple Pairs](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Eatscript Source** | [games/simple_pairs.eats](../../../games/simple_pairs.eats) |
| **Play Online** | [Play Vertical](https://solitaireengine.org/?game=vertical) |

## 1. Formal Rules

<GameLayoutDiagram />
**Vertical** trades one tableau column of [Nestor](./nestor.md) for six extra reserve slots: 42 cards are dealt face-up into 7 columns of 6 (`11..17`, rectified so no column contains duplicate ranks) and the remaining 10 cards sit face-up in the Reserve (`0..9`) `[BVSSolitaire]`. Pair any two exposed cards of equal rank into Discard (`10`) until all 52 cards are cleared.

## 2. Solver Considerations

- **Seed Status:** `verified` (seed `29` verified via `solcli`).

## 3. References

- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

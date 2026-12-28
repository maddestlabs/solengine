---
id: "decade"
name: "Decade"
aka: ["Ten-Twenty-Thirty"]
family: "Simple Pairs"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/simple_pairs.eats"
video: null
---

# Decade

> **One-line summary:** Deal cards into a single line and discard any contiguous span of 2 or more cards summing to `10`, `20`, or `30` (`J/Q/K = 10`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `decade` |
| **Family** | [Simple Pairs](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Eatscript Source** | [games/simple_pairs.eats](../../../games/simple_pairs.eats) |
| **Play Online** | [Play Decade](https://solitaireengine.org/?game=decade) |

## 1. Formal Rules

<GameLayoutDiagram />
Also known as *Ten-Twenty-Thirty*, **Decade** deals cards face-up one at a time from Stock (`53`) into a continuous row (`1..52`) `[Parlett1979]`, `[SolitaireForever2]`. Spot cards count at face value (`A=1..10=10`) and face cards (`J, Q, K`) each count as `10`. Click the first and last card of any adjacent span of 2 or more cards (or drag one onto the other) whose total equals `10`, `20`, or `30` to discard the span into Zone `0` and compact the remaining line leftward.

## 2. Solver Considerations

- **Seed Status:** `not_applicable` (`supports_solver: false` — variable-length contiguous span selection).

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).

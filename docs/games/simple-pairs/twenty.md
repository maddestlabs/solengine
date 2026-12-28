---
id: "twenty"
name: "Twenty"
aka: ["Twenty Solitaire"]
family: "Simple Pairs"
ancestor: null
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/simple_pairs.eats"
video: null
---

# Twenty

> **One-line summary:** Double-deck 20-pile builder with 4 Ace-up and 4 King-down foundations and auto-refilling reserve piles.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `twenty` |
| **Family** | [Simple Pairs](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Eatscript Source** | [games/simple_pairs.eats](../../../games/simple_pairs.eats) |
| **Play Online** | [Play Twenty](https://solitaireengine.org/?game=twenty) |

## 1. Formal Rules

<GameLayoutDiagram />
Extract one Ace and one King of each suit into 8 Foundations (`0..3` built **up** by suit, `4..7` built **down** by suit), deal 1 face-up card to each of 20 reserve piles (`8..27`), and leave 76 cards in Stock (`28`) `[BVSSolitaire]`, `[WolterSolitaire]`.

- No building is allowed on the 20 reserve piles; only top cards play to Foundations.
- While Stock is non-empty, empty reserve piles auto-refill from Stock; once Stock is empty, any exposed top card may move into an empty reserve pile.
- Clicking Stock deals 1 face-up card onto each of the 20 reserve piles (no redeals).

## 2. Solver Considerations

- **Seed Status:** `verified` (seed `20` verified via `solcli`).

## 3. References

- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

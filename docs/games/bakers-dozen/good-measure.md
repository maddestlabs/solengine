---
id: "good_measure"
name: "Good Measure"
aka: []
family: "Baker's Dozen"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/bakers_dozen.eats"
video: null
---

# Good Measure

> **One-line summary:** 1-deck Baker's Dozen variant (`good_measure`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `good_measure` |
| **Family** | Baker's Dozen |
| **Decks** | 1 (52 cards) |
| **Information Model** | open |
| **Eatscript Source** | [games/bakers_dozen.eats](../../../games/bakers_dozen.eats) |
| **Play Online** | [Play Good Measure](https://solitaireengine.org/?game=good_measure) |

## 1. Formal Rules

<GameLayoutDiagram />
10 open columns of 5, first 2 Aces pre-placed on Foundations, Kings sunk to bottom, empty spaces cannot be filled `[BVSSolitaire]`, `[GoodsolPGS]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find good_measure --write`.

## 3. References

- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

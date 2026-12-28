---
id: "strategy"
name: "Strategy"
aka: []
family: "Sir Tommy"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Strategy

> **One-line summary:** 1-deck Sir Tommy variant (`strategy`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `strategy` |
| **Family** | Sir Tommy |
| **Decks** | 1 (52 cards) |
| **Information Model** | half_open |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Strategy](https://solitaireengine.org/?game=strategy) |

## 1. Formal Rules

<GameLayoutDiagram />
Deal all 52 cards into 8 waste piles before building the 4 suit-up Foundations A→K `[Parlett1979]`, `[MoreheadMottSmith1949]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find strategy --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[MoreheadMottSmith1949]` — See [REFERENCES.md](../REFERENCES.md).

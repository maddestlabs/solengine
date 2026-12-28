---
id: "wildflower"
name: "Wildflower"
aka: []
family: "Flower Garden"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/flower_garden.eats"
video: null
---

# Wildflower

> **One-line summary:** 1-deck Flower Garden variant (`wildflower`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `wildflower` |
| **Family** | Flower Garden |
| **Decks** | 1 (52 cards) |
| **Information Model** | open |
| **Eatscript Source** | [games/flower_garden.eats](../../../games/flower_garden.eats) |
| **Play Online** | [Play Wildflower](https://solitaireengine.org/?game=wildflower) |

## 1. Formal Rules

<GameLayoutDiagram />
Flower Garden allowing same-suit descending sequences to move together as a unit `[Parlett1979]`, `[GoodsolPGS]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find wildflower --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

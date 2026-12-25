---
id: "brigade"
name: "Brigade"
aka: []
family: "Flower Garden"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/flower_garden.eats"
video: null
---

# Brigade

> **One-line summary:** 1-deck Flower Garden variant (`brigade`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `brigade` |
| **Family** | Flower Garden |
| **Decks** | 1 (52 cards) |
| **Information Model** | open |
| **Eatscript Source** | [games/flower_garden.eats](../../../games/flower_garden.eats) |
| **Play Online** | [Play Brigade](https://solitaireengine.org/?game=brigade) |

## 1. Formal Rules

<GameLayoutDiagram />
Flower Garden with 4 Aces pre-placed, 7 open columns of 5 (35), and a 13-card reserve `[Parlett1979]`, `[MoreheadMottSmith1949]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find brigade --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[MoreheadMottSmith1949]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "stalactites"
name: "Stalactites"
aka: []
family: "FreeCell"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
video: null
---

# Stalactites

> **One-line summary:** 1-deck FreeCell variant (`stalactites`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `stalactites` |
| **Family** | FreeCell |
| **Decks** | 1 (52 cards) |
| **Information Model** | open |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Stalactites](https://solitaireengine.org/?game=stalactites) |

## 1. Formal Rules

<GameLayoutDiagram />
4 starter cards seed suitless wrapping Foundations (13 cards each); 8 open columns of 6 with no tableau building and 2 free cells `[BVSSolitaire]`, `[Parlett1979]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find stalactites --write`.

## 3. References

- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

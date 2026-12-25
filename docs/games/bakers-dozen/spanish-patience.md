---
id: "spanish_patience"
name: "Spanish Patience"
aka: []
family: "Baker's Dozen"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/bakers_dozen.eats"
video: null
---

# Spanish Patience

> **One-line summary:** 1-deck Baker's Dozen variant (`spanish_patience`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `spanish_patience` |
| **Family** | Baker's Dozen |
| **Decks** | 1 (52 cards) |
| **Information Model** | open |
| **Eatscript Source** | [games/bakers_dozen.eats](../../../games/bakers_dozen.eats) |
| **Play Online** | [Play Spanish Patience](https://solitaireengine.org/?game=spanish_patience) |

## 1. Formal Rules

<GameLayoutDiagram />
Baker's Dozen where empty spaces may be filled with any card `[BVSSolitaire]`, `[Parlett1979]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find spanish_patience --write`.

## 3. References

- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

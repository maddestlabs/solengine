---
id: "castles_in_spain"
name: "Castles in Spain"
aka: []
family: "Baker's Dozen"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/bakers_dozen.eats"
video: null
---

# Castles in Spain

> **One-line summary:** 1-deck Baker's Dozen variant (`castles_in_spain`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `castles_in_spain` |
| **Family** | Baker's Dozen |
| **Decks** | 1 (52 cards) |
| **Information Model** | open |
| **Eatscript Source** | [games/bakers_dozen.eats](../../../games/bakers_dozen.eats) |
| **Play Online** | [Play Castles in Spain](https://solitaireengine.org/?game=castles_in_spain) |

## 1. Formal Rules

<GameLayoutDiagram />
Baker's Dozen built down in alternating colors with any card filling empty spaces `[BVSSolitaire]`, `[SolitaireForever2]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find castles_in_spain --write`.

## 3. References

- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).

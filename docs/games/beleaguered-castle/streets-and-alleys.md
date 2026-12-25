---
id: "streets_and_alleys"
name: "Streets and Alleys"
aka: []
family: "Beleaguered Castle"
ancestor: "beleaguered_castle"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/beleaguered_castle.eats"
video: null
---

# Streets and Alleys

> **One-line summary:** Single-deck Castle-family puzzle — 7×4, 6×4 (Aces shuffled in), any suit down, single card.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `streets_and_alleys` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | open |
| **Deal** | 7×4, 6×4 (Aces shuffled in) |
| **Tableau Build** | Any suit down |
| **Move Group** | Single card |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Streets and Alleys](https://solitaireengine.org/?game=streets_and_alleys) |

## 1. Formal Rules

<GameLayoutDiagram />
Stricter Beleaguered Castle with all 4 Aces shuffled into the tableau `[Dick1883]`, `[Parlett1979]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find streets_and_alleys --write`.

## 3. References

- `[Dick1883]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

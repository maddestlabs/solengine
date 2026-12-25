---
id: "fortress"
name: "Fortress"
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

# Fortress

> **One-line summary:** Single-deck Castle-family puzzle — 6×2, 5×8 (52 open), same suit up or down, single card.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `fortress` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | open |
| **Deal** | 6×2, 5×8 (52 open) |
| **Tableau Build** | Same suit up or down |
| **Move Group** | Single card |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Fortress](https://solitaireengine.org/?game=fortress) |

## 1. Formal Rules

<GameLayoutDiagram />
10 open columns built **up or down in the same suit** (no wrapping), single-card moves `[Dick1883]`, `[Parlett1979]`, `[BVSSolitaire]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find fortress --write`.

## 3. References

- `[Dick1883]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

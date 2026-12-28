---
id: "super_flower_garden"
name: "Super Flower Garden"
aka: []
family: "Fan"
ancestor: "la_belle_lucie"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
video: null
---

# Super Flower Garden

> **One-line summary:** 1-deck Fan variant — 17×3 + 1×1 (18 fans), any suit down.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `super_flower_garden` |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Deal** | 17×3 + 1×1 (18 fans) |
| **Build Rule** | Any suit down |
| **Move Group** | Single |
| **Redeals** | 2 |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Super Flower Garden](https://solitaireengine.org/?game=super_flower_garden) |

## 1. Formal Rules

<GameLayoutDiagram />
Forgiving La Belle Lucie building down regardless of suit `[SolitaireForever2]`, `[GoodsolPGS]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find super_flower_garden --write`.

## 3. References

- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

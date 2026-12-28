---
id: "house_in_the_woods"
name: "House in the Woods"
aka: []
family: "Fan"
ancestor: "la_belle_lucie"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
video: null
---

# House in the Woods

> **One-line summary:** 2-deck Fan variant — 34×3 + 1×2 (35 fans), same suit up or down.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `house_in_the_woods` |
| **Family** | [Fan](./README.md) |
| **Decks** | 2 (104 cards) |
| **Deal** | 34×3 + 1×2 (35 fans) |
| **Build Rule** | Same suit up or down |
| **Move Group** | Single |
| **Redeals** | 0 |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play House in the Woods](https://solitaireengine.org/?game=house_in_the_woods) |

## 1. Formal Rules

<GameLayoutDiagram />
Two-deck (104-card) open fan patience with 35 fans built up or down in suit `[BVSSolitaire]`, `[Parlett1979]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find house_in_the_woods --write`.

## 3. References

- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

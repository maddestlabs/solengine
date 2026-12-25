---
id: "house_on_the_hill"
name: "House on the Hill"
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

# House on the Hill

> **One-line summary:** 2-deck Fan variant — 34×3 + 1×2 (35 fans), same suit up or down; dual fnd (4 up, 4 down).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `house_on_the_hill` |
| **Family** | [Fan](./README.md) |
| **Decks** | 2 (104 cards) |
| **Deal** | 34×3 + 1×2 (35 fans) |
| **Build Rule** | Same suit up or down; dual Fnd (4 up, 4 down) |
| **Move Group** | Single |
| **Redeals** | 0 |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play House on the Hill](https://solitaireengine.org/?game=house_on_the_hill) |

## 1. Formal Rules

<GameLayoutDiagram />
Dual-foundation twin of House in the Woods: 4 Foundations build up (A→K) and 4 build down (K→A) in suit `[SolitaireForever2]`, `[BVSSolitaire]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find house_on_the_hill --write`.

## 3. References

- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

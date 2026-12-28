---
id: "trefoil"
name: "Trefoil"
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

# Trefoil

> **One-line summary:** 1-deck Fan variant — 16 × 3 (4 Aces pre-placed), same suit down.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `trefoil` |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Deal** | 16 × 3 (4 Aces pre-placed) |
| **Build Rule** | Same suit down |
| **Move Group** | Single (+1 merci) |
| **Redeals** | 2 |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Trefoil](https://solitaireengine.org/?game=trefoil) |

## 1. Formal Rules

<GameLayoutDiagram />
La Belle Lucie with all 4 Aces pre-placed on Foundations, 2 redeals in 3s, and 1 *merci* draw `[Parlett1979]`, `[GoodsolPGS]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find trefoil --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

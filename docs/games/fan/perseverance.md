---
id: "perseverance"
name: "Perseverance"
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

# Perseverance

> **One-line summary:** 1-deck Fan variant — 12 × 4 (4 Aces pre-placed), same suit down.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `perseverance` |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Deal** | 12 × 4 (4 Aces pre-placed) |
| **Build Rule** | Same suit down |
| **Move Group** | Ordered same-suit |
| **Redeals** | 2 (ordered) |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Perseverance](https://solitaireengine.org/?game=perseverance) |

## 1. Formal Rules

<GameLayoutDiagram />
Cousin of Cruel allowing same-suit sequence moves and 2 unshuffled redeals in 4s `[Parlett1979]`, `[WolterSolitaire]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find perseverance --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

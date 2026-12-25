---
id: "three_shuffles_and_a_draw"
name: "Three Shuffles and a Draw"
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

# Three Shuffles and a Draw

> **One-line summary:** 1-deck Fan variant — 17×3 + 1×1 (18 fans), same suit down.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `three_shuffles_and_a_draw` |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Deal** | 17×3 + 1×1 (18 fans) |
| **Build Rule** | Same suit down |
| **Move Group** | Single (+1 merci) |
| **Redeals** | 2 |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Three Shuffles and a Draw](https://solitaireengine.org/?game=three_shuffles_and_a_draw) |

## 1. Formal Rules

<GameLayoutDiagram />
La Belle Lucie with the *merci* (draw) rule: click any buried card once per game to lift it to the top of its fan `[Parlett1979]`, `[GoodsolPGS]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find three_shuffles_and_a_draw --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

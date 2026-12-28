---
id: "fifteens"
name: "Fifteens"
aka: []
family: "Simple Addition"
ancestor: "elevens"
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/simple_addition.eats"
video: null
---

# Fifteens

> **One-line summary:** 4×4 grid + Stock (36) — Any A–9 subset summing to 15 (click-select); 10/J/Q/K quartets.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `fifteens` |
| **Family** | [Simple Addition](./README.md) |
| **Deal** | 4×4 grid + Stock (36) |
| **Clearing Rule** | Any A–9 subset summing to 15 (click-select); 10/J/Q/K quartets |
| **Seed Status** | `not_applicable` |
| **Eatscript Source** | [games/simple_addition.eats](../../../games/simple_addition.eats) |
| **Play Online** | [Play Fifteens](https://solitaireengine.org/?game=fifteens) |

## 1. Formal Rules

<GameLayoutDiagram />
4×4 grid addition game `[WolterSolitaire]`, `[SolitaireForever2]`. Uses click-to-toggle `SEL` tags so any 2–5+ card subset summing to 15 auto-clears.

## 2. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).

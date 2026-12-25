---
id: "frog"
name: "Frog"
aka: ["Le Crapaud", "Toad"]
family: "Sir Tommy"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Frog

> **One-line summary:** 2-deck Sir Tommy variant (`frog`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `frog` |
| **Family** | Sir Tommy |
| **Decks** | 2 (104 cards) |
| **Information Model** | half_open |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Frog](https://solitaireengine.org/?game=frog) |

## 1. Formal Rules

<GameLayoutDiagram />
Also called *Le Crapaud* or *Toad*; 2 decks, 13-card open Frog reserve (Aces dealt here start on the Foundations), 5 waste piles, and 8 rank-up Foundations built Ace to King regardless of suit `[Parlett1979]`, `[SolitaireForever2]`.

## 2. Solver Considerations

- **Seed Status:** `verified` (seed `42` verified via `solcli`).

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).

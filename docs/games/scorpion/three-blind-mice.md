---
id: "three_blind_mice"
name: "Three Blind Mice"
aka: []
family: "Scorpion"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/scorpion.eats"
video: null
---

# Three Blind Mice

> **One-line summary:** 1-deck Scorpion variant (`three_blind_mice`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `three_blind_mice` |
| **Family** | Scorpion |
| **Decks** | 1 (52 cards) |
| **Information Model** | half_open |
| **Eatscript Source** | [games/scorpion.eats](../../../games/scorpion.eats) |
| **Play Online** | [Play Three Blind Mice](https://solitaireengine.org/?game=three_blind_mice) |

## 1. Formal Rules

<GameLayoutDiagram />
10-column Scorpion variant: first 7 columns are 5 face-up, last 3 have 3 face-down cards under 2 face-up; 2 leftover reserve cards in Stock `[BVSSolitaire]`, `[SolitaireForever2]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find three_blind_mice --write`.

## 3. References

- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).

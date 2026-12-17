---
id: "bristol"
name: "Bristol"
aka: []
family: "Fan"
ancestor: "la_belle_lucie"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
video: null
---

# Bristol

> **One-line summary:** 1-deck Fan variant — 8 fans of 3 + 3 reserves (Stock 25), any suit down; foundations any suit up.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `bristol` |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Deal** | 8 fans of 3 + 3 reserves (Stock 25) |
| **Build Rule** | Any suit down; Foundations any suit up |
| **Move Group** | Single |
| **Redeals** | 0 |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Bristol](https://solitaireengine.org/?game=bristol) |

## 1. Overview & Rules

Classic 1-deck fan game where both Foundations (up) and fans/reserves (down) ignore suit; deal 3 at a time from Stock onto the 3 reserve piles `[BVSSolitaire]`, `[Parlett1979]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find bristol --write`.

## 3. References

- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

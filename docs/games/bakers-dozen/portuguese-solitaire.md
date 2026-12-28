---
id: "portuguese_solitaire"
name: "Portuguese Solitaire"
aka: []
family: "Baker's Dozen"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/bakers_dozen.eats"
video: null
---

# Portuguese Solitaire

> **One-line summary:** 1-deck Baker's Dozen variant (`portuguese_solitaire`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `portuguese_solitaire` |
| **Family** | Baker's Dozen |
| **Decks** | 1 (52 cards) |
| **Information Model** | open |
| **Eatscript Source** | [games/bakers_dozen.eats](../../../games/bakers_dozen.eats) |
| **Play Online** | [Play Portuguese Solitaire](https://solitaireengine.org/?game=portuguese_solitaire) |

## 1. Formal Rules

<GameLayoutDiagram />
Baker's Dozen where Kings remain where dealt (not sunk) and only Kings fill empty spaces `[WolterSolitaire]`, `[Parlett1979]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find portuguese_solitaire --write`.

## 3. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

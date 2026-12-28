---
id: "bisley"
name: "Bisley"
aka: []
family: "Bisley"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/bisley.eats"
video: null
---

# Bisley

> **One-line summary:** 1-deck Bisley variant (`bisley`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `bisley` |
| **Family** | Bisley |
| **Decks** | 1 (52 cards) |
| **Information Model** | open |
| **Eatscript Source** | [games/bisley.eats](../../../games/bisley.eats) |
| **Play Online** | [Play Bisley](https://solitaireengine.org/?game=bisley) |

## 1. Formal Rules

<GameLayoutDiagram />
Classic English dual-foundation patience: 4 Aces build up and 4 Kings build down in suit across 13 open columns (3×4, 4×9) `[Parlett1979]`, `[BVSSolitaire]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find bisley --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

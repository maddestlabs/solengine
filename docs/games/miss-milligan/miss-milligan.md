---
id: "miss_milligan"
name: "Miss Milligan"
aka: []
family: "Miss Milligan"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/miss_milligan.eats"
video: null
---

# Miss Milligan

> **One-line summary:** 2-deck Miss Milligan variant (`miss_milligan`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `miss_milligan` |
| **Family** | Miss Milligan |
| **Decks** | 2 (104 cards) |
| **Information Model** | half_open |
| **Eatscript Source** | [games/miss_milligan.eats](../../../games/miss_milligan.eats) |
| **Play Online** | [Play Miss Milligan](https://solitaireengine.org/?game=miss_milligan) |

## 1. Formal Rules

<GameLayoutDiagram />
Classic 2-deck patience with 8 open columns dealt 8 at a time and a temporary **weaving pocket** unlocked once the Stock is empty `[Parlett1979]`, `[SolitaireForever2]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find miss_milligan --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).

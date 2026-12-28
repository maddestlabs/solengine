---
id: "australian_patience"
name: "Australian Patience"
aka: []
family: "Yukon"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
video: null
---

# Australian Patience

> **One-line summary:** 1-deck Yukon variant (`australian_patience`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `australian_patience` |
| **Family** | Yukon |
| **Decks** | 1 (52 cards) |
| **Information Model** | half_open |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Australian Patience](https://solitaireengine.org/?game=australian_patience) |

## 1. Formal Rules

<GameLayoutDiagram />
Klondike-Yukon hybrid: 7 open columns of 4 plus a 24-card Stock (Draw 1, 0 redeals); down in suit; free-pick stacks; Kings only to empty `[Parlett1979]`, `[GoodsolPGS]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find australian_patience --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

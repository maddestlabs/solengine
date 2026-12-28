---
id: "alaska"
name: "Alaska"
aka: []
family: "Yukon"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
video: null
---

# Alaska

> **One-line summary:** 1-deck Yukon variant (`alaska`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `alaska` |
| **Family** | Yukon |
| **Decks** | 1 (52 cards) |
| **Information Model** | half_open |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Alaska](https://solitaireengine.org/?game=alaska) |

## 1. Formal Rules

<GameLayoutDiagram />
Yukon variant building up OR down in the same suit; free-pick stacks; Kings only to empty spaces `[Parlett1979]`, `[GoodsolPGS]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find alaska --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

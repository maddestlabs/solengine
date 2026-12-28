---
id: "shamrocks"
name: "Shamrocks"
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

# Shamrocks

> **One-line summary:** 1-deck Fan variant — 17×3 + 1×1 (18 fans), any suit up or down (max 3/fan).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `shamrocks` |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Deal** | 17×3 + 1×1 (18 fans) |
| **Build Rule** | Any suit up or down (max 3/fan) |
| **Move Group** | Single |
| **Redeals** | 0 |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Shamrocks](https://solitaireengine.org/?game=shamrocks) |

## 1. Formal Rules

<GameLayoutDiagram />
Open fan patience allowing building up or down regardless of suit, capped at **3 cards per fan** `[Parlett1979]`, `[GoodsolPGS]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find shamrocks --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

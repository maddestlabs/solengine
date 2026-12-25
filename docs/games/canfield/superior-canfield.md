---
id: "superior_canfield"
name: "Superior Canfield"
aka: []
family: "Canfield"
ancestor: "canfield"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/canfield.eats"
video: null
---

# Superior Canfield

> **One-line summary:** 1-deck Canfield variant — 13 (all face-up) reserve, alt-color (wrap), Draw 3, Unlimited redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `superior_canfield` |
| **Family** | [Canfield](./README.md) |
| **Decks** | 1 (52 cards) |
| **Reserve** | 13 (all face-up) |
| **Tableau Build** | Alt-color (wrap) |
| **Move Group** | Whole column |
| **Stock / Redeals** | Draw 3, Unlimited redeals |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats) |
| **Play Online** | [Play Superior Canfield](https://solitaireengine.org/?game=superior_canfield) |

## 1. Formal Rules

<GameLayoutDiagram />
Identical to Canfield, except all 13 Reserve cards start face-up for full planning visibility `[GoodsolPGS]`, `[Parlett1979]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find superior_canfield --write`.

## 3. References

- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

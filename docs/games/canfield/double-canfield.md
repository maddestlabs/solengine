---
id: "double_canfield"
name: "Double Canfield"
aka: []
family: "Canfield"
ancestor: "canfield"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/canfield.eats"
video: null
---

# Double Canfield

> **One-line summary:** 2-deck Canfield variant — 13 reserve, alt-color (wrap), Draw 3, Unlimited redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `double_canfield` |
| **Family** | [Canfield](./README.md) |
| **Decks** | 2 (104 cards) |
| **Reserve** | 13 |
| **Tableau Build** | Alt-color (wrap) |
| **Move Group** | Whole column |
| **Stock / Redeals** | Draw 3, Unlimited redeals |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats) |
| **Play Online** | [Play Double Canfield](https://solitaireengine.org/?game=double_canfield) |

## 1. Formal Rules

<GameLayoutDiagram />
Two-deck (104-card) Canfield with 8 wrapping Foundations, 5 tableau columns, 13-card reserve, Draw 3, unlimited redeals `[SolitaireForever2]`, `[WolterSolitaire]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find double_canfield --write`.

## 3. References

- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "eagle_wing"
name: "Eagle Wing"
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

# Eagle Wing

> **One-line summary:** 1-deck Canfield variant — 13 (Trunk) reserve, same suit (wrap), Draw 1, 2 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `eagle_wing` |
| **Family** | [Canfield](./README.md) |
| **Decks** | 1 (52 cards) |
| **Reserve** | 13 (Trunk) |
| **Tableau Build** | Same suit (wrap) |
| **Move Group** | Ordered same-suit |
| **Stock / Redeals** | Draw 1, 2 redeals |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats) |
| **Play Online** | [Play Eagle Wing](https://solitaireengine.org/?game=eagle_wing) |

## 1. Overview & Rules

13-card Trunk reserve feeding 8 Wing columns (capped at **3 cards per wing**), built down in suit (wrapping), Draw 1, 2 redeals `[BVSSolitaire]`, `[Parlett1979]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find eagle_wing --write`.

## 3. References

- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

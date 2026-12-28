---
id: "chameleon"
name: "Chameleon"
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

# Chameleon

> **One-line summary:** 1-deck Canfield variant — 12 reserve, any suit (wrap), Draw 1, 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `chameleon` |
| **Family** | [Canfield](./README.md) |
| **Decks** | 1 (52 cards) |
| **Reserve** | 12 |
| **Tableau Build** | Any suit (wrap) |
| **Move Group** | Ordered |
| **Stock / Redeals** | Draw 1, 0 redeals |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats) |
| **Play Online** | [Play Chameleon](https://solitaireengine.org/?game=chameleon) |

## 1. Formal Rules

<GameLayoutDiagram />
Compact 3-column, 12-card-reserve Canfield variant built down regardless of suit (wrapping), Draw 1, 0 redeals `[BVSSolitaire]`, `[SolitaireForever2]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find chameleon --write`.

## 3. References

- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "american_toad"
name: "American Toad"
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

# American Toad

> **One-line summary:** 2-deck Canfield variant — 20 reserve, same suit (wrap), Draw 1, 1 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `american_toad` |
| **Family** | [Canfield](./README.md) |
| **Decks** | 2 (104 cards) |
| **Reserve** | 20 |
| **Tableau Build** | Same suit (wrap) |
| **Move Group** | Ordered same-suit |
| **Stock / Redeals** | Draw 1, 1 redeals |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats) |
| **Play Online** | [Play American Toad](https://solitaireengine.org/?game=american_toad) |

## 1. Formal Rules

<GameLayoutDiagram />
Two-deck Canfield cousin with a 20-card reserve and 8 tableau columns built down in suit (wrapping), Draw 1, 1 redeal `[BVSSolitaire]`, `[SolitaireForever2]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find american_toad --write`.

## 3. References

- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).

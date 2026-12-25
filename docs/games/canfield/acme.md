---
id: "acme"
name: "Acme"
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

# Acme

> **One-line summary:** 1-deck Canfield variant — 13 reserve, same suit, Draw 1, 1 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `acme` |
| **Family** | [Canfield](./README.md) |
| **Decks** | 1 (52 cards) |
| **Reserve** | 13 |
| **Tableau Build** | Same suit |
| **Move Group** | Single card |
| **Stock / Redeals** | Draw 1, 1 redeals |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats) |
| **Play Online** | [Play Acme](https://solitaireengine.org/?game=acme) |

## 1. Formal Rules

<GameLayoutDiagram />
Canfield variant pre-placing all 4 Aces on Foundations; 4 tableau columns built down in suit (single card), Draw 1, 1 redeal `[BVSSolitaire]`, `[GoodsolPGS]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find acme --write`.

## 3. References

- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

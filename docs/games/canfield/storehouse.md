---
id: "storehouse"
name: "Storehouse"
aka: ["The Reserve"]
family: "Canfield"
ancestor: "canfield"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/canfield.eats"
video: null
---

# Storehouse

> **One-line summary:** 1-deck Canfield variant — 13 reserve, same suit (wrap), Draw 1, 2 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `storehouse` |
| **Family** | [Canfield](./README.md) |
| **Decks** | 1 (52 cards) |
| **Reserve** | 13 |
| **Tableau Build** | Same suit (wrap) |
| **Move Group** | Ordered same-suit |
| **Stock / Redeals** | Draw 1, 2 redeals |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats) |
| **Play Online** | [Play Storehouse](https://solitaireengine.org/?game=storehouse) |

## 1. Formal Rules

<GameLayoutDiagram />
Also known as *The Reserve* (or *Thirteen Up*); pre-places all 4 Twos on Foundations (wrapping K→A, ending on Aces), Draw 1, 2 redeals `[Parlett1979]`, `[BVSSolitaire]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find storehouse --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

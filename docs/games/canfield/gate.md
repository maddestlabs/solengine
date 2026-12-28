---
id: "gate"
name: "Gate"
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

# Gate

> **One-line summary:** 1-deck Canfield variant — 2 × 5 posts (open) reserve, alt-color, Draw 1, 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `gate` |
| **Family** | [Canfield](./README.md) |
| **Decks** | 1 (52 cards) |
| **Reserve** | 2 × 5 posts (open) |
| **Tableau Build** | Alt-color |
| **Move Group** | Ordered alt-color |
| **Stock / Redeals** | Draw 1, 0 redeals |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats) |
| **Play Online** | [Play Gate](https://solitaireengine.org/?game=gate) |

## 1. Formal Rules

<GameLayoutDiagram />
Two 5-card open Gate Posts flanking 8 tableau Rails built down in alternating colors; empty rails auto-fill from the posts; Draw 1, 0 redeals `[Parlett1979]`, `[GoodsolPGS]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find gate --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

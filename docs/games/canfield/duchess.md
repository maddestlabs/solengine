---
id: "duchess"
name: "Duchess"
aka: ["Glenwood"]
family: "Canfield"
ancestor: "canfield"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/canfield.eats"
video: null
---

# Duchess

> **One-line summary:** 1-deck Canfield variant — 4 × 3 fans (open) reserve, alt-color (wrap), Draw 1, 1 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `duchess` |
| **Family** | [Canfield](./README.md) |
| **Inventor(s)** | Albert H. Morehead & Geoffrey Mott-Smith (1949) |
| **Decks** | 1 (52 cards) |
| **Reserve** | 4 × 3 fans (open) |
| **Tableau Build** | Alt-color (wrap) |
| **Move Group** | Ordered alt-color |
| **Stock / Redeals** | Draw 1, 1 redeals |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats) |
| **Play Online** | [Play Duchess](https://solitaireengine.org/?game=duchess) |

## 1. Formal Rules

<GameLayoutDiagram />
Also called *Glenwood*; 4 face-up reserve fans of 3 cards. The player picks any exposed reserve card to start the first Foundation and set the wrapping base rank `[Parlett1979]`, `[GoodsolPGS]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find duchess --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

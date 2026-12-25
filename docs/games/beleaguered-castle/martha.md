---
id: "martha"
name: "Martha"
aka: []
family: "Beleaguered Castle"
ancestor: "beleaguered_castle"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/beleaguered_castle.eats"
video: null
---

# Martha

> **One-line summary:** Single-deck Castle-family puzzle — 12 × 4 (down/up/down/up, 4 Aces), alt-color down, ordered runs *(single to empty)*.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `martha` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | half_open |
| **Deal** | 12 × 4 (down/up/down/up, 4 Aces) |
| **Tableau Build** | Alt-color down |
| **Move Group** | Ordered runs *(single to empty)* |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Martha](https://solitaireengine.org/?game=martha) |

## 1. Formal Rules

<GameLayoutDiagram />
12 columns of 4 alternating face-down/face-up with 4 Aces pre-placed; empty columns accept only a **single card** `[Parlett1979]`, `[MoreheadMottSmith1949]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find martha --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[MoreheadMottSmith1949]` — See [REFERENCES.md](../REFERENCES.md).

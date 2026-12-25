---
id: "stonewall"
name: "Stonewall"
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

# Stonewall

> **One-line summary:** Single-deck Castle-family puzzle — 6 × 6 (down/up) + 16 open Reserve, alt-color down, ordered runs.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `stonewall` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | half_open |
| **Deal** | 6 × 6 (down/up) + 16 open Reserve |
| **Tableau Build** | Alt-color down |
| **Move Group** | Ordered runs |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Stonewall](https://solitaireengine.org/?game=stonewall) |

## 1. Formal Rules

<GameLayoutDiagram />
6 columns of 6 dealt alternating down/up plus a 16-card open reserve (like Flower Garden), built down in alternating colors `[Parlett1979]`, `[SolitaireForever2]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find stonewall --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).

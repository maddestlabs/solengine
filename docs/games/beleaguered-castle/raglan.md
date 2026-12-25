---
id: "raglan"
name: "Raglan"
aka: []
family: "Beleaguered Castle"
ancestor: "beleaguered_castle"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/beleaguered_castle.eats"
video: null
---

# Raglan

> **One-line summary:** Single-deck Castle-family puzzle — 9 cols (42) + 6 Reserve + 4 Aces, alt-color down, single card.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `raglan` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | open |
| **Deal** | 9 cols (42) + 6 Reserve + 4 Aces |
| **Tableau Build** | Alt-color down |
| **Move Group** | Single card |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Raglan](https://solitaireengine.org/?game=raglan) |

## 1. Formal Rules

<GameLayoutDiagram />
Open-board cousin of King Albert with 4 Aces pre-placed, 9 columns (`7,7,7,6,5,4,3,2,1`), and a 6-card face-up Reserve `[Parlett1979]`, `[SolitaireForever2]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find raglan --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).

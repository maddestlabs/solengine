---
id: "beleaguered_castle"
name: "Beleaguered Castle"
aka: ["Laying Siege", "Sham Battle", "Stronghold"]
family: "Beleaguered Castle"
ancestor: "beleaguered_castle"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/beleaguered_castle.eats"
video: null
---

# Beleaguered Castle

> **One-line summary:** Single-deck Castle-family puzzle — 8 × 6 (4 Aces pre-placed), any suit down, single card.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `beleaguered_castle` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | open |
| **Deal** | 8 × 6 (4 Aces pre-placed) |
| **Tableau Build** | Any suit down |
| **Move Group** | Single card |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Beleaguered Castle](https://solitaireengine.org/?game=beleaguered_castle) |

## 1. Formal Rules

<GameLayoutDiagram />
The iconic Victorian open patience: 4 Aces pre-placed, 8 open rows of 6, build down regardless of suit, single card at a time `[Cadogan1870]`, `[Dick1883]`, `[Parlett1979]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find beleaguered_castle --write`.

## 3. References

- `[Cadogan1870]` — See [REFERENCES.md](../REFERENCES.md).
- `[Dick1883]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

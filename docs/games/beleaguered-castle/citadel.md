---
id: "citadel"
name: "Citadel"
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

# Citadel

> **One-line summary:** Single-deck Castle-family puzzle — 8 × 6 (auto-play eligible during deal), any suit down, single card.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `citadel` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | open |
| **Deal** | 8 × 6 (auto-play eligible during deal) |
| **Tableau Build** | Any suit down |
| **Move Group** | Single card |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Citadel](https://solitaireengine.org/?game=citadel) |

## 1. Formal Rules

<GameLayoutDiagram />
Forgiving Beleaguered Castle: all 4 Aces start on Foundations, and any card dealt that immediately fits onto a Foundation jumps straight there `[MoreheadMottSmith1949]`, `[Parlett1979]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find citadel --write`.

## 3. References

- `[MoreheadMottSmith1949]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

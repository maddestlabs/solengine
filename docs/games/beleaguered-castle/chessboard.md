---
id: "chessboard"
name: "Chessboard"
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

# Chessboard

> **One-line summary:** Single-deck Castle-family puzzle — 6×2, 5×8 (52 open), same suit up or down (wrap), single card.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `chessboard` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | open |
| **Deal** | 6×2, 5×8 (52 open) |
| **Tableau Build** | Same suit up or down (wrap) |
| **Move Group** | Single card |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Chessboard](https://solitaireengine.org/?game=chessboard) |

## 1. Formal Rules

<GameLayoutDiagram />
Fortress with a player-chosen Foundation base rank (first card played) and wrapping K↔A in both Foundations and Tableau `[Parlett1979]`, `[GoodsolPGS]`.

## 2. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find chessboard --write`.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

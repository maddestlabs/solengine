---
id: "pyramid_golf"
name: "Pyramid Golf"
aka: ["Escalator"]
family: "Golf"
ancestor: "golf"
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/golf.eats"
video: null
---

# Pyramid Golf

> **One-line summary:** Golf's ±1 wrapping mechanic on a 7-row 28-card overlapping Pyramid (`Escalator`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `pyramid_golf` |
| **Family** | [Golf](./README.md) |
| **Decks** | 1 (52 cards) |
| **Eatscript Source** | [games/golf.eats](../../../games/golf.eats) |

## Formal Rules

<GameLayoutDiagram />
Also known as *Escalator*, deal 28 face-up cards into a 7-row overlapping pyramid (`1..28`), turn 1 starter card to Foundation (`0`), and leave 23 cards in Stock (`29`) `[WolterSolitaire]`. Play uncovered pyramid cards `±1` in rank (wrapping `K ↔ A`, regardless of suit) onto the Foundation.

## Solver Considerations
- **Seed Status:** `verified` (seed `2026` verified via `solcli`).

## References
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

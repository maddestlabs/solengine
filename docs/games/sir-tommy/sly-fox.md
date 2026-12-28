---
id: "sly_fox"
name: "Sly Fox"
aka: []
family: "Sir Tommy"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Sly Fox

> **One-line summary:** 2-deck Sir Tommy variant (`sly_fox`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `sly_fox` |
| **Family** | Sir Tommy |
| **Decks** | 2 (104 cards) |
| **Information Model** | half_open |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Sly Fox](https://solitaireengine.org/?game=sly_fox) |

## 1. Formal Rules

<GameLayoutDiagram />
2 decks, 4 Aces building up (A→K) and 4 Kings building down (K→A) in suit, fed from 20 reserve piles. Draw cards from the stock one at a time and place each onto any of the 20 reserve piles of your choice; top cards of reserve piles play to the Foundations `[Parlett1979]`, `[SolitaireForever2]`.

## 2. Solver Considerations

- **Seed Status:** `verified` (seed `2026` verified via `solcli`).

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).

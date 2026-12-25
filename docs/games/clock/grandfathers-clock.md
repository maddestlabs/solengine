---
id: "grandfathers_clock"
name: "Grandfather's Clock"
aka: []
family: "Clock"
ancestor: null
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/clock.eats"
video: null
---

# Grandfather's Clock

> **One-line summary:** Open strategic single-deck builder arranging 12 pre-seeded clock foundations upward by suit until each displays its hour rank.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `grandfathers_clock` |
| **Family** | [Clock](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Eatscript Source** | [games/clock.eats](../../../games/clock.eats) |
| **Play Online** | [Play Grandfather's Clock](https://solitaireengine.org/?game=grandfathers_clock) |

## 1. Formal Rules

<GameLayoutDiagram />
Twelve specific starter cards are pulled from a 52-card deck to form the clock face (1 o'clock clockwise to 12 o'clock: `10♥, J♠, Q♦, K♣, 2♥, 3♠, 4♦, 5♣, 6♥, 7♠, 8♦, 9♣`), and the remaining 40 cards are dealt face-up into 8 tableau columns of 5 `[Parlett1979]`, `[BVSSolitaire]`.

- **Foundations (`0..11`):** Build **up by suit**, wrapping King to Ace, stopping once each pile reaches its matching hour (`A=1..10=10, J=11, Q=12`).
- **Tableau (`12..19`):** Build **down regardless of suit** (single cards only; any card may fill an empty column).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Tableau wrapping | Non-wrapping vs. wrapping K on A | Non-wrapping (`r == tr - 1`); only foundations wrap K → A |

## 2. Solver Considerations

- **Seed Status:** `verified` (seed `5` verified via `solcli`). Open-information game with high human/solver win rate (~75%).

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "watch"
name: "Watch"
aka: ["Watch Patience"]
family: "Clock"
ancestor: "clock_patience"
decks: 1
info_type: "hidden"
mechanic: "sequence"
status: "implemented"
eatscript: "../../../games/clock.eats"
video: null
---

# Watch

> **One-line summary:** Clock Patience variant granting one grace swap with any remaining face-down card when the 4th King stalls the game.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `watch` |
| **Family** | [Clock](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Hidden |
| **Status** | `implemented` |
| **Eatscript Source** | [games/clock.eats](../../../games/clock.eats) |
| **Play Online** | [Play Watch](https://solitaireengine.org/?game=watch) |

## 1. Formal Rules

<GameLayoutDiagram />
**Watch** plays identically to [Clock Patience](./clock-patience.md) (12×4 clock ring plus 4 central cards), except that the first time the fourth King ends a chain while face-down cards remain on the table, the player may click any pile whose top card is still face-down to flip it and continue play `[Parlett1979]`.

## 2. Zone Map & Implementation

- **Zones `0..11`:** 12 hour piles (`0` = 12 o'clock / Q, `1..11` = A..J).
- **Zone `12`:** Center King pile (displays a `SWAP ANY FACE-DOWN` badge when the grace swap is available).
- **Zone `13`:** Hidden scratch/stock pile (empty after deal).

## 3. Solver Considerations

- **Seed Status:** `not_applicable` (`supports_solver: false` — single blind grace choice over hidden cards).

## 4. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

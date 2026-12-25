---
id: "perpetual_motion"
name: "Perpetual Motion"
aka: ["Narcotic"]
family: "Aces Up"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/aces_up.eats"
video: null
---

# Perpetual Motion

> **One-line summary:** Classic four-pile clearing game (also known as *Narcotic*): shift matching-rank tops leftward to discard sets of four.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `perpetual_motion` |
| **Family** | Aces Up |
| **Decks** | 1 (52 cards) |
| **Eatscript Source** | [games/aces_up.eats](../../../games/aces_up.eats) |

## Formal Rules

<GameLayoutDiagram />
Also known as **Narcotic** (and colloquially *Idiot's Delight*), **Perpetual Motion** deals 1 face-up card onto each of 4 piles (`3..6`) `[Parlett1979]`, `[BVSSolitaire]`. Whenever two exposed top cards share the same rank, move the rightmost one onto the matching pile to its left (or click it to auto-shift left). Whenever all 4 cards of a rank are stacked together on top of a pile — or appear simultaneously as all 4 pile tops — all 4 are automatically discarded to `2`. Click Stock (`0`) to deal 1 card to each pile; when empty, piles are gathered left-to-right without shuffling for **unlimited redeals**.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

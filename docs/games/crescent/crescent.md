---
id: "crescent"
name: "Crescent"
aka: ["La Demi-Lune", "Crescent Solitaire"]
family: "Crescent"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/crescent.eats"
video: null
---

# Crescent

> **One-line summary:** 16 open piles of 6 orbiting 4 Ace-up and 4 King-down foundations with 3 bottom-to-top shifts.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `crescent` |
| **Family** | Crescent |
| **Decks** | 2 (104 cards) |
| **Eatscript Source** | [games/crescent.eats](../../../games/crescent.eats) |
| **Play Online** | [Play Crescent](https://solitaireengine.org/?game=crescent) |

## Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards), also known as *La Demi-Lune* `[Parlett1979]`.
- <ZoneRef zones="0-3">Ace Foundations (Z0–Z3)</ZoneRef>: 4 pre-placed Aces in the upper center; build **up in suit** (`A → K`).
- <ZoneRef zones="4-7">King Foundations (Z4–Z7)</ZoneRef>: 4 pre-placed Kings directly below the Aces; build **down in suit** (`K → A`).
- <ZoneRef zones="8-23">16 Crescent Piles (Z8–Z23)</ZoneRef>: 96 remaining cards dealt into 16 open piles of 6 cards sweeping in a crescent arc around the foundations.
- <ZoneRef z="24">Shift Trigger (Z24)</ZoneRef>: Click up to **3 times** per game to rotate the bottom card of every multi-card crescent pile to its top.

### Play Mechanics
- Move single top cards between crescent piles **up or down by suit** (wrapping `K ↔ A`); emptied crescent piles cannot be refilled.
- Move all 104 cards onto the 8 central foundations to win.

## Solver Considerations
- **Seed Status:** `verified` (seed `127` verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).

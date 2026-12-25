---
id: "boxing_the_compass"
title: Boxing the Compass
description: Two-deck Four Winds with 8 pre-placed Aces and an 8×4 suit-locked tableau grid (1 redeal).
---

# Boxing the Compass

| Property | Value |
| :--- | :--- |
| **Family** | [Carpet](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 8 pre-placed Ace Foundations + 8×4 suit-locked grid + Stock/Waste |
| **Building** | Foundations up in suit; empty grid spaces accept only their row's suit |
| **Redeals** | 1 (2 passes) |
| **Seed Status** | `verified` |
| **Engine File** | `games/carpet.eats` (`boxing_the_compass`) |

## Overview

**Boxing the Compass** scales [Four Winds](./four-winds.md) to two standard decks (104 cards). All 8 Aces are pre-dealt onto the Foundations, 32 cards populate an 8×4 grid whose empty slots are suit-locked by row, and 1 redeal is allowed (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />

1. <ZoneRef zones="0-7">Ace Foundations (Z0–Z7)</ZoneRef>: All 8 Aces (2 per suit) start pre-dealt flanking their matching suit rows (`Z0–Z3` left, `Z4–Z7` right); build **up in suit** to King.
2. <ZoneRef zones="8-39">8×4 Suit-Locked Grid (Z8–Z39)</ZoneRef>: Split into left (`Z8–Z23`) and right (`Z24–Z39`) 4×4 blocks; once cleared, an empty cell accepts **only** a card matching its row's suit.
3. <ZoneRef zones="40,41">Stock & Waste (Z41, Z40)</ZoneRef>: Draw 1 card at a time; **1 redeal** allowed.
4. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Two-Deck / Four Winds variants.
- **PySolFC** (`[PySolFC]`): [Boxing the Compass rules](https://pysolfc.sourceforge.io/doc/rules/boxingthecompass.html).

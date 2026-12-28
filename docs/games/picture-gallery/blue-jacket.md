---
id: "blue_jacket"
title: Blue Jacket
description: Relaxed Virginia Reel where any playable card may fill an empty space in the bottom 8-pile reserve row.
---

# Blue Jacket

| Property | Value |
| :--- | :--- |
| **Family** | [Picture Gallery](./picture-gallery.md) |
| **Decks** | 2 (104 cards, 8 Aces removed) |
| **Layout** | 3×8 interval-3 grid + 8-pile bottom Reserve row + Stock |
| **Building** | Row 1: 2-5-8-J, Row 2: 3-6-9-Q, Row 3: 4-7-10-K in suit; any card fills empty Reserve slots |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/picture_gallery.eats` (`blue_jacket`) |

## Overview

**Blue Jacket** is a forgiving variant of [Virginia Reel](./virginia-reel.md): all 8 Aces are removed and the remaining 96 cards are assembled into 24 interval-3 suit stacks across a 3×8 grid, with the added freedom that **any** playable card may be moved into an empty space in the bottom 8-pile reserve row (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **3×8 Grid (24 stacks):** Build up by **+3 in suit**: Row 1 (`2-5-8-J`), Row 2 (`3-6-9-Q`), Row 3 (`4-7-10-K`).
2. **Reserve Row (8 piles):** Stock deals 1 card onto each reserve pile (no redeals). Any playable card from the grid or reserves may fill an empty space in the reserve row.
3. **Victory:** Complete all 24 four-card stacks (96 cards).

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Picture Gallery variants.
- **PySolFC** (`[PySolFC]`): [Blue Jacket rules](https://pysolfc.sourceforge.io/doc/rules/bluejacket.html).

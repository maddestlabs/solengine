---
id: "three_up"
title: Three Up
description: Three-deck Virginia Reel (144 cards, Aces removed) building 36 interval-3 suit stacks across a 3×12 grid.
---

# Three Up

| Property | Value |
| :--- | :--- |
| **Family** | [Picture Gallery](./picture-gallery.md) |
| **Decks** | 3 (156 cards, 12 Aces removed) |
| **Layout** | 3×12 interval-3 grid + 12-pile Reserve row + Stock |
| **Building** | Row 1: 2-5-8-J, Row 2: 3-6-9-Q, Row 3: 4-7-10-K in suit |
| **Redeals** | None |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/picture_gallery.eats` (`three_up`) |

## Overview

**Three Up** expands [Virginia Reel](./virginia-reel.md) to three standard decks (12 Aces stripped, 144 cards in play) across a 3×12 grid fed by a 12-pile reserve row (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **3×12 Grid (36 stacks):** Build up by **+3 in suit**: Row 1 (`2-5-8-J`), Row 2 (`3-6-9-Q`), Row 3 (`4-7-10-K`).
2. **Reserve Row (12 piles):** Stock deals 1 face-up card onto each of the 12 reserve piles (no redeals).
3. **Victory:** Complete all 36 four-card stacks (144 cards).

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Picture Gallery multi-deck variants.
- **PySolFC** (`[PySolFC]`): [Three Up rules](https://pysolfc.sourceforge.io/doc/rules/threeup.html).

---
id: "cell_11"
title: Cell 11
description: Three-deck FreeCell (156 cards) with 11 FreeCells (2 pre-filled) and 14 open columns of 11 cards.
---

# Cell 11

| Property | Value |
| :--- | :--- |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 3 (156 cards) |
| **Layout** | 14 open columns of 11 cards + 11 FreeCells (2 pre-filled) + 12 Foundations |
| **Building** | Down in alternating colors; FreeCell supermoves; any card fills empty columns |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/freecell.eats` (`cell_11`) |

## Overview

**Cell 11** is a grand three-deck [FreeCell](./freecell.md) variant (156 cards) featuring 14 open columns of 11 cards (154 cards) and 11 FreeCells—two of which begin occupied with the remaining 2 cards (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (12 piles):** Build **up in suit** from Ace to King.
2. **FreeCells (11 cells):** 2 start occupied and 9 start empty; each holds any single card.
3. **Tableau (14 columns of 11):** Build **down in alternating colors**. Ordered sequences move as FreeCell supermoves; any card or valid sequence fills an empty column.
4. **Victory:** Move all 156 cards onto the 12 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under FreeCell multi-deck variants.
- **PySolFC** (`[PySolFC]`): [Cell 11 rules](https://pysolfc.sourceforge.io/doc/rules/cell11.html).

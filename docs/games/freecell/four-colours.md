---
id: "four_colours"
title: Four Colours
description: Suit-segregated FreeCell puzzle with 4 suit-matched FreeCells and 3 empty starting columns.
---

# Four Colours

| Property | Value |
| :--- | :--- |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 4 suit-sorted columns of 13 + 3 empty columns + 4 suit-matched FreeCells + 4 Foundations |
| **Building** | Down in alternating colors; ordered sequences move freely |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/freecell.eats` (`four_colours`) |

## Overview

**Four Colours** is an open FreeCell-family puzzle in which all 13 cards of each suit are dealt face-up into their own column alongside 3 empty columns, and each of the 4 FreeCells above the first four columns accepts only cards of its matching suit (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** Build **up in suit** from Ace to King.
2. **Suit FreeCells (4 cells):** Each cell holds 1 card and accepts **only the suit** of the column directly beneath it.
3. **Tableau (7 columns):** Columns 1–4 start with 13 cards of one suit each; columns 5–7 start empty. Build **down in alternating colors**. Ordered sequences move freely, and any card or sequence may fill an empty column.
4. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): [Four Colours](https://goodsol.com/games/fourcolours.html).
- **PySolFC** (`[PySolFC]`): [Four Colours rules](https://pysolfc.sourceforge.io/doc/rules/fourcolours.html).

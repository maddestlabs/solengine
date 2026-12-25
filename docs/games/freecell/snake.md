---
id: "snake"
title: Snake
description: German two-deck FreeCell (Die Schlange) with 9 King-delimited columns, 7 FreeCells, and unfillable empty columns.
---

# Snake

| Property | Value |
| :--- | :--- |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 9 King-delimited open columns + 7 FreeCells + 8 Foundations |
| **Building** | Down in alternating colors; empty columns cannot be filled |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/freecell.eats` (`snake`) |

## Overview

**Snake** (German: *Die Schlange*) is a classic two-deck [FreeCell](./freecell.md) variant related to Cat's Tail. All 104 cards are dealt face-up into 9 columns such that **each King begins a new column**, backed by 7 FreeCells—with the strict twist that **empty columns cannot be filled** (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Build **up in suit** from Ace to King.
2. **FreeCells (7 cells):** Each holds any single card.
3. **Tableau (9 columns):** Build **down in alternating colors**. Ordered sequences up to `empty_freecells + 1` cards move together. **Empty columns stay empty permanently.**
4. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under FreeCell multi-deck variants.
- **PySolFC** (`[PySolFC]`): [Snake rules](https://pysolfc.sourceforge.io/doc/rules/snake.html).

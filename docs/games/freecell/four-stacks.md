---
id: "four_stacks"
title: Four Stacks
description: Foundationless open puzzle assembling 4 complete King-to-Ace alternating-color runs across 10 columns.
---

# Four Stacks

| Property | Value |
| :--- | :--- |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 4 stacks of 13 face-up cards + 6 empty columns (no Foundations) |
| **Building** | Down in alternating colors; ordered sequences move freely; any card fills empty |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/freecell.eats` (`four_stacks`) |

## Overview

**Four Stacks** is a clean, foundationless open puzzle: all 52 cards are dealt face-up into 4 stacks of 13 cards alongside 6 empty tableau columns. The goal is to rearrange the deck into **4 complete King-to-Ace alternating-color sequences** (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Tableau (10 columns):** 4 columns start with 13 face-up cards and 6 start empty. Build **down in alternating colors**. Any card or valid alternating-color sequence moves freely, and any card or sequence fills an empty column.
2. **Victory:** Form 4 complete King-to-Ace alternating-color runs (52 cards total).

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under One-Deck open puzzles.
- **PySolFC** (`[PySolFC]`): [Four Stacks rules](https://pysolfc.sourceforge.io/doc/rules/fourstacks.html).

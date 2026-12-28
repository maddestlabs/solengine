---
id: "morphy"
title: Morphy
description: Alternating-color cousin of Chessboard with player-chosen wrapping Foundations and 10 open columns.
---

# Morphy

| Property | Value |
| :--- | :--- |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 10 open columns (two 6s, eight 5s) + 4 wrapping Foundations |
| **Building** | Up or down in alternating colors (wrapping K↔A); single cards; any card fills empty |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/beleaguered_castle.eats` (`morphy`) |

## Overview

**Morphy** (named after chess master Paul Morphy) adapts [Chessboard](./chessboard.md) to **alternating-color** tableau building: the first card played to a Foundation establishes the wrapping base rank for all 4 Foundations, while the 10 open columns build up or down in alternating colors wrapping King to Ace (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** The first card moved to a Foundation sets the base rank; build **up in suit**, wrapping King to Ace.
2. **Tableau (10 open columns):** Move single cards only. Build **up or down in alternating colors**, wrapping King ↔ Ace. Any single card fills an empty column.
3. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Beleaguered Castle variants.
- **PySolFC** (`[PySolFC]`): [Morphy rules](https://pysolfc.sourceforge.io/doc/rules/morphy.html).

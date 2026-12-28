---
id: "eastcliff"
title: Eastcliff
description: Single-pass Klondike where any card or sequence may fill an empty column and Foundations may be moved back down.
---

# Eastcliff

| Property | Value |
| :--- | :--- |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 7-column Klondike triangle + 4 Foundations + Stock/Waste |
| **Building** | Down in alternating colors; any card or sequence fills empty columns |
| **Redeals** | None (Draw 1) |
| **Seed Status** | `verified` |
| **Engine File** | `games/klondike.eats` (`eastcliff`) |

## Overview

**Eastcliff** is a brisk single-pass [Klondike](./klondike.md) variant that balances its zero-redeal Stock by allowing **any card or valid sequence** to fill empty tableau columns and permitting top Foundation cards to return to the tableau (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** Build **up in suit** from Ace to King; top cards may be moved back down to the Tableau.
2. **Tableau (7-column triangle):** Build **down in alternating colors**. Ordered sequences move together; **any card or sequence** may fill an empty column.
3. **Stock & Waste:** Draw 1 card at a time; no redeals.
4. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Klondike variants.
- **PySolFC** (`[PySolFC]`): [Eastcliff rules](https://pysolfc.sourceforge.io/doc/rules/eastcliff.html).

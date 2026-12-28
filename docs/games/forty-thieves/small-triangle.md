---
id: "small_triangle"
title: Small Triangle
description: One-deck Hypotenuse on 7 triangular columns fed by row-dealt Stock with Kings only on empty spaces.
---

# Small Triangle

| Property | Value |
| :--- | :--- |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 7 triangular columns (1 to 7 cards) + 4 Foundations + 24-card Stock |
| **Building** | Down in alternating colors; ordered sequences move; Kings only on empty columns |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/forty_thieves.eats` (`small_triangle`) |

## Overview

**Small Triangle** is the single-deck counterpart to Hypotenuse and [Right Triangle](./right-triangle.md): a classic 7-column Klondike triangle paired with Gypsy's row-dealt Stock and Kings-only empty columns (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** Build **up in suit** from Ace to King.
2. **Tableau (7-column triangle):** Build **down in alternating colors**. Ordered sequences move together; only **Kings** (or King-headed sequences) fill empty columns.
3. **Stock:** Click Stock to deal 1 face-up card onto each of the 7 columns (no redeals).
4. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Gypsy / Klondike variants.
- **PySolFC** (`[PySolFC]`): [Small Triangle rules](https://pysolfc.sourceforge.io/doc/rules/smalltriangle.html).

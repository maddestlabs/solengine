---
id: "right_triangle"
title: Right Triangle
description: Two-deck triangular Gypsy variant (Hypotenuse) whose empty Stock slot unlocks as a single-card Reserve.
---

# Right Triangle

| Property | Value |
| :--- | :--- |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 10 triangular columns (1 to 10 cards) + 8 Foundations + Stock + Endgame Reserve |
| **Building** | Down in alternating colors; ordered sequences move; Kings only on empty columns |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/forty_thieves.eats` (`right_triangle`) |

## Overview

**Right Triangle** is a two-deck triangular Gypsy variant (closely related to Hypotenuse). Fifty-five cards are dealt into 10 columns of 1 through 10 cards (top card face-up), and once the 49-card Stock is exhausted, the empty Stock/Reserve slot unlocks as a stackable Reserve (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Build **up in suit** from Ace to King.
2. **Tableau (10 columns):** Build **down in alternating colors**. Ordered sequences move together; only **Kings** (or King-headed sequences) fill empty columns.
3. **Stock & Endgame Reserve:** Click Stock to deal 1 face-up card onto each of the 10 columns. Once Stock is empty, any single card may be parked in the Reserve slot, and its top card may play back to Tableau or Foundations.
4. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): [Right Triangle](https://goodsol.com/games/righttriangle.html).
- **PySolFC** (`[PySolFC]`): [Right Triangle rules](https://pysolfc.sourceforge.io/doc/rules/righttriangle.html).

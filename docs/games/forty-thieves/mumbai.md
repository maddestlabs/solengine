---
id: "mumbai"
title: Mumbai
description: Three-deck Indian Patience on 13 columns of 3 cards building down by any suit except own.
---

# Mumbai

| Property | Value |
| :--- | :--- |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 3 (156 cards) |
| **Layout** | 13 columns of 3 cards (1 face-down, 2 face-up) + 12 Foundations + Stock/Waste |
| **Building** | Down on any suit except own; single-card moves; any card fills empty columns |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/forty_thieves.eats` (`mumbai`) |

## Overview

**Mumbai** is the three-deck expansion of [Indian](./indian.md). Thirty-nine cards are dealt across 13 columns of 3 cards (bottom card face-down, top 2 cards face-up), leaving 117 cards in a single-pass Stock (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (12 piles):** Build **up in suit** from Ace to King.
2. **Tableau (13 columns):** Move only the top card of each column. Build **down on any suit except the same suit** (e.g., 7♠ on 8♥, 8♦, or 8♣, but not 8♠). Any single card may fill an empty column.
3. **Stock & Waste:** Draw 1 card at a time; no redeals.
4. **Victory:** Move all 156 cards onto the 12 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): [Mumbai](https://goodsol.com/games/mumbai.html).
- **PySolFC** (`[PySolFC]`): [Mumbai rules](https://pysolfc.sourceforge.io/doc/rules/mumbai.html).

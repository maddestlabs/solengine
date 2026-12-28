---
id: "dutch_solitaire"
title: Dutch Solitaire
description: Two-deck ±1 rank patience with 5 central Ace Foundations and 6 ten-card tableau piles.
---

# Dutch Solitaire

| Property | Value |
| :--- | :--- |
| **Family** | [Carpet](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 5 Ace Foundations (X-pattern) + 6 tableau piles of 10 cards + Stock/Waste |
| **Building** | Both Foundations and Tableau build ±1 rank regardless of suit (single cards) |
| **Redeals** | None |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/carpet.eats` (`dutch_solitaire`) |

## Overview

**Dutch Solitaire** is a two-deck rank-oscillation patience anchored by 5 pre-placed Aces in the center and 6 ten-card tableau piles around them. Both Foundations and Tableau piles build **up or down by ±1 rank regardless of suit** (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (5 piles):** Start with 5 pre-placed Aces; build **up or down by ±1 rank regardless of suit**.
2. **Tableau (6 piles of 10):** Move top single cards only; build **up or down by ±1 rank regardless of suit**; any card fills an empty pile.
3. **Stock & Waste:** Draw 1 card at a time; no redeals.
4. **Victory:** Move all 104 cards onto the 5 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Two-Deck variants.
- **PySolFC** (`[PySolFC]`): [Dutch Solitaire rules](https://pysolfc.sourceforge.io/doc/rules/dutchsolitaire.html).

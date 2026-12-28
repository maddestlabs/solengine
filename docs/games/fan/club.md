---
id: "club"
title: Club
description: Two-deck Fan patience with 11 piles split into an upper trio (blocked from moving to the lower 8) and a lower octet.
---

# Club

| Property | Value |
| :--- | :--- |
| **Family** | [Fan](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 11 piles of 3 cards (1 down, 2 up: 3 upper + 8 lower) + 8 Foundations + Stock/Waste |
| **Building** | Down in alternating colors (single cards); upper 3 piles cannot move to lower 8 |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/fan.eats` (`club`) |

## Overview

**Club** is a tactical two-deck Fan patience with 11 three-card piles (bottom card face-down, top 2 face-up) divided into an upper trio and a lower octet: cards from the upper 3 piles may never be moved onto any of the lower 8 piles (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Build **up in suit** from Ace to King.
2. **Tableau (3 Upper + 8 Lower piles):** Build **down in alternating colors** moving single cards only; any single card fills an empty pile. Cards in the **upper 3 piles** may move to Foundations or among the upper 3, but **never** to the lower 8 piles.
3. **Stock & Waste:** Draw 1 card at a time; no redeals.
4. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Fan variants.
- **PySolFC** (`[PySolFC]`): [Club rules](https://pysolfc.sourceforge.io/doc/rules/club.html).

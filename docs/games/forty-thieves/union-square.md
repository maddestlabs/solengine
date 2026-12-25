---
id: "union_square"
title: Union Square
description: Classic two-deck string-of-beads patience with 4 double-length 26-card Foundations (A→K→K→A) and 16 locked-direction piles.
---

# Union Square

| Property | Value |
| :--- | :--- |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 16 open tableau piles + 4 double-length 26-card Foundations + 88-card Stock/Waste |
| **Building** | Tableau locks into UP or DOWN in suit; Foundations build A→K then K→A in suit |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/forty_thieves.eats` (`union_square`) |

## Overview

**Union Square** is one of the most celebrated classic two-deck patiences: 4 double-length 26-card Foundations build **up from Ace to King, then place a second King and build back down to Ace**, while 16 tableau piles may build either up or down in suit—locking into whichever direction the second card establishes (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **4 Double Foundations (26 cards each):** Build **up in suit** from Ace to King, then place the second King of the same suit and build **down in suit** back to Ace.
2. **16 Tableau Piles:** Each starts with 1 face-up card. A single-card pile accepts either **+1 or −1 in the same suit**; once a second card is placed, the pile is locked to that direction. Move single cards only; any single card fills an empty pile.
3. **Stock & Waste:** Draw 1 card at a time; no redeals.
4. **Victory:** Complete all four 26-card Foundations (104 cards).

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Two-Deck classics.
- **PySolFC** (`[PySolFC]`): [Union Square rules](https://pysolfc.sourceforge.io/doc/rules/unionsquare.html).

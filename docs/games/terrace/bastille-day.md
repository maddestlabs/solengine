---
id: "bastille_day"
title: Bastille Day
description: Two-deck historical patience where all 8 Kings sit atop 4 cards in the Bastille stack behind a 9-card Reserve.
---

# Bastille Day

| Property | Value |
| :--- | :--- |
| **Family** | [Terrace](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 8 columns of 4 (3 down, 1 up) + 9-card Reserve + 12-card Bastille + 8 Foundations + Stock/Waste |
| **Building** | Down in alternating colors; ordered sequences move; any card fills empty columns |
| **Redeals** | None |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/terrace.eats` (`bastille_day`) |

## Overview

**Bastille Day** is a dramatic two-deck Terrace-family patience in which all 8 Kings are placed face-down atop 4 other cards to form the 12-card **Bastille** stack. Players must clear the 9-card open Reserve before the Bastille unlocks one card at a time (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Build **up in suit** from Ace to King.
2. **Tableau (8 columns):** Dealt 3 face-down + 1 face-up. Build **down in alternating colors**; ordered sequences move together; any card or sequence fills empty spaces.
3. **Reserve (9 cards) & The Bastille (12 cards):** Top card of the Reserve plays to Tableau or Foundations. Once the Reserve empties, cards from the Bastille deal into the Reserve one at a time.
4. **Stock & Waste:** Draw 1 card at a time; no redeals.
5. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Terrace-type variants.
- **PySolFC** (`[PySolFC]`): [Bastille Day rules](https://pysolfc.sourceforge.io/doc/rules/bastilleday.html).

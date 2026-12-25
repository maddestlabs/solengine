---
id: "surprise"
title: Surprise
description: Two-deck mountain Gypsy on 11 columns (1-1-2-3-4-5-4-3-2-1-1) with a 3-card endgame Reserve.
---

# Surprise

| Property | Value |
| :--- | :--- |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 11 mountain columns (1-1-2-3-4-5-4-3-2-1-1) + 8 Foundations + 77-card Stock + 3-card Endgame Reserve |
| **Building** | Down in alternating colors; ordered sequences move; any card fills empty columns |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/forty_thieves.eats` (`surprise`) |

## Overview

**Surprise** is a two-deck mountain Gypsy patience dealt into 11 columns peaking at 5 cards in the center (`1-1-2-3-4-5-4-3-2-1-1` = 27 cards, leaving 77 cards = 7 exact full deals of 11). Once Stock empties, a **3-card endgame Reserve** unlocks (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Build **up in suit** from Ace to King.
2. **Tableau (11 columns):** Build **down in alternating colors**; ordered sequences move together; any card or sequence fills empty columns.
3. **Stock & Endgame Reserve:** Click Stock to deal 1 face-up card onto each of the 11 columns (7 deals). Once Stock is empty, up to **3 single cards** may be parked in the Reserve and played back to Tableau or Foundations.
4. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Gypsy variants.
- **PySolFC** (`[PySolFC]`): [Surprise rules](https://pysolfc.sourceforge.io/doc/rules/surprise.html).

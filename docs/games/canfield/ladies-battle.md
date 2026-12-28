---
id: "ladies_battle"
title: Ladies Battle
description: One-deck Queen-to-Jack wrapping patience with 4 pre-placed Queens, 4 Reserve Jacks, and 6 auto-refilling columns.
---

# Ladies Battle

| Property | Value |
| :--- | :--- |
| **Family** | [Canfield](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 4 Queen Foundations + 4 Jack Reserves + 6 auto-refilling columns + row-dealt Stock |
| **Building** | Tableau down alternating colors (wrapping A↔K, single cards); Foundations up in suit Q→J |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/canfield.eats` (`ladies_battle`) |

## Overview

**Ladies Battle** pre-deals all 4 Queens to the Foundations and sets all 4 Jacks aside in the Reserve (playable only to crown their matching Foundations). Six auto-refilling tableau columns build down in alternating colors wrapping Ace to King, fed by row deals from Stock (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Queen Foundations (4 piles):** All 4 Queens start here; build **up in suit wrapping King to Ace** until finishing with the Jacks.
2. **Jack Reserves (4 cards):** All 4 Jacks wait in the Reserve and may only move onto their Foundations.
3. **Tableau (6 columns):** Build **down in alternating colors**, wrapping Ace to King (single cards only). Empty spaces auto-refill from Stock; once Stock is empty, any card fills empty spaces.
4. **Stock:** Click Stock to deal 1 face-up card onto each of the 6 columns (no redeals).
5. **Victory:** Build all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under One-Deck variants.
- **PySolFC** (`[PySolFC]`): [Ladies Battle rules](https://pysolfc.sourceforge.io/doc/rules/ladiesbattle.html).

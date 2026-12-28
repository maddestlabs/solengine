---
id: "phantom_blockade"
title: Phantom Blockade
description: Expanded Blockade with 13 open columns of 3 cards, auto-refilling spaces, and same-suit sequence moves.
---

# Phantom Blockade

| Property | Value |
| :--- | :--- |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 13 open columns of 3 cards + 8 Foundations + 65-card Stock |
| **Building** | Down in same suit; same-suit sequences move together; spaces auto-refill from Stock |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/forty_thieves.eats` (`phantom_blockade`) |

## Overview

**Phantom Blockade** expands [Blockade](./blockade.md) from 12 single-card columns to **13 open columns of 3 cards each** (39 dealt, 65 in Stock). Empty columns automatically refill from Stock while Stock lasts, and clicking Stock deals 1 card onto each of the 13 columns (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Build **up in suit** from Ace to King.
2. **Tableau (13×3 open):** Build **down in the same suit**. Descending same-suit sequences move together; empty spaces auto-refill from Stock (or accept any card/run once Stock empties).
3. **Stock:** Deals 1 face-up card onto all 13 columns (5 full deals, no redeals).
4. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Gypsy / Blockade variants.
- **PySolFC** (`[PySolFC]`): [Phantom Blockade rules](https://pysolfc.sourceforge.io/doc/rules/phantomblockade.html).

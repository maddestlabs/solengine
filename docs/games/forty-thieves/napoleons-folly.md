---
id: "napoleons_folly"
title: Napoleon's Folly
description: Relaxed Forty Thieves building down on any suit except the same suit.
---

# Napoleon's Folly

| Property | Value |
| :--- | :--- |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 10 open columns of 4 cards + 8 Foundations + 64-card Stock/Waste |
| **Building** | Down on any suit except own (single cards); any card fills empty columns |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/forty_thieves.eats` (`napoleons_folly`) |

## Overview

**Napoleon's Folly** keeps the classic 10×4 open layout and single-card movement of [Forty Thieves](./forty-thieves.md), but replaces strict same-suit building with **any suit except own** (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Build **up in suit** from Ace to King.
2. **Tableau (10×4 open):** Move single cards only. Build **down on any suit except the same suit** (e.g., 7♠ on 8♥, 8♦, or 8♣). Any single card fills an empty column.
3. **Stock & Waste:** Draw 1 card at a time; no redeals.
4. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Forty Thieves variants.
- **PySolFC** (`[PySolFC]`): [Napoleon's Folly rules](https://pysolfc.sourceforge.io/doc/rules/napoleonsfolly.html).

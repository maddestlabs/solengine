---
id: "single_spark"
title: Single Spark
description: One-deck version of The Spark with 4 King-down Foundations, 8 ascending-suit columns, and dual Waste piles.
---

# Single Spark

| Property | Value |
| :--- | :--- |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 8 single-card columns + 4 King-down Foundations + Stock + 2 Waste piles |
| **Building** | Tableau up in same suit (single cards); Foundations down in suit (K→A) |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/forty_thieves.eats` (`single_spark`) |

## Overview

**Single Spark** is the compact single-deck counterpart to [The Spark](./the-spark.md). Four Foundations build **down** from King to Ace in suit while 8 tableau columns build **up** in suit, fed by dual Waste piles dealt 3 cards each from the Stock (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** Build **down in suit** from King to Ace.
2. **Tableau (8 columns):** Start with 1 face-up card each; build **up in the same suit** (single cards only). Any single card fills an empty column.
3. **Stock & Dual Wastes:** Each Stock click deals 3 cards to Waste 1 and 3 cards to Waste 2 (no redeals). Top card of either Waste is playable.
4. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): [Single Spark](https://goodsol.com/games/singlespark.html).
- **PySolFC** (`[PySolFC]`): [Single Spark rules](https://pysolfc.sourceforge.io/doc/rules/singlespark.html).

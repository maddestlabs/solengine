---
id: "triple_rail"
title: Triple Rail
description: Three-deck expansion of Single Rail and Double Rail with 9 open columns building down regardless of suit.
---

# Triple Rail

| Property | Value |
| :--- | :--- |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 3 (156 cards) |
| **Layout** | 9 open columns of 1 card + 12 Foundations + 147-card Stock/Waste |
| **Building** | Down regardless of suit (single cards); any card fills empty columns |
| **Redeals** | None |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/forty_thieves.eats` (`triple_rail`) |

## Overview

**Triple Rail** scales [Single Rail](./single-rail.md) and [Double Rail](./double-rail.md) to three standard decks (156 cards): 9 open tableau columns build down regardless of suit (single-card moves) fed by a 147-card single-pass Stock (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (12 piles):** Build **up in suit** from Ace to King.
2. **Tableau (9 columns):** Start with 1 face-up card each; build **down regardless of suit** moving single cards only; any single card fills an empty column.
3. **Stock & Waste:** Draw 1 card at a time; no redeals.
4. **Victory:** Move all 156 cards onto the 12 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Forty Thieves multi-deck variants.
- **PySolFC** (`[PySolFC]`): [Triple Rail rules](https://pysolfc.sourceforge.io/doc/rules/triplerail.html).

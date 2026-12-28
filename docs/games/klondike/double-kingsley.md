---
id: "double_kingsley"
title: Double Kingsley
description: Two-deck Reverse Klondike on 9 triangular columns building up in alternating colors onto King-down Foundations.
---

# Double Kingsley

| Property | Value |
| :--- | :--- |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 9 triangular columns (1 to 9 cards) + 8 King-down Foundations + Stock/Waste |
| **Building** | Tableau up in alternating colors (Aces on empty); Foundations down in suit (K→A) |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/klondike.eats` (`double_kingsley`) |

## Overview

**Double Kingsley** expands reverse-Klondike [Kingsley](./kingsley.md) to two decks and a 9-column triangle (45 cards). Foundations build **down** from King to Ace by suit, while tableau columns build **up** in alternating colors with Aces filling empty spaces (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Build **down in suit** from King to Ace.
2. **Tableau (9 columns):** Build **up in alternating colors** (e.g., 4♠ on 3♥). Ordered ascending sequences move together; only **Aces** (or Ace-headed runs) fill empty columns.
3. **Stock & Waste:** Draw 1 card at a time; no redeals.
4. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Klondike multi-deck variants.
- **PySolFC** (`[PySolFC]`): [Double Kingsley rules](https://pysolfc.sourceforge.io/doc/rules/doublekingsley.html).

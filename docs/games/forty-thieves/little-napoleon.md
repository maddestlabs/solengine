---
id: "little_napoleon"
title: Little Napoleon
description: Two-deck Forty Thieves meets Spider — 8 columns of 4 building down regardless of suit with same-suit sequence moves.
---

# Little Napoleon

| Property | Value |
| :--- | :--- |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 8 columns of 4 cards (3 down, 1 up) + 8 Foundations + 72-card Stock/Waste |
| **Building** | Down regardless of suit; same-suit sequences move together; any card fills empty columns |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/forty_thieves.eats` (`little_napoleon`) |

## Overview

**Little Napoleon** fuses [Forty Thieves](./forty-thieves.md) with [Spider](../spider/spider.md)-style movement: 8 tableau columns of 4 cards (3 face-down, 1 face-up) build **down regardless of suit**, while descending **same-suit** sequences move together as a unit (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Build **up in suit** from Ace to King.
2. **Tableau (8×4):** Build **down regardless of suit**. Descending **same-suit** sequences move together; any card or valid same-suit sequence fills an empty column.
3. **Stock & Waste:** Draw 1 card at a time; no redeals.
4. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Forty Thieves variants.
- **PySolFC** (`[PySolFC]`): [Little Napoleon rules](https://pysolfc.sourceforge.io/doc/rules/littlenapoleon.html).

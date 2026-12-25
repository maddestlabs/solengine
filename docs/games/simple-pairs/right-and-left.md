---
id: "right_and_left"
title: Right and Left
description: Relaxed two-deck pairing game dealing 2 cards at a time to Left and Right Waste piles with unlimited redeals.
---

# Right and Left

| Property | Value |
| :--- | :--- |
| **Family** | [Simple Pairs](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | Stock + Left Waste + Right Waste + Cleared Pairs |
| **Building** | Pair exposed Left and Right Waste cards of matching rank |
| **Redeals** | Unlimited |
| **Seed Status** | `verified` |
| **Engine File** | `games/simple_pairs.eats` (`right_and_left`) |

## Overview

**Right and Left** is a breezy two-deck pairing patience: click Stock to deal 1 card onto the Left Waste and 1 card onto the Right Waste, pairing and discarding matching ranks with **unlimited redeals** (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Pairing:** Whenever the top cards of the Left and Right Waste piles share the **same rank**, pair and discard them to Cleared Pairs.
2. **Stock & Redeals:** Click Stock to deal 2 cards (1 to Left, 1 to Right). When Stock empties, click to recycle both Waste piles back into Stock (**unlimited redeals**).
3. **Victory:** Clear all 104 cards in pairs.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Pairing variants.
- **PySolFC** (`[PySolFC]`): [Right and Left rules](https://pysolfc.sourceforge.io/doc/rules/rightandleft.html).

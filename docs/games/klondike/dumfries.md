---
id: "dumfries"
title: Dumfries
description: One-deck patience building in alternating colors on the same rank or one rank lower, moving top cards or entire columns.
---

# Dumfries

| Property | Value |
| :--- | :--- |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 8 tableau columns of 1 card + 4 Foundations + single-card Stock/Waste |
| **Building** | Alternating colors on same rank OR −1 rank; move top card or whole column |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/klondike.eats` (`dumfries`) |

## Overview

**Dumfries** is an unusual one-deck builder with two distinctive twists: tableau columns accept opposite-color cards of either **the same rank or one rank lower**, and players may move **only a single top card or an entire column** (never partial mid-stacks). The exposed Stock card must be played before viewing the next (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** Build **up in suit** from Ace to King.
2. **Tableau (8 columns):** Build in **alternating colors** on the **same rank or one rank lower**. Move either the top card or the entire column; any card or whole column fills an empty space.
3. **Stock:** The top Stock card turns face-up automatically once played; you cannot skip cards (no redeals).
4. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under One-Deck variants.
- **PySolFC** (`[PySolFC]`): [Dumfries rules](https://pysolfc.sourceforge.io/doc/rules/dumfries.html).

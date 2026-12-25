---
id: "duke"
title: Duke
description: Straightforward cousin of Duchess with 4 reserves of 3 cards, Ace-to-King Foundations, and 2 redeals.
---

# Duke

| Property | Value |
| :--- | :--- |
| **Family** | [Canfield](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 4 tableau columns of 1 card + 4 reserves of 3 cards + 4 Foundations + Stock/Waste |
| **Building** | Down in alternating colors; any card or sequence fills empty spaces |
| **Redeals** | 2 (3 passes) |
| **Seed Status** | `verified` |
| **Engine File** | `games/canfield.eats` (`duke`) |

## Overview

**Duke** is a cleaner, non-wrapping companion to [Duchess](./duchess.md). Four cards are dealt to the tableau and 12 cards are dealt into 4 open reserve piles of 3 cards each, with standard Ace-to-King Foundations and 2 redeals (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** Build **up in suit** from Ace to King.
2. **Tableau (4 columns):** Build **down in alternating colors**. Any card or ordered sequence moves between columns, and any card or sequence fills an empty column.
3. **Reserves (4 piles of 3):** Only the top card of each reserve plays to the Tableau or Foundations; cards cannot be moved back onto reserves.
4. **Stock & Waste:** Draw 1 card at a time; **2 redeals** allowed.
5. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): [Duke](https://goodsol.com/games/duke.html).
- **PySolFC** (`[PySolFC]`): [Duke rules](https://pysolfc.sourceforge.io/doc/rules/duke.html).

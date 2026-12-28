---
id: "raw_prawn"
title: Raw Prawn
description: Relaxed Australian Patience where any card or face-up stack may fill empty tableau columns.
---

# Raw Prawn

| Property | Value |
| :--- | :--- |
| **Family** | [Yukon](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 7 open columns of 4 cards + 4 Foundations + 24-card Stock/Waste |
| **Building** | Down in same suit; free-stack Yukon moves; any card or stack fills empty columns |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/yukon.eats` (`raw_prawn`) |

## Overview

**Raw Prawn** is a more accessible sibling to [Australian Patience](./australian-patience.md): it keeps the 7 open columns of 4 cards, same-suit free-stack moves, and single-pass Stock, but allows **any card or face-up stack** to fill an empty column (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** Build **up in suit** from Ace to King.
2. **Tableau (7×4 open):** Build **down in the same suit**; move any face-up card together with every card on top of it. **Any** card or stack fills an empty column.
3. **Stock & Waste:** Draw 1 card at a time; no redeals.
4. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Yukon variants.
- **PySolFC** (`[PySolFC]`): [Raw Prawn rules](https://pysolfc.sourceforge.io/doc/rules/rawprawn.html).

---
id: "geoffrey"
title: Geoffrey
description: Same-suit Yukon on 8 columns (4 open columns of 7 cards and 4 columns of 6 cards).
---

# Geoffrey

| Property | Value |
| :--- | :--- |
| **Family** | [Yukon](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 8 tableau columns (4×7 face-up, 4×6 with 4 face-down + 2 face-up) + 4 Foundations |
| **Building** | Down in same suit; free-stack Yukon moves; Kings only on empty columns |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/yukon.eats` (`geoffrey`) |

## Overview

**Geoffrey** is a challenging same-suit [Yukon](./yukon.md) / [Russian Solitaire](./russian-solitaire.md) variant played on 8 tableau columns: the first 4 columns each receive 7 face-up cards, and the last 4 columns each receive 4 face-down cards topped by 2 face-up cards (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** Build **up in suit** from Ace to King.
2. **Tableau (8 columns):** Any face-up card—together with every card resting on top of it, regardless of order—may be moved onto a card of the **same suit** and one rank higher.
3. **Empty Columns:** Only a **King** (and any cards atop it) may fill an empty column.
4. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): [Geoffrey](https://goodsol.com/games/geoffrey.html).
- **PySolFC** (`[PySolFC]`): [Geoffrey rules](https://pysolfc.sourceforge.io/doc/rules/geoffrey.html).

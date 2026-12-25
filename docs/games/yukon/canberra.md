---
id: "canberra"
title: Canberra
description: Australian Patience with 1 redeal — 7 open columns of 4, same-suit free-stack building, Kings only on empty.
---

# Canberra

| Property | Value |
| :--- | :--- |
| **Family** | [Yukon](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 7 open columns of 4 cards + 4 Foundations + 24-card Stock/Waste |
| **Building** | Down in same suit; free-stack Yukon moves; Kings only on empty columns |
| **Redeals** | 1 (2 passes) |
| **Seed Status** | `verified` |
| **Engine File** | `games/yukon.eats` (`canberra`) |

## Overview

**Canberra** is the forgiving 1-redeal companion to [Australian Patience](./australian-patience.md), combining Yukon's free-stack same-suit tableau moves with a two-pass Klondike Stock (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** Build **up in suit** from Ace to King.
2. **Tableau (7 columns of 4):** All dealt face-up. Any face-up card—along with every card atop it—may move onto a card of the **same suit** and one rank higher. Only **Kings** fill empty columns.
3. **Stock & Waste:** Draw 1 card at a time; **1 redeal** (2 passes total).
4. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Yukon variants.
- **PySolFC** (`[PySolFC]`): [Canberra rules](https://pysolfc.sourceforge.io/doc/rules/canberra.html).

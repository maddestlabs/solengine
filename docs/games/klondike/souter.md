---
id: "souter"
title: Souter
description: One-redeal version of Moving Left — two-deck auto-shifting Klondike on 10 triangular columns.
---

# Souter

| Property | Value |
| :--- | :--- |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 10 triangular columns (1 to 10 cards) + 8 Foundations + Stock/Waste |
| **Building** | Down in alternating colors; emptied columns shift left automatically; trailing spaces take Kings |
| **Redeals** | 1 (2 passes) |
| **Seed Status** | `verified` |
| **Engine File** | `games/klondike.eats` (`souter`) |

## Overview

**Souter** is the forgiving 1-redeal companion to [Moving Left](./moving-left.md): whenever a tableau column empties, all face-up cards from the column immediately to its right automatically shift left (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Build **up in suit** from Ace to King.
2. **Tableau (10-column triangle):** Build **down in alternating colors**; ordered sequences move together. Emptied columns automatically pull the face-up cards from the adjacent column to the right; trailing empty columns accept Kings only.
3. **Stock & Waste:** Draw 1 card at a time; **1 redeal** (2 passes total).
4. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Klondike multi-deck variants.
- **PySolFC** (`[PySolFC]`): [Souter rules](https://pysolfc.sourceforge.io/doc/rules/souter.html).

---
id: "little_gate"
title: Little Gate
description: Compact 4-rail variant of Gate with two 5-card Gate Posts auto-refilling 4 alternating-color tableau rails.
---

# Little Gate

| Property | Value |
| :--- | :--- |
| **Family** | [Canfield](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 4 tableau Rails + two 5-card Gate Posts + 4 Foundations + Stock/Waste |
| **Building** | Down in alternating colors; ordered sequences move; empty rails auto-refill from Gate Posts |
| **Redeals** | None |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/canfield.eats` (`little_gate`) |

## Overview

**Little Gate** is the tighter 4-rail counterpart to [Gate](./gate.md). Two 5-card open Gate Posts flank 4 tableau rails built down in alternating colors, with empty rails automatically refilling from the posts (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** Build **up in suit** from Ace to King.
2. **Tableau Rails (4 columns):** Build **down in alternating colors**; ordered sequences move together. Empty rails auto-refill from the Gate Posts (once both posts are empty, any card or sequence fills empty rails).
3. **Gate Posts (2×5):** Two open 5-card reserves; top cards play to Foundations or Tableau.
4. **Stock & Waste:** Draw 1 card at a time; no redeals.
5. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Canfield variants.
- **PySolFC** (`[PySolFC]`): [Little Gate rules](https://pysolfc.sourceforge.io/doc/rules/littlegate.html).

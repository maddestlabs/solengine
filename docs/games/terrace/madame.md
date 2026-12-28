---
id: "madame"
title: Madame
description: Three-deck Terrace (156 cards) with 12 alternating-color wrapping Foundations, 10 auto-refilling columns, and a 15-card Reserve.
---

# Madame

| Property | Value |
| :--- | :--- |
| **Family** | [Terrace](./README.md) |
| **Decks** | 3 (156 cards) |
| **Layout** | 10 auto-refilling columns + 15-card Terrace Reserve + 12 Foundations + Stock/Waste |
| **Building** | Tableau down alternating colors (wrapping); Foundations up alternating colors (wrapping) |
| **Redeals** | None |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/terrace.eats` (`madame`) |

## Overview

**Madame** is the three-deck expansion of [Terrace](./terrace.md) (156 cards): 12 Foundations build upward in alternating colors (wrapping K→A) from a dealt base rank, fed by 10 auto-refilling tableau columns and a 15-card Terrace Reserve (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (12 piles):** Starter card sets the base rank; build **up in alternating colors**, wrapping King to Ace.
2. **Tableau (10 columns):** Build **down in alternating colors**, wrapping Ace to King (single cards only). Empty columns automatically refill from Waste or Stock.
3. **Terrace Reserve (15 cards):** Top card plays directly to Foundations only.
4. **Stock & Waste:** Draw 1 card at a time; no redeals.
5. **Victory:** Move all 156 cards onto the 12 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Terrace multi-deck variants.
- **PySolFC** (`[PySolFC]`): [Madame rules](https://pysolfc.sourceforge.io/doc/rules/madame.html).

---
id: "candike"
title: Candike
description: Canfield meets Klondike — 7 columns of 2 cards (1 down, 1 up) with Canfield's 13-card Reserve and Draw-3 unlimited Stock.
---

# Candike

| Property | Value |
| :--- | :--- |
| **Family** | [Canfield](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 7 columns of 2 cards (1 down, 1 up) + 13-card Reserve + 4 wrapping Foundations + Stock/Waste |
| **Building** | Down in alternating colors (wrapping A↔K); empty columns auto-refill from Reserve |
| **Redeals** | Unlimited (Draw 3) |
| **Seed Status** | `verified` |
| **Engine File** | `games/canfield.eats` (`candike`) |

## Overview

**Candike** blends classic [Canfield](./canfield.md) with [Klondike](../klondike/klondike.md): instead of 4 single-card columns, 7 tableau columns each receive 1 face-down card topped by 1 face-up card, backed by Canfield's 13-card Reserve and wrapping suit Foundations (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** One starter card sets the base rank; build **up in suit**, wrapping King to Ace.
2. **Tableau (7 columns of 2):** Build **down in alternating colors**, wrapping Ace to King. Ordered sequences move together; empty spaces automatically refill from the Reserve.
3. **Reserve (13 cards):** Top card plays to Tableau or Foundations and auto-fills empty columns.
4. **Stock & Waste:** Draw 3 cards at a time with **unlimited redeals**.
5. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Canfield variants.
- **PySolFC** (`[PySolFC]`): [Candike rules](https://pysolfc.sourceforge.io/doc/rules/candike.html).

---
id: "crossroads"
title: Crossroads
description: Four-deck full-pack expansion of Junction with 7×7 alternating face-up/face-down columns and 16 Foundations.
---

# Crossroads

| Property | Value |
| :--- | :--- |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 4 (208 cards) |
| **Layout** | 7 columns of 7 cards (U-D-U-D-U-D-U) + 16 Foundations + 159-card Stock/Waste |
| **Building** | Down in alternating colors (single cards); any card fills empty columns |
| **Redeals** | None |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/forty_thieves.eats` (`crossroads`) |

## Overview

**Crossroads** scales [Junction](./junction.md) up to four full 52-card decks (208 cards). Forty-nine cards are dealt into 7 columns of 7 cards with the 2nd, 4th, and 6th cards face-down, leaving 159 cards in a single-pass Stock (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (16 piles):** Build **up in suit** from Ace to King.
2. **Tableau (7×7):** Alternating face-up/face-down deal (`U-D-U-D-U-D-U`). Build **down in alternating colors** moving single cards only; any single card fills an empty column.
3. **Stock & Waste:** Draw 1 card at a time; no redeals.
4. **Victory:** Move all 208 cards onto the 16 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Forty Thieves multi-deck variants.
- **PySolFC** (`[PySolFC]`): [Crossroads rules](https://pysolfc.sourceforge.io/doc/rules/crossroads.html).

---
id: "senate"
title: Senate
description: Two-deck Raglan-style patience with 8 pre-placed Aces, 4 same-suit columns, and 8 row-dealt Reserve piles.
---

# Senate

| Property | Value |
| :--- | :--- |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 4 same-suit columns + 8 Reserve piles + 8 pre-placed Ace Foundations + Stock |
| **Building** | Down in same suit; same-suit sequences move together; any card fills empty columns |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/forty_thieves.eats` (`senate`) |

## Overview

**Senate** is a brisk two-deck Raglan-style patience in which all 8 Aces start on the Foundations, 4 tableau columns build down in suit with sequence movement, and 8 Reserve piles receive row deals of 8 cards from Stock (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** All 8 Aces start here; build **up in suit** to King.
2. **Tableau (4 columns):** Build **down in the same suit**. Descending same-suit runs move together; any card or run fills an empty column.
3. **Reserves (8 piles) & Stock:** No building onto Reserves; top cards play to Tableau or Foundations. Click Stock to deal 1 face-up card onto each of the 8 Reserves (no redeals).
4. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Raglan / Two-Deck variants.
- **PySolFC** (`[PySolFC]`): [Senate rules](https://pysolfc.sourceforge.io/doc/rules/senate.html).

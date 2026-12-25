---
id: "long_tail"
title: Long Tail
description: Single-deck Spider on 5 tableau columns paired with a shared Reserve pile.
---

# Long Tail

| Property | Value |
| :--- | :--- |
| **Family** | [Spider](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 5 tableau columns of 1 card + 1 Reserve (2 cards) + 4 Foundations + 45-card Stock |
| **Building** | Down regardless of suit; same-suit sequences move together; completed K→A suit runs clear |
| **Redeals** | None |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/spider.eats` (`long_tail`) |

## Overview

**Long Tail** is a single-deck [Spider](./spider.md) variant featuring 5 tableau columns (starting with 1 card each) and a shared Reserve pile (starting with 2 cards) that can hold any number of parked cards (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Tableau (5 columns):** Build **down regardless of suit**. Descending same-suit sequences move as a unit, and any card or legal sequence fills an empty column.
2. **Completed Runs (4 Foundations):** Complete 13-card same-suit sequences from King down to Ace automatically move to the Foundations.
3. **Reserve (1 pile):** Starts with 2 face-up cards. Any single card from the Tableau may be parked onto the Reserve, and the Reserve's top card may be played back onto any valid Tableau column.
4. **Stock:** Click Stock to deal 1 face-up card onto each of the 5 Tableau columns (9 deals total).
5. **Victory:** Clear all 4 same-suit K→A runs onto the Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): [Long Tail](https://goodsol.com/games/longtail.html).
- **PySolFC** (`[PySolFC]`): [Long Tail rules](https://pysolfc.sourceforge.io/doc/rules/longtail.html).

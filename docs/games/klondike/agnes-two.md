---
id: "agnes_two"
title: Agnes Two
description: Two-deck Agnes Bernauer with 10 open triangular columns, 10 row-dealt Reserve piles, and 8 wrapping Foundations.
---

# Agnes Two

| Property | Value |
| :--- | :--- |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 10 open triangular columns (1 to 10 cards) + 10 Reserve piles + 8 wrapping Foundations + Stock |
| **Building** | Down in alternating colors (wrapping A↔K); ordered sequences move |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/klondike.eats` (`agnes_two`) |

## Overview

**Agnes Two** expands classic Agnes Bernauer to two standard decks (104 cards). Fifty-five cards are dealt face-up into 10 triangular columns (1 to 10 cards), 10 cards seed 10 Reserve piles, and 1 starter card sets the wrapping base rank for the 8 suit Foundations (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Starter card sets the base rank; build **up in suit**, wrapping from King to Ace.
2. **Tableau (10 columns):** All dealt face-up. Build **down in alternating colors**, wrapping Ace to King. Ordered sequences move together; any card or sequence fills empty columns.
3. **Reserves (10 piles) & Stock:** Top card of each Reserve plays to Tableau or Foundations. Each Stock click deals 1 face-up card onto each of the 10 Reserve piles (no redeals).
4. **Victory:** Build all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Raglan / Agnes multi-deck variants.
- **PySolFC** (`[PySolFC]`): [Agnes Two rules](https://pysolfc.sourceforge.io/doc/rules/agnestwo.html).

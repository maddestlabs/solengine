---
id: "pitt_the_younger"
title: Pitt the Younger
description: Harder Churchill Solitaire with an 11-card Devil's Reserve playing directly to Foundations only.
---

# Pitt the Younger

| Property | Value |
| :--- | :--- |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 10 columns (1-2-3-4-5-5-4-3-2-1) + 11-card Devil's Reserve + 8 Foundations + Stock |
| **Building** | Down in alternating colors; Kings only on empty; Stock skips pure King sequences |
| **Redeals** | None |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/forty_thieves.eats` (`pitt_the_younger`) |

## Overview

**Pitt the Younger** is a demanding variant of Churchill Solitaire that expands the top "Devil's Six" Reserve to **11 cards** playable only directly to Foundations in stack order (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Build **up in suit** from Ace to King.
2. **Tableau (10 columns):** Build **down in alternating colors**. Ordered sequences move together; only **Kings** (or King-headed sequences) fill empty columns.
3. **Devil's Reserve (11 cards):** Top card plays directly to Foundations only.
4. **Stock:** Deals 1 face-up card onto each column **except** columns that consist of a single ordered sequence starting with a King (no redeals).
5. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Gypsy / Churchill variants.
- **PySolFC** (`[PySolFC]`): [Pitt the Younger rules](https://pysolfc.sourceforge.io/doc/rules/pitttheyounger.html).

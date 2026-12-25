---
id: "anno_domini"
title: Anno Domini
description: Year-encoded wrapping solitaire whose completed Foundations display the year 2026 (2-10-2-6).
---

# Anno Domini

| Property | Value |
| :--- | :--- |
| **Family** | [Canfield](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 4 wrapping alt-color columns + 4 Foundations + Stock/Waste |
| **Building** | Down in alternating colors (wrapping A ↔ K); Foundations up in suit (wrapping K ↔ A) |
| **Redeals** | 2 (3 passes) |
| **Seed Status** | `verified` |
| **Engine File** | `games/canfield.eats` (`anno_domini`) |

## Overview

**Anno Domini** is a clever calendar-themed patience in which the 4 Foundations start on ranks one higher than each digit of the year (with 10 representing 0), so that when all 4 Foundations are completed, their top cards spell out the year (`[PySolFC]`, `[GoodsolPGS]`). For deterministic replay, SolEngine configures the 4 Foundations for **2026** (base ranks **3, A, 3, 7** → finishing on **2, 10, 2, 6**).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** Start on base ranks **3, Ace, 3, 7** respectively; build **up in suit**, wrapping from King to Ace, until all 52 cards are placed.
2. **Tableau (4 columns):** Deal 1 card to each column. Build **down in alternating colors**, wrapping from Ace to King. Ordered sequences move together; any card or sequence fills an empty column.
3. **Stock & Waste:** Draw 1 card at a time; up to **2 redeals** (3 passes total).
4. **Victory:** Complete all 4 Foundations (top cards display 2-10-2-6).

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): [Anno Domini](https://goodsol.com/games/annodomini.html).
- **PySolFC** (`[PySolFC]`): [Anno Domini rules](https://pysolfc.sourceforge.io/doc/rules/annodomini.html).

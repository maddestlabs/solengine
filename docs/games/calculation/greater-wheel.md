---
id: "greater_wheel"
title: Greater Wheel
description: Four-deck expansion of Great Wheel (Kings excluded, 192 cards) with 32 odd/even by-twos suit foundations and 12×6 stacks.
---

# Greater Wheel

| Property | Value |
| :--- | :--- |
| **Family** | [Calculation](./calculation.md) |
| **Decks** | 4 (192 cards, Kings excluded) |
| **Layout** | 16 Odd Foundations (3-5-7-9-J) + 16 Even Foundations (2-4-6-8-10-Q) + Ace Castoff + 12 stacks of 6 |
| **Building** | Odd/Even +2 in suit; emptied stacks refill 6 cards; once Stock empties, build stacks down in suit |
| **Redeals** | None |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/calculation.eats` (`greater_wheel`) |

## Overview

**Greater Wheel** doubles [Great Wheel](./great-wheel.md) to four King-stripped decks (192 cards). Thirty-two suit foundations build upward by +2 (`3-5-7-9-J` and `2-4-6-8-10-Q`) alongside a 16-Ace castoff pile and 12 tableau stacks of 6 cards (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />

1. <ZoneRef zones="2-17">Odd Foundations (Z2–Z17)</ZoneRef> & <ZoneRef zones="18-33">Even Foundations (Z18–Z33)</ZoneRef>: Build 16 Odd piles (`3-5-7-9-J`) and 16 Even piles (`2-4-6-8-10-Q`) up by **+2 in suit**, and cast off all 16 Aces onto the <ZoneRef z="46">Ace Castoff Hub (Z46)</ZoneRef>.
2. <ZoneRef zones="34-45">Tableau (Z34–Z45)</ZoneRef>: 12 stacks of 6 cards; emptied stacks automatically refill with 6 cards from Waste/Stock. Once Stock empties, stacks may build **down in suit**.
3. <ZoneRef zones="0,1">Stock & Waste (Z0, Z1)</ZoneRef>: Draw 1 card at a time; no redeals.
4. **Victory:** Place all 192 cards onto the 32 foundations and Ace castoff.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Four-Deck / Calculation variants.
- **PySolFC** (`[PySolFC]`): [Greater Wheel rules](https://pysolfc.sourceforge.io/doc/rules/greaterwheel.html).

---
id: "admirals_patience"
title: Admiral's Patience
description: Four-deck General's Patience (Terrace with 16 same-suit wrapping Foundations and 11 tableau columns).
---

# Admiral's Patience

| Property | Value |
| :--- | :--- |
| **Family** | [Terrace](./README.md) |
| **Decks** | 4 (208 cards) |
| **Layout** | 11 auto-refilling tableau columns + 19-card Terrace Reserve + 16 Foundations + Stock/Waste |
| **Building** | Tableau down alternating colors (wrapping); Foundations up in suit (wrapping) |
| **Redeals** | None |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/terrace.eats` (`admirals_patience`) |

## Overview

**Admiral's Patience** is the four-deck expansion of [General's Patience](./generals-patience.md) (and the same-suit foundation sibling of [Empress of Italy](./empress-of-italy.md)). Sixteen Foundations build **up in suit** (wrapping K→A) from a dealt base rank, fed by 11 auto-refilling tableau columns and a 19-card Terrace Reserve (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (16 piles):** One starter card sets the base rank; build **up in suit**, wrapping from King to Ace (13 cards per pile).
2. **Tableau (11 columns):** Build **down in alternating colors**, wrapping from Ace to King (single cards only). Empty columns automatically refill from Waste or Stock.
3. **Terrace Reserve (19 cards):** Top card plays directly to Foundations only.
4. **Stock & Waste:** Draw 1 card at a time; no redeals.
5. **Victory:** Build all 208 cards onto the 16 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Terrace-type multi-deck variants.
- **PySolFC** (`[PySolFC]`): [Admiral's Patience rules](https://pysolfc.sourceforge.io/doc/rules/admiralspatience.html).

---
id: "circle_nine"
title: Circle Nine
description: Radial single-foundation patience where all 52 cards build into one wrapping sequence around 9 parking piles.
---

# Circle Nine

| Property | Value |
| :--- | :--- |
| **Family** | [Sir Tommy](./sir-tommy.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 1 central wrapping Foundation + 9 surrounding ring piles + Stock/Waste |
| **Building** | Central Foundation up +1 rank regardless of suit (K→A); park any card on ring piles |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/sir_tommy.eats` (`circle_nine`) |

## Overview

**Circle Nine** is a radial Numerica / Sir Tommy patience in which all 52 cards must be assembled into a **single** ascending wrapping sequence on the central Foundation, aided by 9 surrounding parking piles (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Central Foundation (1 pile):** Seeded with 1 starter card; build **up by +1 rank regardless of suit**, wrapping King to Ace.
2. **Ring Piles (9 piles):** Each starts with 1 face-up card. Any card from Waste may be parked on any ring pile regardless of rank, but once placed on a ring pile, its top card may **only** move to the central Foundation.
3. **Stock & Waste:** Draw 1 card at a time; no redeals.
4. **Victory:** Build all 52 cards onto the central Foundation.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Numerica / Sir Tommy variants.
- **PySolFC** (`[PySolFC]`): [Circle Nine rules](https://pysolfc.sourceforge.io/doc/rules/circlenine.html).

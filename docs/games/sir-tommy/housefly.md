---
id: "housefly"
title: Housefly
description: Generous cousin of Gnat with 6 parking piles, 4 pre-placed Aces, and 6 open single-card Reserves.
---

# Housefly

| Property | Value |
| :--- | :--- |
| **Family** | [Sir Tommy](./sir-tommy.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 4 pre-placed Ace Foundations + 6 parking piles + 6 single-card Reserves + Stock |
| **Building** | Foundations up in suit (A→K); park any drawn card on the 6 parking piles |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/sir_tommy.eats` (`housefly`) |

## Overview

**Housefly** expands [Gnat](./gnat.md) from 4 parking piles to **6 parking piles**, keeping the 4 pre-placed Aces (building up in suit) and 6 open single-card Reserve slots (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** All 4 Aces start on the Foundations; build **up in suit** to King.
2. **Parking Piles (6 piles):** Park any drawn Stock card on any parking pile regardless of rank; top cards play only to Foundations.
3. **Open Reserves (6 cards):** Available to play directly to Foundations at any time.
4. **Stock:** Draw 1 card at a time; no redeals.
5. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Numerica / Sir Tommy variants.
- **PySolFC** (`[PySolFC]`): [Housefly rules](https://pysolfc.sourceforge.io/doc/rules/housefly.html).

---
id: "gnat"
title: Gnat
description: Suit-building Numerica / Sir Tommy variant with 4 pre-placed Aces, 4 parking piles, and 6 open Reserves.
---

# Gnat

| Property | Value |
| :--- | :--- |
| **Family** | [Sir Tommy](./sir-tommy.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 4 pre-placed Ace Foundations + 4 parking piles + 6 single-card Reserves + Stock |
| **Building** | Foundations up in suit (A→K); park any drawn card on the 4 parking piles |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/sir_tommy.eats` (`gnat`) |

## Overview

**Gnat** blends [Sir Tommy](./sir-tommy.md) / Numerica with a 6-card open Reserve: all 4 Aces start on the suit-building Foundations, 6 cards sit face-up in single-card Reserve slots, and 4 parking piles hold drawn Stock cards (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** All 4 Aces start on the Foundations; build **up in suit** to King.
2. **Parking Piles (4 piles):** Park any drawn Stock card on any parking pile regardless of rank; top cards play only to Foundations.
3. **Open Reserves (6 cards):** Available to play directly to Foundations at any time.
4. **Stock:** Draw 1 card at a time; no redeals.
5. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Numerica / Sir Tommy variants.
- **PySolFC** (`[PySolFC]`): [Gnat rules](https://pysolfc.sourceforge.io/doc/rules/gnat.html).

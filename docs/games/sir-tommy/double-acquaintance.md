---
id: "double_acquaintance"
title: Double Acquaintance
description: Two-deck Acquaintance with 8 pre-placed Aces, 8 row-dealt reserve piles, and 2 redeals.
---

# Double Acquaintance

| Property | Value |
| :--- | :--- |
| **Family** | [Sir Tommy](./sir-tommy.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 8 pre-placed Ace Foundations + 8 row-dealt Reserve piles + Stock |
| **Building** | Foundations up from Ace to King regardless of suit; no tableau building |
| **Redeals** | 2 (non-shuffled gather) |
| **Seed Status** | `verified` |
| **Engine File** | `games/sir_tommy.eats` (`double_acquaintance`) |

## Overview

**Double Acquaintance** is the two-deck version of [Acquaintance](./acquaintance.md). All 8 Aces are placed onto the 8 Foundations at the start; cards are dealt in rows of 8 onto the 8 reserve piles, and up to 2 non-shuffled redeals are permitted (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** All 8 Aces start on the Foundations; build **up to King regardless of suit**.
2. **Reserve Piles (8 piles):** No building is permitted between reserve piles. Only exposed top cards may move directly to Foundations.
3. **Stock & Redeals:** Click Stock to deal 1 face-up card onto each of the 8 reserve piles. When Stock empties, gather the 8 piles back into Stock without shuffling for up to **2 redeals**.
4. **Victory:** Build all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): [Double Acquaintance](https://goodsol.com/games/doubleacquaintance.html).
- **PySolFC** (`[PySolFC]`): [Double Acquaintance rules](https://pysolfc.sourceforge.io/doc/rules/doubleacquaintance.html).

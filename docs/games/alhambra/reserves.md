---
id: "reserves"
title: Reserves
description: Alhambra variant with 4 deep 12-card Reserves and suitless ±1 wrapping Waste building (2 redeals).
---

# Reserves

| Property | Value |
| :--- | :--- |
| **Family** | [Alhambra](./alhambra.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 4 Ace Foundations + 4 King Foundations + 4 Reserves of 12 cards + Stock/Waste |
| **Building** | Foundations A→K and K→A in suit; Reserves build ±1 rank (any suit, wrapping) onto Waste |
| **Redeals** | 2 (3 passes) |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/alhambra.eats` (`reserves`) |

## Overview

**Reserves** adapts classic [Alhambra](./alhambra.md) by concentrating the reserve into **4 deep piles of 12 cards each** (48 cards) while relaxing Waste building so Reserve tops may play **±1 rank regardless of suit** (wrapping King ↔ Ace) onto the Waste (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Dual Foundations (8 piles):** 4 pre-placed Aces build **up in suit** (A→K); 4 pre-placed Kings build **down in suit** (K→A).
2. **4 Reserves (12 each):** Top cards play to Foundations or **±1 rank regardless of suit** (wrapping K↔A) onto the Waste.
3. **Stock & Waste:** Draw 1 card at a time; **2 redeals** allowed.
4. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Alhambra / Two-Deck variants.
- **PySolFC** (`[PySolFC]`): [Reserves rules](https://pysolfc.sourceforge.io/doc/rules/reserves.html).

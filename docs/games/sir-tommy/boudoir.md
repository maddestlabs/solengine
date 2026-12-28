---
id: "boudoir"
title: Boudoir
description: Four-row two-deck foundation patience (A→K up, 4 Queens, 4 Jacks, 10→A→K down) with 2 redeals.
---

# Boudoir

| Property | Value |
| :--- | :--- |
| **Family** | [Sir Tommy](./sir-tommy.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 4×4 Foundation grid (A→K up, 4 Queens, 4 Jacks, 10→A→K down) + Stock/Waste |
| **Building** | Direct Stock/Waste to Foundations |
| **Redeals** | 2 (3 passes) |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/sir_tommy.eats` (`boudoir`) |

## Overview

**Boudoir** is a fast-paced two-deck foundation patience arranged in four thematic rows: Aces building up to Kings, four pre-dealt Queens, four single-card Jack slots, and Tens building down through Ace to finish on Kings (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Four Foundation Rows (16 piles):**
   - **Row 1:** 4 piles built **up in suit** from Ace to King (52 cards).
   - **Row 2:** 4 pre-dealt **Queens** (one per suit, 4 cards).
   - **Row 3:** 4 empty slots accepting 1 **Jack** of each suit (4 cards).
   - **Row 4:** 4 piles built **down in suit** from 10 through Ace, wrapping to King (44 cards).
2. **Stock & Waste:** Draw 1 card at a time; **2 redeals** (3 passes total).
3. **Victory:** Place all 104 cards across the 4 foundation rows.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Two-Deck variants.
- **PySolFC** (`[PySolFC]`): [Boudoir rules](https://pysolfc.sourceforge.io/doc/rules/boudoir.html).

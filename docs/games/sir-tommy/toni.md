---
id: "toni"
title: Toni
description: Two-deck T-formation dual-foundation patience with 12 row-dealt piles, transferable Foundations, and 2 redeals.
---

# Toni

| Property | Value |
| :--- | :--- |
| **Family** | [Sir Tommy](./sir-tommy.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 4 Ace Foundations + 4 King Foundations + 12 row-dealt Reserve piles + Stock |
| **Building** | Foundations 1–4 up in suit (A→K), 5–8 down in suit (K→A); cards may transfer between Foundations |
| **Redeals** | 2 (non-shuffled gather) |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/sir_tommy.eats` (`toni`) |

## Overview

**Toni** arranges 8 Foundations (4 pre-placed Aces building up, 4 pre-placed Kings building down in suit) flanked by 12 row-dealt reserve piles. Cards may freely transfer between matching-suit Foundations, and up to 2 non-shuffled redeals are permitted (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Dual Foundations (8 piles):** 4 Aces build **up in suit** (A→K); 4 Kings build **down in suit** (K→A). Top cards may transfer between matching-suit Foundations.
2. **12 Reserve Piles:** No building on the tableau; top cards play to Foundations only.
3. **Stock & Redeals:** Click Stock to deal 1 card onto each of the 12 piles. Gather piles without shuffling for up to **2 redeals**.
4. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Two-Deck variants.
- **PySolFC** (`[PySolFC]`): [Toni rules](https://pysolfc.sourceforge.io/doc/rules/toni.html).

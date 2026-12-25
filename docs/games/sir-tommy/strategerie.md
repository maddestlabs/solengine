---
id: "strategerie"
title: Strategerie
description: Numerica / Sir Tommy enhanced with 4 single-card FreeCells fed from the Stock.
---

# Strategerie

| Property | Value |
| :--- | :--- |
| **Family** | [Sir Tommy](./sir-tommy.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 4 rank-up Foundations + 4 parking piles + 4 FreeCells + Stock |
| **Building** | Foundations up A→K regardless of suit; park Waste/FreeCell cards on 4 parking piles |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/sir_tommy.eats` (`strategerie`) |

## Overview

**Strategerie** adds **4 single-card FreeCells** to classic [Sir Tommy](./sir-tommy.md) / Numerica. Drawn Stock cards may be placed into a FreeCell instead of committing immediately to a parking pile, and FreeCell cards may later move to Foundations or parking piles (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** Build **up from Ace to King regardless of suit**.
2. **Parking Piles (4 piles):** Accept cards from Waste or FreeCells; top cards play only to Foundations.
3. **FreeCells (4 cells):** Each holds 1 card from Waste only (cards from parking piles cannot move to FreeCells); play out to Foundations or parking piles.
4. **Stock:** Draw 1 card at a time; no redeals.
5. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Numerica / Sir Tommy variants.
- **PySolFC** (`[PySolFC]`): [Strategerie rules](https://pysolfc.sourceforge.io/doc/rules/strategerie.html).

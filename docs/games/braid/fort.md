---
id: "fort"
title: Fort
description: Dual-foundation Braid variant with 4 pre-placed Aces (up), 4 pre-placed Kings (down), and a 21-card Central Braid.
---

# Fort

| Property | Value |
| :--- | :--- |
| **Family** | [Braid](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 4 Ace Foundations + 4 King Foundations + 21-card Braid + 8 Reserve Cells + Stock/Waste |
| **Building** | Foundations 1–4 up in suit (A→K), 5–8 down in suit (K→A) |
| **Redeals** | 2 (3 passes) |
| **Seed Status** | `verified` |
| **Engine File** | `games/braid.eats` (`fort`) |

## Overview

**Fort** adapts classic [Braid](./braid.md) into a dual-foundation patience: 4 Aces (building up) and 4 Kings (building down) are pre-dealt onto the 8 Foundations, and the central Braid holds **21 cards** instead of 20 (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Dual Foundations (8 piles):** 4 pre-placed Aces build **up in suit** (A→K); 4 pre-placed Kings build **down in suit** (K→A).
2. **Central Braid (21 cards) & Side Cells (8 cells):** The 4 left cells auto-refill from the Braid (then Waste); the 4 right cells accept single cards from Waste.
3. **Stock & Waste:** Draw 1 card at a time; **2 redeals** allowed.
4. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Braid / Napoleon variants.
- **PySolFC** (`[PySolFC]`): [Fort rules](https://pysolfc.sourceforge.io/doc/rules/fort.html).

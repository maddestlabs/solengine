---
id: "double_bisley"
title: Double Bisley
description: Two-deck Bisley with 16 dual Foundations and 24 open columns of 4 cards.
---

# Double Bisley

| Property | Value |
| :--- | :--- |
| **Family** | [Bisley](./bisley.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 24 open columns of 4 cards + 16 dual Foundations (8 Aces up, 8 Kings down) |
| **Building** | Up or down in same suit (non-wrapping); empty spaces stay empty |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/bisley.eats` (`double_bisley`) |

## Overview

**Double Bisley** is the two-deck expansion of classic [Bisley](./bisley.md). All 8 Aces are dealt onto the 8 upward Foundations at the start, and the remaining 96 cards are dealt face-up into 24 columns of 4 cards each (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Dual Foundations (16 piles):**
   - **8 Up Foundations:** Pre-seeded with all 8 Aces; build **up in suit** (A → K).
   - **8 Down Foundations:** Start empty; place any available **King** here and build **down in suit** (K → A) until meeting the matching Ace pile.
2. **Tableau (24 columns):** Only the top card of each column is playable. Build **up or down in the same suit** without wrapping (no K↔A).
3. **Empty Columns:** Empty columns remain empty permanently.
4. **Victory:** Move all 104 cards onto the 16 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Bisley / Baker's Dozen multi-deck variants.
- **PySolFC** (`[PySolFC]`): [Double Bisley rules](https://pysolfc.sourceforge.io/doc/rules/doublebisley.html).

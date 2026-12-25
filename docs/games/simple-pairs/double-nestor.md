---
id: "double_nestor"
title: Double Nestor
description: Two-deck open pairing puzzle with 10 columns of 10 cards and 4 Reserve cards.
---

# Double Nestor

| Property | Value |
| :--- | :--- |
| **Family** | [Simple Pairs](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 10 open columns of 10 cards + 4 Reserve cards + Cleared Pairs |
| **Building** | Pair exposed cards of identical rank |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/simple_pairs.eats` (`double_nestor`) |

## Overview

**Double Nestor** expands classic [Nestor](./nestor.md) to two standard decks (104 cards). One hundred cards are dealt face-up into 10 columns of 10 cards (rectified so no column begins with duplicate ranks), while the remaining 4 cards sit open in the Reserve (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Pairing:** Remove any two exposed cards of the **same rank** regardless of suit (from the tops of the 10 columns or the 4 Reserve cards).
2. **Empty Columns:** Cleared columns remain empty.
3. **Victory:** Clear all 104 cards into the Cleared Pairs pile.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): [Double Nestor](https://goodsol.com/games/doublenestor.html).
- **PySolFC** (`[PySolFC]`): [Double Nestor rules](https://pysolfc.sourceforge.io/doc/rules/doublenestor.html).

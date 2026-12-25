---
id: "foursome"
title: Foursome
description: Quartets-family clearing game on 6 ±1 alternating-color columns with 4 single-card Reserves and row-dealt Stock.
---

# Foursome

| Property | Value |
| :--- | :--- |
| **Family** | [Simple Pairs](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 6 tableau columns of 1 + 4 single-card Reserves + Cleared Quartets + 42-card Stock |
| **Building** | Tableau ±1 rank in alternating colors (single cards); 4 Reserves auto-clear four of a kind |
| **Redeals** | None |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/simple_pairs.eats` (`foursome`) |

## Overview

**Foursome** is a brisk Stock-fed cousin of Quartets. Six tableau columns build up or down in alternating colors while 4 single-card Reserve cells collect four-of-a-kind sets that automatically clear to the foundation (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Tableau (6 columns):** Build **up or down by ±1 rank in alternating colors**, moving single cards only; any card fills an empty column.
2. **Reserves (4 cells):** Each starts with 1 card and holds 1 card. Whenever all 4 Reserves hold cards of the **same rank**, all 4 automatically clear to the Foundation.
3. **Stock:** Click Stock to deal 1 face-up card onto each of the 6 tableau columns (no redeals).
4. **Victory:** Clear all 13 four-of-a-kind sets (52 cards).

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under One-Deck clearing variants.
- **PySolFC** (`[PySolFC]`): [Foursome rules](https://pysolfc.sourceforge.io/doc/rules/foursome.html).

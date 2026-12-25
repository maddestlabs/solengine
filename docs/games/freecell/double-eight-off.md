---
id: "double_eight_off"
title: Double Eight Off
description: Two-deck Eight Off with 12 open columns of 8 cards and 8 pre-filled FreeCells.
---

# Double Eight Off

| Property | Value |
| :--- | :--- |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 12 open columns of 8 cards + 8 pre-filled FreeCells + 8 Foundations |
| **Building** | Down in same suit; Kings only on empty columns |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/freecell.eats` (`double_eight_off`) |

## Overview

**Double Eight Off** expands classic [Eight Off](./eight-off.md) to two standard decks (104 cards). All 104 cards are dealt face-up at the start: 96 cards across 12 tableau columns of 8 cards each, and the remaining 8 cards filling all 8 FreeCells (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Build up in suit from Ace to King.
2. **Tableau (12 columns):** Build down in the **same suit** (e.g., 7♠ on 8♠). Ordered same-suit sequences may be moved as supermoves when sufficient empty FreeCells and empty columns are available.
3. **Empty Columns:** Only a **King** (or a valid same-suit sequence headed by a King) may fill an empty column.
4. **FreeCells (8 cells):** All 8 cells start occupied with 1 card each. Any empty cell holds 1 single card.
5. **Victory:** Build all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under FreeCell-type multi-deck variants.
- **PySolFC** (`[PySolFC]`): [Double Eight Off rules](https://pysolfc.sourceforge.io/doc/rules/doubleeightoff.html).

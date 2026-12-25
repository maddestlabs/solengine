---
id: "free_parking"
title: Free Parking
description: Bidirectional Montana / Gaps allowing cards to fill a gap either to the right of rank−1 or to the left of rank+1 in suit.
---

# Free Parking

| Property | Value |
| :--- | :--- |
| **Family** | [Gaps](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 4×13 open grid (4 Aces removed to create 4 gaps) |
| **Building** | Fill gaps with same-suit +1 right of neighbor OR −1 left of neighbor (2s in col 1) |
| **Redeals** | 2 (shuffled unlocked cards) |
| **Seed Status** | `verified` |
| **Engine File** | `games/gaps.eats` (`free_parking`) |

## Overview

**Free Parking** is a more flexible cousin of [Gaps / Montana](./gaps.md): in addition to placing the next higher same-suit card to the right of a neighbor, you may also place the **next lower same-suit card into a gap to the left** of a card (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **4×13 Grid:** All 52 cards are dealt face-up and the 4 Aces are removed to create 4 gaps.
2. **Filling Gaps:** Move any card into a gap if it is:
   - A **2** moving into Column 1,
   - The **same suit and 1 rank higher** than the card immediately to the gap's **left**, or
   - The **same suit and 1 rank lower** than the card immediately to the gap's **right**.
3. **Redeals:** Up to **2 redeals** shuffle all unlocked cards and re-deal them leaving 1 gap after each locked sequence.
4. **Victory:** Arrange all 4 suits in ascending `2..K` rows.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Montana / Gaps variants.
- **PySolFC** (`[PySolFC]`): [Free Parking rules](https://pysolfc.sourceforge.io/doc/rules/freeparking.html).

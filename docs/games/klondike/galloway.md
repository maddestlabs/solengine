---
id: "galloway"
title: Galloway
description: Seven-column cousin of Dumfries building in alternating colors on the same rank or one rank lower.
---

# Galloway

| Property | Value |
| :--- | :--- |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 7 tableau columns of 1 card + 4 Foundations + single-card Stock/Waste |
| **Building** | Alternating colors on same rank OR −1 rank; move top card or whole column |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/klondike.eats` (`galloway`) |

## Overview

**Galloway** is the tighter 7-column counterpart to [Dumfries](./dumfries.md): build alternating-color stacks on the **same rank or one rank lower**, moving either the top card or an entire column at once (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** Build **up in suit** from Ace to King.
2. **Tableau (7 columns):** Build in **alternating colors** on the **same rank or one rank lower**. Move either a single top card or an entire column; any card or whole column fills an empty space.
3. **Stock:** The top Stock card turns face-up automatically once played; no redeals.
4. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under One-Deck variants.
- **PySolFC** (`[PySolFC]`): [Galloway rules](https://pysolfc.sourceforge.io/doc/rules/galloway.html).

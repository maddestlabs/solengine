---
id: "palace"
title: Palace
description: Four-deck Beleaguered Castle / Castle Mount variant (208 cards) with 16 pre-placed Aces and 18 open columns.
---

# Palace

| Property | Value |
| :--- | :--- |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 4 (208 cards) |
| **Layout** | 18 open columns (12×11, 6×10) + 16 pre-placed Ace Foundations |
| **Building** | Down regardless of suit; same-suit sequences move together; Kings only on empty |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/beleaguered_castle.eats` (`palace`) |

## Overview

**Palace** is a monumental four-deck open [Beleaguered Castle](./beleaguered-castle.md) / Castle Mount patience (208 cards). All 16 Aces start on the Foundations while the remaining 192 cards are dealt face-up across 18 columns (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (16 piles):** All 16 Aces start on the Foundations; build **up in suit** to King.
2. **Tableau (18 open columns):** Build **down regardless of suit**. Descending **same-suit** sequences move together; only **Kings** (or King-headed same-suit sequences) fill empty columns.
3. **Victory:** Build all 208 cards onto the 16 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Beleaguered Castle multi-deck variants.
- **PySolFC** (`[PySolFC]`): [Palace rules](https://pysolfc.sourceforge.io/doc/rules/palace.html).

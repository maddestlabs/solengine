---
id: "vincent"
title: Vincent
description: Same-suit sequence variant of Bristol with 8 fans of 3, Kings on empty spaces, and 3 Stock-fed Reserves.
---

# Vincent

| Property | Value |
| :--- | :--- |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 8 fans of 3 cards + 3 Reserve piles + 4 Foundations + 28-card Stock |
| **Building** | Down in same suit; same-suit sequences move together; Kings only on empty spaces |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/fan.eats` (`vincent`) |

## Overview

**Vincent** adapts classic [Bristol](./bristol.md) to strict **same-suit** building: 8 three-card fans build down in suit with sequence movement and Kings filling empty spaces, backed by 3 Stock-fed Reserve piles and suit-up Foundations (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** Build **up in suit** from Ace to King.
2. **8 Fans (3 each):** Build **down in the same suit**; descending same-suit sequences move together; only **Kings** (or King-headed same-suit sequences) fill empty spaces.
3. **3 Reserve Piles & Stock:** Clicking Stock deals 1 card onto each of the 3 Reserve piles (no redeals); top cards play to Foundations or Fans.
4. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Fan / Bristol variants.
- **PySolFC** (`[PySolFC]`): [Vincent rules](https://pysolfc.sourceforge.io/doc/rules/vincent.html).

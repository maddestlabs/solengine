---
id: "double_golf"
title: Double Golf
description: Two-deck Golf with 9 open columns of 7 cards and strict King dead ends.
---

# Double Golf

| Property | Value |
| :--- | :--- |
| **Family** | [Golf](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 9 open columns of 7 cards + 1 Foundation + 40-card Stock |
| **Building** | ±1 rank regardless of suit; no wrapping (Kings are dead ends) |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/golf.eats` (`double_golf`) |

## Overview

**Double Golf** scales classic [Golf](./golf.md) to two standard decks. Sixty-three cards are dealt face-up into 9 columns of 7 cards each, 1 starter card is turned onto the Foundation, and the remaining 40 cards form the face-down Stock (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundation (1 pile):** Play exposed bottom cards from any of the 9 tableau columns that are **one rank higher or lower** than the top Foundation card, regardless of suit.
2. **Strict Ends:** Ranks do **not** wrap between King and Ace; **Kings are dead ends** (nothing may be played onto a King).
3. **Stock:** Click Stock to deal 1 fresh card onto the Foundation. No redeals.
4. **Victory:** Clear all 63 tableau cards onto the Foundation.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): [Double Golf](https://goodsol.com/games/doublegolf.html).
- **PySolFC** (`[PySolFC]`): [Double Golf rules](https://pysolfc.sourceforge.io/doc/rules/doublegolf.html).

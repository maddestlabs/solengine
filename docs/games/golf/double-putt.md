---
id: "double_putt"
title: Double Putt
description: Two-deck wrapping Golf with 9 open columns of 7 cards and King-to-Ace wrapping.
---

# Double Putt

| Property | Value |
| :--- | :--- |
| **Family** | [Golf](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 9 open columns of 7 cards + 1 Foundation + 40-card Stock |
| **Building** | ±1 rank regardless of suit, wrapping King ↔ Ace |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/golf.eats` (`double_putt`) |

## Overview

**Double Putt** is the two-deck counterpart to [Putt Putt](./putt-putt.md) (and the wrapping sibling of [Double Golf](./double-golf.md)). Sixty-three cards are dealt face-up into 9 columns of 7 cards each, with 1 starter card on the Foundation and 40 cards in the Stock (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundation (1 pile):** Play exposed bottom cards from any of the 9 tableau columns that are **one rank higher or lower** than the top Foundation card, regardless of suit.
2. **Wrapping Ranks:** Kings and Aces are consecutive — an **Ace** may be played on a **King**, and a **King** may be played on an **Ace** (and Queens may be played on Kings).
3. **Stock:** Click Stock to deal 1 fresh card onto the Foundation. No redeals.
4. **Victory:** Clear all 63 tableau cards onto the Foundation.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Golf-type variants.
- **PySolFC** (`[PySolFC]`): [Double Putt rules](https://pysolfc.sourceforge.io/doc/rules/doubleputt.html).

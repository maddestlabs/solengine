---
id: "spaces_and_aces"
title: Spaces and Aces
description: No-redeal 4×14 Montana where all 4 Aces remain in play to start ascending A-to-K rows.
---

# Spaces and Aces

| Property | Value |
| :--- | :--- |
| **Family** | [Gaps](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 4×14 open grid (col 1 starts empty, cols 2–14 hold all 52 cards including Aces) |
| **Building** | Fill gaps with Aces in col 1, or same-suit +1 right of neighbor |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/gaps.eats` (`spaces_and_aces`) |

## Overview

**Spaces and Aces** is a pure-skill, zero-redeal variant of [Gaps / Montana](./gaps.md) played on a 4×14 grid: rather than removing Aces to create gaps, all 52 cards are dealt into columns 2–14 leaving column 1 empty for the 4 Aces (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **4×14 Grid:** Column 1 starts empty; columns 2–14 hold all 52 cards face-up.
2. **Filling Gaps:** Move any **Ace** into an empty Column 1 space, or move the card of the **same suit and +1 higher rank** into a gap to the right of its predecessor. Kings block spaces to their right.
3. **No Redeals:** Zero redeals are permitted.
4. **Victory:** Arrange all 4 suits in ascending `A..K` rows across columns 1–13 (52 cards).

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Montana / Gaps variants.
- **PySolFC** (`[PySolFC]`): [Spaces and Aces rules](https://pysolfc.sourceforge.io/doc/rules/spacesandaces.html).

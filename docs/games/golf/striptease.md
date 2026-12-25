---
id: "striptease"
title: Striptease
description: Six-foundation Golf / Take Away puzzle where Queens sit at the bottom of 4 stacks and are skipped when building ±1 wrapping runs.
---

# Striptease

| Property | Value |
| :--- | :--- |
| **Family** | [Golf](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 4 stacks of 13 (Queen + 1 hidden + 11 face-up) + 6 Foundations |
| **Building** | ±1 rank regardless of suit, wrapping K↔A and skipping Queens (J↔K) |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/golf.eats` (`striptease`) |

## Overview

**Striptease** is a 6-foundation [Golf](./golf.md) / Take Away puzzle in which all 4 Queens sit at the bottom of 4 thirteen-card stacks, each covered by 1 hidden card and 11 face-up cards. Once all 44 upper face-up cards are cleared onto the 6 Foundations, the 4 hidden cards reveal for the finale (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (6 piles):** Start empty; any playable card may start an empty Foundation. Build **±1 rank regardless of suit**, wrapping **King ↔ Ace** and **skipping Queens** (so Jack and King are adjacent).
2. **Tableau (4 stacks of 13):** No moves between stacks. The 4 face-down cards above the Queens remain hidden until all 44 upper face-up cards have been cleared.
3. **Victory:** Move all 48 non-Queen cards onto the 6 Foundations, leaving only the 4 Queens.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Golf variants.
- **PySolFC** (`[PySolFC]`): [Striptease rules](https://pysolfc.sourceforge.io/doc/rules/striptease.html).

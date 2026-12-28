---
id: "open_peek"
title: Open Peek
description: Fully open Osmosis / Peek puzzle with all 4 reserve piles and all 35 remaining cards dealt face-up.
---

# Open Peek

| Property | Value |
| :--- | :--- |
| **Family** | [Osmosis](./osmosis.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 4 Osmosis Foundations + 4 open reserve piles of 4 + 35 open single-card reserves |
| **Building** | Osmosis rank-inheritance rule across 4 suit Foundations |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/osmosis.eats` (`open_peek`) |

## Overview

**Open Peek** is the pure-information open variant of [Peek](./peek.md) and [Osmosis](./osmosis.md). All 4 reserve piles of 4 cards and all 35 remaining cards are dealt face-up from the start, eliminating Stock luck entirely (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** One starter card sets the base rank on Foundation 1. Foundation 1 accepts any card of its suit. Each lower Foundation (2–4) starts with a card of the base rank in a new suit and may only accept ranks already present in the Foundation directly above it.
2. **Reserve Piles (4×4) & Open Reserve (35 cards):** All 51 remaining cards start face-up. Top cards of the 4 reserve piles and any of the 35 open reserve cards may play directly to Foundations at any time.
3. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): [Open Peek](https://goodsol.com/games/openpeek.html).
- **PySolFC** (`[PySolFC]`): [Open Peek rules](https://pysolfc.sourceforge.io/doc/rules/openpeek.html).

---
id: "dial"
title: Dial
description: One-redeal variant of German Clock building 13 four-card alternating-color clock foundations.
---

# Dial

| Property | Value |
| :--- | :--- |
| **Family** | [Clock](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 12 hour Foundations (A–Q) + 1 center King Foundation + Stock/Waste |
| **Building** | Each foundation builds 4 cards up in alternating colors (wrapping K→A) |
| **Redeals** | 1 (2 passes) |
| **Seed Status** | `verified` |
| **Engine File** | `games/clock.eats` (`dial`) |

## Overview

**Dial** is a tighter, one-redeal variant of [German Clock](./german-clock.md) in which each of the 12 hour piles (Ace through Queen) and the central King pile builds 4 cards upward in alternating colors without fixed suit patterns (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Clock Foundations (13 piles):** Each outer pile starts on its hour rank (`A=1` through `Q=12`) and the center starts on a King. Build each pile up by **+1 rank in alternating colors** (wrapping King to Ace) to 4 cards.
2. **Stock & Waste:** Draw 1 card at a time; **1 redeal** (2 passes total).
3. **Victory:** Complete all 13 four-card foundations (52 cards).

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Clock / One-Deck variants.
- **PySolFC** (`[PySolFC]`): [Dial rules](https://pysolfc.sourceforge.io/doc/rules/dial.html).

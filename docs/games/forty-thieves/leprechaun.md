---
id: "leprechaun"
title: Leprechaun
description: Two-deck Gypsy variant with 8 four-card face-down Reserves unlocked as their paired Foundations begin.
---

# Leprechaun

| Property | Value |
| :--- | :--- |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 8 columns of 3 (2 down, 1 up) + 8 paired 4-card face-down Reserves + 8 Foundations + Stock |
| **Building** | Down in alternating colors; ordered sequences move; any card fills empty columns |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/forty_thieves.eats` (`leprechaun`) |

## Overview

**Leprechaun** adds an unlocking twist to two-deck Gypsy: 8 four-card face-down Reserve stacks sit paired with the 8 Foundations, and each Reserve only begins flipping open once at least one card is played onto its paired Foundation (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Build **up in suit** from Ace to King.
2. **Paired Reserves (8×4):** Start face-down. Once a Foundation has at least 1 card, its paired Reserve's top card flips face-up and plays to Tableau or Foundations.
3. **Tableau (8×3):** Build **down in alternating colors**; ordered sequences move together; any card or sequence fills empty columns.
4. **Stock:** Click Stock to deal 1 face-up card onto each of the 8 columns (6 deals, no redeals).
5. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Gypsy / Two-Deck variants.
- **PySolFC** (`[PySolFC]`): [Leprechaun rules](https://pysolfc.sourceforge.io/doc/rules/leprechaun.html).

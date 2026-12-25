---
id: "mutual_acquaintance"
title: Mutual Acquaintance
description: Dual-foundation two-deck Acquaintance with 4 Aces up, 4 Kings down, 8 reserve piles, and 1 redeal.
---

# Mutual Acquaintance

| Property | Value |
| :--- | :--- |
| **Family** | [Sir Tommy](./sir-tommy.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 4 Ace Foundations + 4 King Foundations + 8 row-dealt Reserve piles + Stock |
| **Building** | Foundations 1–4 up (A→K), 5–8 down (K→A) regardless of suit; no tableau building |
| **Redeals** | 1 (non-shuffled gather) |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/sir_tommy.eats` (`mutual_acquaintance`) |

## Overview

**Mutual Acquaintance** is a dual-foundation cousin of [Double Acquaintance](./double-acquaintance.md). Four Aces and four Kings are pre-placed onto the 8 Foundations, cards are dealt in rows of 8 onto 8 reserve piles, and 1 non-shuffled redeal is allowed (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Dual Foundations (8 piles):** Foundations 1–4 start with 4 Aces and build **up to King regardless of suit**; Foundations 5–8 start with 4 Kings and build **down to Ace regardless of suit**.
2. **Reserve Piles (8 piles):** No building between reserve piles; top cards play only to Foundations.
3. **Stock & Redeal:** Click Stock to deal 1 face-up card onto each of the 8 reserve piles. Gather all 8 piles back into Stock without shuffling for **1 redeal**.
4. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): [Mutual Acquaintance](https://goodsol.com/games/mutualacquaintance.html).
- **PySolFC** (`[PySolFC]`): [Mutual Acquaintance rules](https://pysolfc.sourceforge.io/doc/rules/mutualacquaintance.html).

---
id: "sticko"
title: Sticko
description: David Parlett's 32-card Piquet-deck solitaire building all 32 cards onto 1 Foundation from a 16-card hand.
---

# Sticko

| Property | Value |
| :--- | :--- |
| **Family** | [Golf](./README.md) |
| **Decks** | 1 Piquet deck (32 cards: 7 through Ace high) |
| **Layout** | 16-card auto-refilling Hand + 1 Foundation + 15-card Stock |
| **Building** | +1 same suit, −1 same-color other suit, or same rank opposite color |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/golf.eats` (`sticko`) |

## Overview

**Sticko** is a clever 32-card Piquet-deck solitaire adapted from David Parlett's multiplayer game *Stucco*. From a 16-card open hand (auto-refilled from the 15-card Stock), players build all 32 cards onto a single Foundation using three distinct color/suit transitions (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Deck:** 32-card Piquet deck (`7, 8, 9, 10, J, Q, K, A` with Ace high).
2. **Foundation (1 pile):** Seeded with 1 starter card. Play any card from the 16-card Hand that is:
   - **+1 rank higher** in the **same suit**,
   - **−1 rank lower** in the **other suit of the same color**, or
   - The **same rank** in the **opposite color**.
3. **Auto-Refill:** Each card played from the Hand is automatically replaced from the 15-card Stock.
4. **Victory:** Play all 32 cards onto the Foundation.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under One-Deck / Stripped-Deck variants.
- **PySolFC** (`[PySolFC]`): [Sticko rules](https://pysolfc.sourceforge.io/doc/rules/sticko.html).

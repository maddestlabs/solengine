---
id: "blind_patience"
title: Blind Patience
description: Two-deck patience where all 40 tableau cards start face-down and any card may be parked atop a face-down card.
---

# Blind Patience

| Property | Value |
| :--- | :--- |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 10 columns of 4 face-down cards + 8 Foundations + Stock/Waste |
| **Building** | Face-up cards build down alternating colors; any single card may play onto a face-down card |
| **Redeals** | None |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/forty_thieves.eats` (`blind_patience`) |

## Overview

**Blind Patience** is a unique two-deck Forty Thieves variant in which all 40 tableau cards are dealt **face-down**. Players choose whether to click an exposed face-down card to turn it face-up or leave it face-down as a wild landing spot (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Build **up in suit** from Ace to King.
2. **Tableau (10 columns of 4):** All cards start face-down. Click an exposed face-down card to flip it face-up, or place **any** single card on top of a face-down card. Face-up cards move singly and build **down in alternating colors**; any single card fills an empty column.
3. **Stock & Waste:** Draw 1 card at a time; no redeals.
4. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Forty Thieves variants.
- **PySolFC** (`[PySolFC]`): [Blind Patience rules](https://pysolfc.sourceforge.io/doc/rules/blindpatience.html).

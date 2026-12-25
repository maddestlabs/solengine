---
id: "interment"
title: Interment
description: Two-deck same-suit Forty Thieves with 8 auto-refilling columns and 5 open Reserves fed by a 13-card Tomb stack.
---

# Interment

| Property | Value |
| :--- | :--- |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 8 auto-refilling columns + 5 open Reserves + 13-card Tomb stack + 8 Foundations + Stock/Waste |
| **Building** | Down in same suit (single cards); empty columns auto-refill from Stock |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/forty_thieves.eats` (`interment`) |

## Overview

**Interment** is a two-deck same-suit Forty Thieves variant featuring 8 auto-refilling tableau columns alongside 5 open single-card Reserves that automatically replenish from a 13-card face-down Tomb stack (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Build **up in suit** from Ace to King.
2. **Tableau (8 columns):** Build **down in the same suit** moving single cards only; empty columns immediately refill from Stock.
3. **5 Reserves & Tomb (13 cards):** Top card of each Reserve plays to Tableau or Foundations and is immediately replaced from the 13-card Tomb stack.
4. **Stock & Waste:** Draw 1 card at a time; no redeals.
5. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Two-Deck / Fan variants.
- **PySolFC** (`[PySolFC]`): [Interment rules](https://pysolfc.sourceforge.io/doc/rules/interment.html).

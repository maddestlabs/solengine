---
id: "double_fives"
title: Double Fives
description: Two-deck same-suit patience with 10×5 tableau, 2 Reserves, 5-card Pass 1 deals, and a Draw-1 redeal.
---

# Double Fives

| Property | Value |
| :--- | :--- |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 10 columns of 5 cards + 2 Reserves + 5-card Draw Hand + 8 Foundations + Stock |
| **Building** | Down in same suit (single cards only); any card fills empty columns |
| **Redeals** | 1 (Pass 1 deals 5 open cards at a time; Redeal draws 1 at a time) |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/forty_thieves.eats` (`double_fives`) |

## Overview

**Double Fives** deals one full deck into 10 face-up columns of 5 cards plus 2 open reserve cards, while the second deck forms the Stock. On the first pass, Stock deals **5 open cards at a time** (all 5 playable); on the single redeal, remaining cards are drawn **1 at a time** (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Build **up in suit** from Ace to King.
2. **Tableau (10×5) & Reserves (2):** Build **down in the same suit** moving single cards only; any card fills an empty column. Both reserve cards play to Tableau or Foundations at any time.
3. **Stock & Redeal:** Pass 1 deals 5 open cards at a time (unplayed cards are discarded on the next deal). Once Stock empties, gather discards for **1 redeal** drawn 1 card at a time to Waste.
4. **Victory:** Move all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Two-Deck variants.
- **PySolFC** (`[PySolFC]`): [Double Fives rules](https://pysolfc.sourceforge.io/doc/rules/doublefives.html).

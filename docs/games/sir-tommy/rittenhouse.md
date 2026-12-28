---
id: "rittenhouse"
title: Rittenhouse
description: Two-deck spatial puzzle where Foundations above columns 1–4 and 6–9 promote cards only from directly below or the center column.
---

# Rittenhouse

| Property | Value |
| :--- | :--- |
| **Family** | [Sir Tommy](./sir-tommy.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 4 Left Foundations (A→K) + 4 Right Foundations (K→A) + 9 Tableau columns |
| **Building** | Tableau ±1 rank regardless of suit (single cards); Foundations promote from directly below or center col 5 |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/sir_tommy.eats` (`rittenhouse`) |

## Overview

**Rittenhouse** is a distinctive two-deck spatial puzzle: 4 Ace-up Foundations sit above columns 1–4 and 4 King-down Foundations sit above columns 6–9 (all regardless of suit). Cards may only promote to a Foundation from **the column directly beneath it or from the center 5th column** (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (8 piles):** Left 4 build **up A→K** regardless of suit (fed only by columns 1–4 directly below or center column 5); right 4 build **down K→A** regardless of suit (fed only by columns 6–9 directly below or center column 5). Eligible cards auto-promote immediately.
2. **Tableau (9 columns):** After dealing all 104 cards row-by-row (auto-promoting during the deal), build **up or down ±1 rank regardless of suit**, moving single cards only; any single card fills an empty column.
3. **Victory:** Build all 104 cards onto the 8 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Two-Deck variants.
- **PySolFC** (`[PySolFC]`): [Rittenhouse rules](https://pysolfc.sourceforge.io/doc/rules/rittenhouse.html).

---
id: "microbe"
title: Microbe
description: Two-deck alternating-color Spider on 11 columns of 4 (D-U-D-U) assembling 8 complete K→A alternating-color runs.
---

# Microbe

| Property | Value |
| :--- | :--- |
| **Family** | [Spider](./README.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 11 columns of 4 cards (D-U-D-U) + 8 Foundations + 60-card Stock |
| **Building** | Down in alternating colors; ordered sequences move; completed K→A alt-color runs clear |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/spider.eats` (`microbe`) |

## Overview

**Microbe** is an alternating-color two-deck [Spider](./spider.md) variant played on 11 columns of 4 cards (dealt alternating face-down and face-up: `D-U-D-U`). Players assemble 8 complete 13-card King-to-Ace **alternating-color** runs (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Tableau (11×4):** Build **down in alternating colors**. Valid alternating-color sequences move together; any card or valid sequence fills an empty column.
2. **Completed Runs (8 Foundations):** Complete 13-card King-to-Ace alternating-color runs automatically clear to the Foundations.
3. **Stock:** Click Stock to deal 1 face-up card onto each of the 11 columns (no redeals).
4. **Victory:** Clear all 8 alternating-color K→A runs (104 cards).

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Spider variants.
- **PySolFC** (`[PySolFC]`): [Microbe rules](https://pysolfc.sourceforge.io/doc/rules/microbe.html).

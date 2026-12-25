---
id: "spider_web"
title: Spider Web
description: One-deck open Spider on 7 columns with a single FreeCell and unrestricted row deals.
---

# Spider Web

| Property | Value |
| :--- | :--- |
| **Family** | [Spider](./README.md) |
| **Inventor** | Thomas Warfield (*Pretty Good Solitaire*) |
| **Decks** | 1 (52 cards) |
| **Layout** | 7 open columns (three 4s, four 3s) + 1 FreeCell + 4 Foundations + 28-card Stock |
| **Building** | Down regardless of suit; same-suit sequences move together; completed K→A suit runs clear |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/spider.eats` (`spider_web`) |

## Overview

**Spider Web** is a brisk, open single-deck [Spider](./spider.md) variant featuring 7 face-up columns (24 cards), a **single FreeCell** for temporary storage, and row deals that are permitted even when columns are empty (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Tableau (7 open columns):** Build **down regardless of suit**; descending same-suit sequences move together; any card or valid sequence fills an empty column.
2. **FreeCell (1 cell):** Holds any single card temporarily.
3. **Completed Runs (4 Foundations):** Complete 13-card K→A same-suit runs auto-clear to Foundations.
4. **Stock:** Deals 1 face-up card onto each of the 7 columns (4 deals; empty columns allowed).
5. **Victory:** Clear all 4 same-suit K→A runs (52 cards).

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Spider variants.
- **PySolFC** (`[PySolFC]`): [Spider Web rules](https://pysolfc.sourceforge.io/doc/rules/spiderweb.html).

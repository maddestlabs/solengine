---
id: "trapdoor_spider"
title: Trapdoor Spider
description: Two-deck Spider with 10 Trapdoor Reserves that dump onto paired columns when Stock deals fresh Reserves.
---

# Trapdoor Spider

| Property | Value |
| :--- | :--- |
| **Family** | [Spider](./README.md) |
| **Inventor** | Thomas Warfield (*Pretty Good Solitaire*) |
| **Decks** | 2 (104 cards) |
| **Layout** | 10 columns of 3 (2 down, 1 up) + 10 Trapdoor Reserves + 8 Foundations + 64-card Stock |
| **Building** | Down regardless of suit; same-suit sequences move; completed K→A suit runs clear |
| **Redeals** | None |
| **Seed Status** | `placeholder` |
| **Engine File** | `games/spider.eats` (`trapdoor_spider`) |

## Overview

**Trapdoor Spider** combines two-deck [Spider](./spider.md) with Trapdoor's signature two-stage Stock deal: 10 single-card Reserves sit below the 10 tableau columns, and clicking Stock drops any remaining Reserve cards onto their paired columns before dealing 10 fresh Reserve cards (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Tableau (10×3):** Build **down regardless of suit**; descending same-suit sequences move together; any card or valid sequence fills an empty column.
2. **Completed Runs (8 Foundations):** Complete 13-card K→A same-suit runs auto-clear to Foundations.
3. **10 Trapdoor Reserves & Stock:** Play Reserve cards onto any valid Tableau column before clicking Stock. Clicking Stock drops unplayed Reserve cards onto their paired columns and deals 10 fresh Reserve cards.
4. **Victory:** Clear all 8 same-suit K→A runs (104 cards).

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Spider variants.
- **PySolFC** (`[PySolFC]`): [Trapdoor Spider rules](https://pysolfc.sourceforge.io/doc/rules/trapdoorspider.html).

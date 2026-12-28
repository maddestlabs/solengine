---
id: "tasmanian_patience"
title: Tasmanian Patience
description: Australian Patience with Draw-3 Stock and unlimited redeals.
---

# Tasmanian Patience

| Property | Value |
| :--- | :--- |
| **Family** | [Yukon](./README.md) |
| **Decks** | 1 (52 cards) |
| **Layout** | 7 open columns of 4 cards + 4 Foundations + 24-card Stock/Waste |
| **Building** | Down in same suit; free-stack Yukon moves; Kings only on empty columns |
| **Redeals** | Unlimited (Draw 3) |
| **Seed Status** | `verified` |
| **Engine File** | `games/yukon.eats` (`tasmanian_patience`) |

## Overview

**Tasmanian Patience** pairs [Australian Patience](./australian-patience.md)'s 7 open columns of 4 cards and same-suit free-stack Yukon movement with a classic **Draw-3 unlimited-redeal** Stock (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (4 piles):** Build **up in suit** from Ace to King.
2. **Tableau (7×4 open):** Build **down in the same suit**; move any face-up card together with every card on top of it; only **Kings** fill empty columns.
3. **Stock & Waste:** Draw 3 cards at a time with **unlimited redeals**.
4. **Victory:** Move all 52 cards onto the 4 Foundations.

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Yukon variants.
- **PySolFC** (`[PySolFC]`): [Tasmanian Patience rules](https://pysolfc.sourceforge.io/doc/rules/tasmanianpatience.html).

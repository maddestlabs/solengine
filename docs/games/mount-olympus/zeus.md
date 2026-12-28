---
id: "zeus"
title: Zeus
description: Regal variant of Mount Olympus dealing 4 cards per column and restricting empty columns to Kings and Queens.
---

# Zeus

| Property | Value |
| :--- | :--- |
| **Family** | [Mount Olympus](./mount-olympus.md) |
| **Decks** | 2 (104 cards) |
| **Layout** | 9 columns of 4 cards + 16 interval-2 Foundations (8 Aces, 8 Twos) + 52-card Stock |
| **Building** | Tableau down −2 in suit (ordered runs move); ONLY Kings or Queens fill empty columns |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/mount_olympus.eats` (`zeus`) |

## Overview

**Zeus** is a deeper, more strategic variant of [Mount Olympus](./mount-olympus.md): 4 cards are dealt face-up to each of the 9 tableau columns at the start, empty columns do not auto-refill, and **only Kings or Queens** (or valid −2 suit sequences headed by them) may fill empty spaces (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Foundations (16 piles):** All 8 Aces (`A-3-5-7-9-J-K`) and all 8 Twos (`2-4-6-8-10-Q`) start here; build **up by +2 in suit**.
2. **Tableau (9×4):** Build **down by −2 in suit**. Ordered −2 same-suit sequences move together; only **Kings or Queens** fill empty columns.
3. **Stock:** Deals 1 face-up card onto each of the 9 columns (no redeals).
4. **Victory:** Complete all 16 Foundations (104 cards).

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under Picture Gallery / Mount Olympus variants.
- **PySolFC** (`[PySolFC]`): [Zeus rules](https://pysolfc.sourceforge.io/doc/rules/zeus.html).

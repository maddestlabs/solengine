---
id: "miss_muffet"
title: Miss Muffet
description: Tighter 10-column variant of Curds and Whey building down in suit or grouping equal ranks.
---

# Miss Muffet

| Property | Value |
| :--- | :--- |
| **Family** | [Spider](./README.md) |
| **Inventor** | Bill Taylor |
| **Decks** | 1 (52 cards) |
| **Layout** | 10 open columns (two 6s, eight 5s) + 4 Foundations |
| **Building** | Down in suit OR equal rank; Kings only on empty; completed K→A suit runs clear |
| **Redeals** | None |
| **Seed Status** | `verified` |
| **Engine File** | `games/spider.eats` (`miss_muffet`) |

## Overview

**Miss Muffet** is the tighter 10-column counterpart to [Curds and Whey](./curds-and-whey.md). All 52 cards are dealt face-up across 10 columns (two of 6, eight of 5), and players may either build down in suit or group cards of equal rank (`[PySolFC]`, `[GoodsolPGS]`).

## Formal Rules

<GameLayoutDiagram />
1. **Tableau (10 open columns):** Build **down in the same suit** OR place **equal ranks** on top of each other. Valid sequences move together; only **Kings** (or King-headed sequences) fill empty columns.
2. **Completed Runs (4 Foundations):** Complete King-to-Ace same-suit sequences automatically clear to the Foundations.
3. **Victory:** Clear all 4 same-suit K→A runs (52 cards).

## References

- **Pretty Good Solitaire** (`[GoodsolPGS]`): Listed under One-Deck open puzzles.
- **PySolFC** (`[PySolFC]`): [Miss Muffet rules](https://pysolfc.sourceforge.io/doc/rules/missmuffet.html).

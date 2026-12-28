---
id: "poker_squares"
name: "Poker Squares"
aka: ["Poker Patience", "Poker Solitaire"]
family: "Poker Squares"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "grid_scoring"
status: "documented"
eatscript: "../../../games/poker_squares.eats"
video: null
---

# Poker Squares

> **One-line summary:** The timeless 5×5 poker-hand grid puzzle — place 25 drawn cards one by one to maximize the combined score of 10 simultaneous 5-card poker hands (5 rows + 5 columns).

| Field | Value |
| :--- | :--- |
| **Game ID** | `poker_squares` |
| **Family** | Poker Squares |
| **Decks** | 1 (25 cards drawn from a 52-card deck) |
| **Information Model** | Half-Open (cards turned 1 at a time from Stock) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/poker_squares.eats](../../../games/poker_squares.eats#L310-L364) |
| **Play Online** | [Play Poker Squares](https://solitaireengine.org/?game=poker_squares) |

---

## 1. History & Lineage

- **Classic Print Appearance:** One of the earliest grid-scoring solitaires, documented in `[MoreheadMottSmith1949]` and `[Parlett1979]` under *Poker Patience* and *Poker Squares*. Unlike clearing/building solitaires, every game lasts exactly 25 placements and plays like a push-your-luck combinatorial optimization puzzle.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deal:** Draw 1 card at a time from the shuffled 52-card Stock and place it into any empty cell of the **5×5 grid** (25 placements total; placed cards cannot move).
- **Scoring (10 Hands = 5 Rows + 5 Columns):** Standard American Poker Squares scoring `[MoreheadMottSmith1949]`:

| Poker Hand | Points |
| :--- | :---: |
| **Royal Flush** | `100` |
| **Straight Flush** | `75` |
| **Four of a Kind** | `50` |
| **Full House** | `25` |
| **Flush** | `20` |
| **Straight** | `15` |
| **Three of a Kind** | `10` |
| **Two Pair** | `5` |
| **One Pair** | `2` |

- **Victory Threshold:** Score **100+ points** across the 10 hands (expert play averages **130–160+ points**).

---

## 3. Solver Considerations

- **Core Strategy:** Dedicate **4 columns to the 4 suits** (aiming for four Flushes = `80` points) and use the **5 rows to collect Pairs / Full Houses / Four-of-a-Kind**, reserving the 5th column as a flexible wild/straight/overflow lane.

---

## 4. References
- `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[GoodsolPGS]`, `[PySolFC]`.

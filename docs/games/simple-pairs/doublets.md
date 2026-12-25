---
id: "doublets"
name: "Doublets"
aka: ["Twelve Piles", "Pairs Reserve"]
family: "Simple Pairs"
ancestor: "simple_pairs"
decks: 1
info_type: "half_open"
mechanic: "pairing"
status: "documented"
eatscript: "../../../games/simple_pairs.eats"
video: null
---

# Doublets

> **One-line summary:** 12 piles of 4 cards (top face-up) plus a 4-card Stock — clear exposed equal-rank pairs while empty piles automatically refill from Stock.

| Field | Value |
| :--- | :--- |
| **Game ID** | `doublets` |
| **Family** | [Simple Pairs Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (36 hidden tableau cards + 4 Stock cards) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/simple_pairs.eats](../../../games/simple_pairs.eats#L403-L445) |
| **Play Online** | [Play Doublets](https://solitaireengine.org/?game=doublets) |

---

## 1. History & Lineage

- **Origin:** Traditional hidden-pile pairing patience related to [Nestor](nestor.md) and *Memory*, substituting hidden 4-card stacks for Nestor's open columns `[Parlett1979]`, `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deal:** 48 cards dealt into **12 piles of 4** (only the top card of each pile starts face-up), plus **4 cards in Stock**.
- **Pairing:** Match any two exposed top cards of **equal rank** to discard both and flip the newly uncovered cards beneath. Empty piles automatically refill from Stock.
- **Victory:** Clear all 52 cards.

---

## 3. References
- `[Parlett1979]`, `[GoodsolPGS]`, `[PySolFC]`.

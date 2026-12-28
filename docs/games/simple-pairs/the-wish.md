---
id: "the_wish"
name: "The Wish"
aka:
  - "Wish Solitaire"
family: "Simple Pairs"
ancestor: "simple_pairs"
decks: 1
info_type: "open"
mechanic: "pairing"
status: "implemented"
eatscript: "../../../games/simple_pairs.eats"
---

# The Wish

> **One-line summary:** Classic 32-card Piquet-deck pairing patience (A and 7–K) across 8 four-card piles: discard exposed equal-rank pairs to clear all 32 cards and make a wish.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `the_wish` |
| **Family** | [Simple Pairs](./README.md) |
| **Decks** | 1 Piquet pack (32 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/simple_pairs.eats](../../../games/simple_pairs.eats) |
| **Play Online** | [Play The Wish](https://solitaireengine.org/?game=the_wish) |

---

## 1. History & Lineage

- **Lineage:** Traditional 32-card pairing game (folklore says clearing all 32 cards grants a wish), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 Piquet pack (32 cards: ranks 2–6 stripped, leaving `A, 7, 8, 9, 10, J, Q, K`).
- **Tableau:** 8 piles of 4 open cards each (all 32 cards dealt).
- **Discard:** 1 pile for cleared pairs.

### Play Mechanics
- **Pairing:** Discard any two exposed top cards of **equal rank** (regardless of suit).
- **No Moving:** Cards cannot be moved between piles; empty piles remain empty.

### Win & Loss Conditions
- **Victory:** All 32 cards discarded in 16 equal-rank pairs.
- **Loss / Deadlock:** No matching exposed top pairs remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Discard | Cleared pairs (win at 32 cards) |
| `1..8` | Tableau | 8 piles × 4 open Piquet cards |

### Callbacks & Shared Helpers
- `wish_eval`, `wish_pick`, `wish_can_target`, `wish_on_target`, and `wish_status` with `exclude_ranks: [2, 3, 4, 5, 6]` in [games/simple_pairs.eats](../../../games/simple_pairs.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (32 cards).
- **Search Profile:** Very short 16-pair search tree; resolves almost instantaneously.

---

## 5. References

- `[PySolFC]` — *The Wish* rules (`pysolfc.sourceforge.io/doc/rules/thewish.html`).
- `[WolterSolitaire]` — Politaire *The Wish* listing (`politaire.com/help/thewish`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

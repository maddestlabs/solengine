---
id: "ants"
name: "Ants"
aka: []
family: "Golf"
ancestor: "golf"
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/golf.eats"
---

# Ants

> **One-line summary:** Four-foundation Golf variant: 4 Foundations and 4 Tableau piles start with 1 card each; play ±1 rank onto any Foundation and deal 4 from Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `ants` |
| **Family** | [Golf](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/golf.eats](../../../games/golf.eats) |
| **Play Online** | [Play Ants](https://solitaireengine.org/?game=ants) |

---

## 1. History & Lineage

- **Lineage:** Compact four-foundation Golf clearing game documented in `[PySolFC]` and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Foundations:** 4 piles, each dealt 1 starter card face-up.
- **Tableau:** 4 piles, each dealt 1 card face-up (no building on Tableau).
- **Stock:** Remaining 44 cards face-down (11 deals of 4).

### Play Mechanics
- **Foundations:** Any exposed Tableau top card may be played onto any Foundation whose top card is **one rank higher or lower** regardless of suit (wrapping King ↔ Ace).
- **Stock:** Clicking Stock deals 1 face-up card onto each of the 4 Tableau piles. No redeals.

### Win & Loss Conditions
- **Victory:** All 52 cards are cleared onto the 4 Foundations.
- **Loss / Deadlock:** Stock is exhausted and no exposed card is ±1 rank of any Foundation.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 44 cards; 11 row-deals of 4 |
| `2..5` | Foundations | 4 starter cards; build ±1 rank regardless of suit |
| `6..9` | Tableau | 4 piles; no tableau building |

### Callbacks & Shared Helpers
- `ants_deal`, `ants_eval`, `ants_pick`, `ants_drop`, `ants_stock`, and `ants_status` in [games/golf.eats](../../../games/golf.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (44-card Stock).
- **Search Profile:** Tiny branching factor (at most 4 tableau tops × 4 foundations + stock deal) makes scripted search very fast.

---

## 5. References

- `[PySolFC]` — *Ants* rules (`pysolfc.sourceforge.io/doc/rules/ants.html`).
- `[WolterSolitaire]` — Politaire *Ants* listing (`politaire.com/help/ants`).

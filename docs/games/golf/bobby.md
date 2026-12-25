---
id: "bobby"
name: "Bobby"
aka: []
family: "Golf"
ancestor: "robert"
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/golf.eats"
---

# Bobby

> **One-line summary:** Two-foundation cousin of Robert where Waste cards play ±1 rank (wrapping K↔A regardless of suit) onto two Foundations across 3 Stock passes.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `bobby` |
| **Family** | [Golf](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/golf.eats](../../../games/golf.eats) |
| **Play Online** | [Play Bobby](https://solitaireengine.org/?game=bobby) |

---

## 1. History & Lineage

- **Lineage:** Forgiving two-foundation companion to [Robert](./robert.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Foundations:** 2 piles — Foundation 1 starts with 1 dealt face-up card; Foundation 2 starts **empty**.
- **Stock & Waste:** Remaining 51 cards in Stock; Draw 1 to Waste with **2 redeals** (3 passes total).

### Play Mechanics
- **Foundations:** Play the top Waste card onto either Foundation if it is **±1 rank** of the Foundation's top card (regardless of suit, **wrapping K↔A**). Any single Waste card may open the empty second Foundation.
- **Stock & Waste:** Turn 1 card at a time from Stock to Waste; recycle Waste into Stock up to 2 times.

### Win & Loss Conditions
- **Victory:** All 52 cards played onto the 2 Foundations.
- **Loss / Deadlock:** All 3 Stock passes exhausted with no legal plays remaining.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Foundations | Fnd 1 starts with 1 card; Fnd 2 starts empty |
| `2` | Waste | Top card plays to either Foundation |
| `3` | Stock | 51 cards; Draw 1, 2 redeals |

### Callbacks & Shared Helpers
- `bob_deal`, `bob_eval`, `bob_pick`, `bob_adj`, `bob_drop`, `bob_stock`, and `bob_status` in [games/golf.eats](../../../games/golf.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (51 Stock cards).
- **Search Profile:** Compact branching factor (at most 3 actions per state: play to Fnd 1, play to Fnd 2, or draw); choosing when to open the second Foundation is the core tactical decision.

---

## 5. References

- `[PySolFC]` — *Bobby* rules (`pysolfc.sourceforge.io/doc/rules/bobby.html`).
- `[WolterSolitaire]` — Politaire *Bobby* listing (`politaire.com/help/bobby`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

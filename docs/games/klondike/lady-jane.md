---
id: "lady_jane"
name: "Lady Jane"
aka: []
family: "Klondike"
ancestor: "big_harp"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Lady Jane

> **One-line summary:** Open two-deck Big Harp with Spider tableau building (down regardless of suit, move same-suit runs), Kings to empty, Draw 3 with 1 redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `lady_jane` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open (open tableau + face-down Stock) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Lady Jane](https://solitaireengine.org/?game=lady_jane) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Hybrid of [Big Harp](./big-harp.md) and [Spider](../spider/spider.md) tableau building, documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 10 columns dealt in a triangle (`[1, 2, 3, 4, 5, 6, 7, 8, 9, 10]` = 55 cards), **all dealt face-up**.
- **Stock:** Remaining 49 cards face-down.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down by rank **regardless of suit**, but only **same-suit** descending sequences may be moved together as a unit (Spider-style group movement). Only a **King** (or same-suit run headed by a King) may fill an empty column.
- **Stock & Waste:** Turn 3 cards at a time to Waste; **1 redeal** allowed (2 passes total).
- **Foundations:** Build up in suit from Ace to King (single cards).

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 49 cards; Draw 3 with 1 redeal |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | 8 piles, build up in suit A→K |
| `10..19` | Tableau | 10 open columns (`[1..10]`) |

### Callbacks & Shared Helpers
- `inq_eval`, `inq_can_pick`, `lj_can_drop`, `lj_stock`, and `d2_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (open 55-card tableau + 49-card Stock).
- **Search Profile:** Any-suit building makes uncovering Aces and building foundations significantly easier than Inquisitor despite having only 1 redeal.

---

## 5. References

- `[GoodsolPGS]` — *Lady Jane* rules (`goodsol.com/games/ladyjane.html`).
- `[PySolFC]` — *Lady Jane* rules (`pysolfc.sourceforge.io/doc/rules/ladyjane.html`).
- `[WolterSolitaire]` — Politaire *Lady Jane* listing (`politaire.com/help/ladyjane`).

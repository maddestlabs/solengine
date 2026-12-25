---
id: "pantagruel"
name: "Pantagruel"
aka: []
family: "Klondike"
ancestor: "double_klondike"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Pantagruel

> **One-line summary:** Two-deck 9-column Klondike triangle with any card filling empty spaces and a single-pass Draw-1 Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `pantagruel` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Pantagruel](https://solitaireengine.org/?game=pantagruel) |

---

## 1. History & Lineage

- **Lineage:** Single-pass, any-card-empty variant of [Double Klondike](./double-klondike.md) (paired with *Gargantua*), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 9 columns dealt in a triangle (`[1..9]` = 45 cards), only top cards face-up.
- **Stock:** Remaining 59 cards face-down.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered runs move together; **any** card or valid sequence fills an empty column.
- **Stock & Waste:** Draw 1 card at a time to Waste; no redeals.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 59 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | Build up in suit A→K |
| `10..18` | Tableau | 1–9 triangle |

### Callbacks & Shared Helpers
- `d9_eval`, `d9_pick`, `d9_drop_any`, `wh_stock`, `d9_te`, and `d2_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (36 hidden tableau cards + 59 hidden Stock cards).
- **Search Profile:** Unrestricted empty columns offset the single-pass Stock nicely, keeping win rates high.

---

## 5. References

- `[PySolFC]` — *Pantagruel* rules (`pysolfc.sourceforge.io/doc/rules/pantagruel.html`).
- `[WolterSolitaire]` — Politaire *Pantagruel* listing (`politaire.com/help/pantagruel`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

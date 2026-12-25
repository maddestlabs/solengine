---
id: "mcclellan"
name: "McClellan"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
---

# McClellan

> **One-line summary:** Classic two-deck Forty Thieves variant with 8 columns of 4 (top face-up), movable same-suit runs, and single-pass Draw-1 Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `mcclellan` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play McClellan](https://solitaireengine.org/?game=mcclellan) |

---

## 1. History & Lineage

- **Lineage:** Classic two-deck variant of [Forty Thieves](./forty-thieves.md) and [Josephine](./josephine.md) using 8 hidden-base columns of 4 cards with movable same-suit sequences, documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 8 columns of 4 cards each (32 dealt), only the top card of each column face-up.
- **Stock:** Remaining 72 cards face-down.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**; properly ordered same-suit descending runs move together as a unit. Any card or valid same-suit run may fill an empty column.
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
| `0` | Stock | 72 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | 8 piles, build up in suit A→K |
| `10..17` | Tableau | 8 columns of 4 (`[4×8]`), top face-up |

### Callbacks & Shared Helpers
- `mcc_eval`, `mcc_pick`, `mcc_drop`, `mcc_te`, `ft_on_stock`, and `ft_status` in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (24 hidden tableau cards + 72 hidden Stock cards).
- **Search Profile:** Sequence movement offsets the smaller 8-column layout, keeping same-suit runs compact and manageable.

---

## 5. References

- `[PySolFC]` — *McClellan* rules (`pysolfc.sourceforge.io/doc/rules/mcclellan.html`).
- `[WolterSolitaire]` — Politaire *McClellan* listing (`politaire.com/help/mcclellan`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

---
id: "malmaison"
name: "Malmaison"
aka: []
family: "Forty Thieves"
ancestor: "eighty_thieves"
decks: 4
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
---

# Malmaison

> **One-line summary:** Four-deck Josephine / Eighty Thieves variant by Thomas Warfield allowing ordered same-suit sequences to move together across 10 open 8-card columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `malmaison` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 4 (208 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `placeholder` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Malmaison](https://solitaireengine.org/?game=malmaison) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Sequence-moving counterpart to [Eighty Thieves](./eighty-thieves.md) (analogous to [Josephine](./josephine.md) vs. [Forty Thieves](./forty-thieves.md)), documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 4 standard 52-card decks (208 cards).
- **Tableau:** 10 open columns of 8 cards each (80 cards face-up).
- **Stock:** Remaining 128 cards face-down.
- **Foundations:** 16 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**; **ordered same-suit runs** may be moved together as a unit.
- **Empty Columns:** Any card or legal same-suit run may fill an empty tableau column.
- **Stock & Waste:** Draw 1 card at a time to Waste; **no redeals**.
- **Foundations:** Build up in suit from Ace to King across 16 piles.

### Win & Loss Conditions
- **Victory:** All 208 cards built onto the 16 Foundations (A→K in suit).
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 128 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..17` | Foundations | 16 piles, build up in suit A→K |
| `18..27` | Tableau | 10 open columns × 8 cards |

### Callbacks & Shared Helpers
- `ft4_eval`, `malm_pick`, `malm_drop`, `ft_on_stock`, and `ft4_status` in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (80 open tableau cards + 128 hidden Stock cards).
- **Search Profile:** Movable same-suit runs dramatically improve column clearing compared to *Eighty Thieves*, though the 4-deck single-pass Stock still requires disciplined column management.

---

## 5. References

- `[GoodsolPGS]` — *Malmaison* rules (`goodsol.com/games/malmaison.html`).
- `[PySolFC]` — *Malmaison* rules (`pysolfc.sourceforge.io/doc/rules/malmaison.html`).
- `[WolterSolitaire]` — Politaire *Malmaison* listing (`politaire.com/help/malmaison`).

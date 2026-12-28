---
id: "eighty_thieves"
name: "Eighty Thieves"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 4
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
---

# Eighty Thieves

> **One-line summary:** Four-deck Forty Thieves by Thomas Warfield with 10 open columns of 8 cards (80 dealt), 16 suit Foundations, single-card same-suit building, and a single-pass 128-card Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `eighty_thieves` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 4 (208 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `placeholder` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Eighty Thieves](https://solitaireengine.org/?game=eighty_thieves) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Four-deck scaling of [Forty Thieves](./forty-thieves.md) (doubling the deck count and tableau depth from 10×4 to 10×8), documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 4 standard 52-card decks (208 cards).
- **Tableau:** 10 open columns of 8 cards each (80 cards face-up).
- **Stock:** Remaining 128 cards face-down.
- **Foundations:** 16 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**; move **one card at a time**.
- **Empty Columns:** Any single card may fill an empty tableau column.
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
- `ft4_eval`, `et80_pick`, `et80_drop`, `ft_on_stock`, and `ft4_status` in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (80 open tableau cards + 128 hidden Stock cards).
- **Search Profile:** Extremely demanding single-card same-suit planning across 4 decks; opening empty columns early is critical for unburying Aces and building long same-suit ladders.

---

## 5. References

- `[GoodsolPGS]` — *Eighty Thieves* rules (`goodsol.com/games/eightythieves.html`).
- `[PySolFC]` — *Eighty Thieves* rules (`pysolfc.sourceforge.io/doc/rules/eightythieves.html`).
- `[WolterSolitaire]` — Politaire *Eighty Thieves* listing (`politaire.com/help/eightythieves`).

---
id: "kingsley"
name: "Kingsley"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Kingsley

> **One-line summary:** Reverse Klondike: 4 Foundations build DOWN in suit from King to Ace, while the 7-column triangle builds UP in alternating colors with Aces filling empty spaces.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `kingsley` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Kingsley](https://solitaireengine.org/?game=kingsley) |

---

## 1. History & Lineage

- **Lineage:** Rank-inverted counterpart to [Klondike](./klondike.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Tableau:** 7 columns dealt in a triangle (`[1..7]` = 28 cards), only top cards face-up.
- **Stock:** Remaining 24 cards face-down.
- **Foundations:** 4 empty piles.

### Play Mechanics
- **Foundations:** Build **down in suit** from **King to Ace** (`K → Q → ... → 2 → A`).
- **Tableau Building:** Build **up in alternating colors** (`A → 2 → ... → Q → K`); ordered ascending alternating-color runs move together; **Aces only** (or Ace-led runs) fill empty columns.
- **Stock & Waste:** Draw 1 card at a time to Waste with **unlimited redeals**.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (K→A in suit).
- **Loss / Deadlock:** No productive moves remain across the tableau and stock cycle.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 24 cards; Draw 1, unlimited redeals |
| `1` | Waste | Top card playable |
| `2..5` | Foundations | Build DOWN in suit K→A |
| `6..12` | Tableau | 1–7 triangle; build UP alt-color, Aces to empty |

### Callbacks & Shared Helpers
- `kgs_eval`, `kgs_pick`, `kgs_drop`, `k1_stock`, `klondike_on_turn_end`, and `klondike_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (21 hidden tableau cards + 24 Stock cards).
- **Search Profile:** Structurally isomorphic to Draw-1 Klondike under rank inversion (`r ↔ 14 − r`), giving a very high win rate.

---

## 5. References

- `[PySolFC]` — *Kingsley* rules (`pysolfc.sourceforge.io/doc/rules/kingsley.html`).
- `[WolterSolitaire]` — Politaire *Kingsley* listing (`politaire.com/help/kingsley`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

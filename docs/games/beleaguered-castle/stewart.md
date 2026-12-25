---
id: "stewart"
name: "Stewart"
aka: []
family: "Beleaguered Castle"
ancestor: "martha"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/beleaguered_castle.eats"
---

# Stewart

> **One-line summary:** Stricter Martha: 4 pre-placed Aces and 12 columns of 4 dealt alternating down/up/down/up, with single-card movement only.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `stewart` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Stewart](https://solitaireengine.org/?game=stewart) |

---

## 1. History & Lineage

- **Lineage:** Single-card-move variant of [Martha](./martha.md), documented in `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Foundations:** All 4 Aces are pre-placed on the 4 Foundations.
- **Tableau:** Remaining 48 cards are dealt into 12 columns of 4 cards each, alternating **face-down, face-up, face-down, face-up** from bottom to top.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**, moving **only single exposed cards** (no multi-card sequence moves). Any single card may fill an empty column.
- **Foundations:** Build up in suit from the pre-placed Aces to Kings.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `2..5` | Foundations | 4 pre-placed Aces; build up in suit to King |
| `6..17` | Tableau | 12 columns of 4 (down/up/down/up); single cards only |

### Callbacks & Shared Helpers
- `stw_pick`, `stw_drop` alongside `mar_eval`, `mar_deal`, `mar_te`, and `bc_std_status` in [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (24 face-down cards interleaved in the 12 columns).
- **Search Profile:** Single-card movement tightens Martha's tactics while keeping the branching factor compact for fast native search.

---

## 5. References

- `[PySolFC]` — *Stewart* rules (`pysolfc.sourceforge.io/doc/rules/stewart.html`).
- `[WolterSolitaire]` — Politaire *Stewart* listing (`politaire.com/help/stewart`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

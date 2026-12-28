---
id: "chinaman"
name: "Chinaman"
aka: []
family: "Klondike"
ancestor: "klondike_draw_3"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Chinaman

> **One-line summary:** Klondike building down in any suit except its own: 1–7 triangle, Kings to empty, Draw-3 Stock with 2 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `chinaman` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Chinaman](https://solitaireengine.org/?game=chinaman) |

---

## 1. History & Lineage

- **Lineage:** Different-suit variant of [Klondike (Draw 3)](./klondike.md) with 2 redeals, documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau:** 7 columns dealt in a Klondike triangle (`[1, 2, 3, 4, 5, 6, 7]` = 28 cards), only top cards face-up.
- **Stock:** Remaining 24 cards face-down.
- **Foundations:** 4 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down by rank in **any suit except its own**; ordered different-suit runs move together; only a **King** (or run headed by a King) may fill an empty column.
- **Stock & Waste:** Turn 3 cards at a time to Waste; up to **2 redeals** (3 passes total).
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 24 cards; Draw 3 with 2 redeals |
| `1` | Waste | Top card playable |
| `2..5` | Foundations | Build up in suit A→K |
| `6..12` | Tableau | 1–7 triangle; build down different suit |

### Callbacks & Shared Helpers
- `chm_pick`, `chm_drop` alongside `klondike_eval`, `bh_stock`, `klondike_on_turn_end`, `klondike_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (21 hidden tableau cards + 24 hidden Stock cards).
- **Search Profile:** Three valid destination suits per rank make Chinaman substantially easier to unlock than alternating-color Draw-3 Klondike.

---

## 5. References

- `[PySolFC]` — *Chinaman* rules (`pysolfc.sourceforge.io/doc/rules/chinaman.html`).
- `[WolterSolitaire]` — Politaire *Chinaman* listing (`politaire.com/help/chinaman`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

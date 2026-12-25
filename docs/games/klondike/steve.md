---
id: "steve"
name: "Steve"
aka: []
family: "Klondike"
ancestor: "carlton"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Steve

> **One-line summary:** Two-deck Carlton cousin with Spider-style tableau building: 8 open columns (`1..8`), build down regardless of suit, move same-suit runs, and deal 8 cards at a time from Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `steve` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Steve](https://solitaireengine.org/?game=steve) |

---

## 1. History & Lineage

- **Lineage:** Spider-building variant of [Carlton](./carlton.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 8 open columns dealt `[1..8]` (36 face-up cards).
- **Stock:** Remaining 68 cards face-down.
- **Foundations:** 8 empty suit piles (A→K).

### Play Mechanics
- **Tableau Building:** Build down **regardless of suit**; **ordered same-suit runs** move together; **any** card or valid run fills an empty column.
- **Stock:** Clicking the Stock deals 1 face-up card onto each of the 8 tableau columns (no redeals).
- **Foundations:** Build up in suit from Ace to King across 8 piles.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations.
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 68 cards; deals 8 per click |
| `2..9` | Foundations | 8 piles, build up in suit A→K |
| `10..17` | Tableau | 8 open columns `[1..8]` |

### Callbacks & Shared Helpers
- `stv_eval`, `stv_pick`, `stv_drop`, `stv_stock`, and `d2_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (36 open tableau cards + 68 Stock cards).
- **Search Profile:** Preferring same-suit drops preserves movable runs before each 8-card stock deal.

---

## 5. References

- `[PySolFC]` — *Steve* rules (`pysolfc.sourceforge.io/doc/rules/steve.html`).
- `[WolterSolitaire]` — Politaire *Steve* listing (`politaire.com/help/steve`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

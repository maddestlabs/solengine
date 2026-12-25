---
id: "smokey"
name: "Smokey"
aka: []
family: "Klondike"
ancestor: "klondike_draw_3"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Smokey

> **One-line summary:** Ann Edwards's same-color Klondike: build down in same color, move only same-suit runs together, Kings to empty, Draw 3 with 2 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `smokey` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Smokey](https://solitaireengine.org/?game=smokey) |

---

## 1. History & Lineage

- **Inventor:** Created by Ann Edwards, documented in `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.
- **Lineage:** Same-color sibling of [Klondike (Draw 3)](./klondike.md) and [Whitehead](./whitehead.md), pairing Whitehead's same-color building + same-suit group movement with classic Klondike's face-down 1–7 triangle and 2-redeal Draw-3 Stock.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau:** 7 columns dealt in a Klondike triangle (`[1, 2, 3, 4, 5, 6, 7]` = 28 cards), only top cards face-up.
- **Stock:** Remaining 24 cards face-down.
- **Foundations:** 4 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down by rank in **same color** (red on red, black on black), but only **same-suit** descending sequences may be moved together as a unit. Only a **King** (or same-suit run headed by a King) may fill an empty column.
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
| `6..12` | Tableau | 1–7 triangle; same-color down, same-suit runs move |

### Callbacks & Shared Helpers
- `smk_can_pick`, `smk_can_drop`, `bh_stock` alongside `klondike_eval`, `klondike_on_turn_end`, `klondike_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (21 hidden tableau cards + 24 hidden Stock cards).
- **Search Profile:** Tighter than Whitehead due to hidden cards and Kings-only empty columns, but handled natively via `pickSameSuit`.

---

## 5. References

- `[PySolFC]` — *Smokey* rules (`pysolfc.sourceforge.io/doc/rules/smokey.html`).
- `[WolterSolitaire]` — Politaire *Smokey* listing (`politaire.com/help/smokey`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

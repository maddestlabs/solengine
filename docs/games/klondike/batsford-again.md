---
id: "batsford_again"
name: "Batsford Again"
aka: []
family: "Klondike"
ancestor: "batsford"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Batsford Again

> **One-line summary:** Two-deck Batsford (1–10 triangle + 3-card King Reserve) relaxed with 1 redeal allowed through the Draw-1 Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `batsford_again` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Batsford Again](https://solitaireengine.org/?game=batsford_again) |

---

## 1. History & Lineage

- **Lineage:** One-redeal relaxation of [Batsford](./batsford.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 10 columns dealt in a triangle (`[1..10]` = 55 cards), top cards face-up.
- **King Reserve:** 1 empty reserve slot that can temporarily hold up to **3 Kings**.
- **Stock:** Remaining 49 cards face-down.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered runs move together; Kings only fill empty columns.
- **King Reserve:** Any exposed King may be parked in the King Reserve (up to 3 Kings); the top King may play back to an empty column.
- **Stock & Waste:** Draw 1 card at a time to Waste with **1 redeal** (2 passes total).
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 49 cards; Draw 1 with 1 redeal |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | Build up in suit A→K |
| `10..19` | Tableau | 1–10 triangle |
| `20` | King Reserve | Holds up to 3 Kings |

### Callbacks & Shared Helpers
- `bata_stock` alongside `d10_eval`, `bat_on_deal`, `bat_can_pick`, `bat_can_drop`, `bat_on_turn_end`, `d2_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (45 hidden tableau cards + 49 hidden Stock cards).
- **Search Profile:** Adding a second pass through the Stock dramatically improves solvability over single-pass Batsford.

---

## 5. References

- `[PySolFC]` — *Batsford Again* rules (`pysolfc.sourceforge.io/doc/rules/batsfordagain.html`).
- `[WolterSolitaire]` — Politaire *Batsford Again* listing (`politaire.com/help/batsfordagain`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

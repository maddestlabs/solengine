---
id: "inquisitor"
name: "Inquisitor"
aka: []
family: "Klondike"
ancestor: "big_harp"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Inquisitor

> **One-line summary:** Open two-deck Big Harp (1–10 triangle, all 55 cards face-up) building down in same suit with Draw 3 and 2 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `inquisitor` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open (open tableau + face-down Stock) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Inquisitor](https://solitaireengine.org/?game=inquisitor) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Same-suit open descendant of [Big Harp](./big-harp.md), documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 10 columns dealt in a triangle (`[1, 2, 3, 4, 5, 6, 7, 8, 9, 10]` = 55 cards), **all dealt face-up**.
- **Stock:** Remaining 49 cards face-down.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**; properly ordered same-suit descending runs move together as a unit. Only a **King** (or run headed by a King) may fill an empty column.
- **Stock & Waste:** Turn 3 cards at a time to Waste; up to **2 redeals** (3 passes total).
- **Foundations:** Build up in suit from Ace to King (single cards).

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 49 cards; Draw 3 with 2 redeals |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | 8 piles, build up in suit A→K |
| `10..19` | Tableau | 10 open columns (`[1..10]`) |

### Callbacks & Shared Helpers
- `inq_eval`, `inq_can_pick`, `inq_can_drop`, `bh_stock`, and `d2_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (55 open tableau cards + 49 hidden Stock cards).
- **Search Profile:** Same-suit building keeps the tableau branching factor tight, while 3 passes through the Stock provide enough cycling to resolve buried cards.

---

## 5. References

- `[GoodsolPGS]` — *Inquisitor* rules (`goodsol.com/games/inquisitor.html`).
- `[PySolFC]` — *Inquisitor* rules (`pysolfc.sourceforge.io/doc/rules/inquisitor.html`).
- `[WolterSolitaire]` — Politaire *Inquisitor* listing (`politaire.com/help/inquisitor`).

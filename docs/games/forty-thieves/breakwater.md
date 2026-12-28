---
id: "breakwater"
name: "Breakwater"
aka: []
family: "Forty Thieves"
ancestor: "interchange"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
---

# Breakwater

> **One-line summary:** Accessible Interchange: 7×7 alternating U-D-U-D-U-D-U tableau building down regardless of suit with movable descending runs.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `breakwater` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Breakwater](https://solitaireengine.org/?game=breakwater) |

---

## 1. History & Lineage

- **Lineage:** Any-suit relaxation of [Interchange](./interchange.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 7 columns of 7 cards each (49 dealt), alternating **face-up, face-down, face-up, face-down, face-up, face-down, face-up**.
- **Stock:** Remaining 55 cards face-down.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down by rank **regardless of suit**; descending sequences move together as a unit; only a **King** (or run headed by a King) may fill an empty column.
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
| `0` | Stock | 55 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | Build up in suit A→K |
| `10..16` | Tableau | 7×7 alternating U-D-U-D-U-D-U |

### Callbacks & Shared Helpers
- `bkw_pick`, `bkw_drop` alongside `intc_eval`, `intc_deal`, `ft_on_stock`, `intc_te`, and `ft_status` in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (21 interleaved hidden tableau cards + 55 hidden Stock cards).
- **Search Profile:** Relaxing Interchange from same-suit to any-suit transforms an ultra-tight classic into a brisk, winnable tactical puzzle.

---

## 5. References

- `[PySolFC]` — *Breakwater* rules (`pysolfc.sourceforge.io/doc/rules/breakwater.html`).
- `[WolterSolitaire]` — Politaire *Breakwater* listing (`politaire.com/help/breakwater`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

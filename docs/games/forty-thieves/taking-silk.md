---
id: "taking_silk"
name: "Taking Silk"
aka: []
family: "Forty Thieves"
ancestor: "thirty_six"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
---

# Taking Silk

> **One-line summary:** Two-deck Thirty-Six: 72 open cards across 12 columns of 6, building down regardless of suit with movable descending sequences.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `taking_silk` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Taking Silk](https://solitaireengine.org/?game=taking_silk) |

---

## 1. History & Lineage

- **Lineage:** Direct two-deck expansion of [Thirty-Six](./thirty-six.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 12 open columns of 6 cards each (72 cards face-up).
- **Stock:** Remaining 32 cards face-down.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down by rank **regardless of suit**; any descending sequence moves together as a unit; any card or valid sequence fills an empty column.
- **Stock & Waste:** Draw 1 card at a time to Waste; no redeals.
- **Foundations:** Build up in suit from Ace to King (single cards).

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 32 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | Build up in suit A→K |
| `10..21` | Tableau | 12 open columns of 6 (`[6×12]`) |

### Callbacks & Shared Helpers
- `tsk_eval`, `tsk_pick`, `tsk_drop`, `ft_on_stock`, and `ft_status` in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (32-card hidden Stock).
- **Search Profile:** Unrestricted any-suit descending sequence movement across 12 open columns yields very high solvability.

---

## 5. References

- `[PySolFC]` — *Taking Silk* rules (`pysolfc.sourceforge.io/doc/rules/takingsilk.html`).
- `[WolterSolitaire]` — Politaire *Taking Silk* listing (`politaire.com/help/takingsilk`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

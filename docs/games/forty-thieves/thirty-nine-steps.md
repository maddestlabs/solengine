---
id: "thirty_nine_steps"
name: "Thirty Nine Steps"
aka: ["Thirty-Nine Steps"]
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
---

# Thirty Nine Steps

> **One-line summary:** Accessible Forty Thieves dealt across 13 open columns of 3 cards each (39 dealt, 65 in Stock), Draw 1, 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `thirty_nine_steps` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Thirty Nine Steps](https://solitaireengine.org/?game=thirty_nine_steps) |

---

## 1. History & Lineage

- **Lineage:** Thirteen-column variant of [Forty Thieves](./forty-thieves.md) trading 10×4 depth for 13×3 breadth, documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 13 open columns of 3 cards each (39 cards face-up).
- **Stock:** Remaining 65 cards face-down.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**, moving one card at a time; any single card fills an empty column.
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
| `0` | Stock | 65 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | Build up in suit A→K |
| `10..22` | Tableau | 13 open columns of 3 (`[3×13]`) |

### Callbacks & Shared Helpers
- `tns_eval`, `tns_pick`, `tns_drop`, `ft_on_stock`, and `ft_status` in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (65-card hidden Stock).
- **Search Profile:** Three extra columns and shallower 3-card stacks make creating empty columns significantly easier than classic 10×4 Forty Thieves.

---

## 5. References

- `[PySolFC]` — *Thirty-Nine Steps* rules (`pysolfc.sourceforge.io/doc/rules/thirtyninesteps.html`).
- `[WolterSolitaire]` — Politaire *Thirty Nine Steps* listing (`politaire.com/help/thirtyninesteps`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

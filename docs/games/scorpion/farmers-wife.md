---
id: "farmers_wife"
name: "Farmer's Wife"
aka: []
family: "Scorpion"
ancestor: "three_blind_mice"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/scorpion.eats"
---

# Farmer's Wife

> **One-line summary:** Alternating-color Three Blind Mice: 10×5 Scorpion tableau (9 face-down in last 3 columns), 2-card Stock, free-stack alternating-color building.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `farmers_wife` |
| **Family** | [Scorpion](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/scorpion.eats](../../../games/scorpion.eats) |
| **Play Online** | [Play Farmer's Wife](https://solitaireengine.org/?game=farmers_wife) |

---

## 1. History & Lineage

- **Lineage:** Alternating-color counterpart of [Three Blind Mice](./three-blind-mice.md) (analogous to [Scorpion Tail](./scorpion-tail.md) for classic Scorpion), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau:** 10 columns of 5 cards each (50 dealt). The first 7 columns are all face-up; the last 3 columns each have 3 face-down cards beneath 2 face-up cards (9 hidden total).
- **Stock:** Remaining 2 cards face-down (deals 1 to each of the first 2 columns).
- **Foundations:** 4 empty slots for completed 13-card King-to-Ace alternating-color runs.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; any face-up card moves with every card on top of it (free-stack movement). Only a **King** (or stack headed by a King) may fill an empty column.
- **Foundations:** Completed 13-card King-to-Ace alternating-color runs automatically sweep to Foundations.

### Win & Loss Conditions
- **Victory:** All 4 complete King-to-Ace alternating-color runs swept to Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 2 reserve cards; deals to columns 1–2 |
| `2..5` | Foundations | 4 slots for completed K→A alternating-color runs |
| `6..15` | Tableau | 10 columns of 5 (first 7 open, last 3 have 3 face-down) |

### Callbacks & Shared Helpers
- `fw_drop`, `fw_te` alongside `tbm_eval`, `tbm_deal`, `tbm_pick`, `tbm_stock`, and `scorp_status` in [games/scorpion.eats](../../../games/scorpion.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (9 hidden cards in columns 8–10 + 2 Stock cards).
- **Search Profile:** Alternating-color free-stack building across 10 columns yields very high solvability and fast native search.

---

## 5. References

- `[PySolFC]` — *Farmer's Wife* rules (`pysolfc.sourceforge.io/doc/rules/farmerswife.html`).
- `[WolterSolitaire]` — Politaire *Farmer's Wife* listing (`politaire.com/help/farmerswife`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

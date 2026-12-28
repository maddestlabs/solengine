---
id: "sevastopol"
name: "Sevastopol"
aka: []
family: "Yukon"
ancestor: "kiev"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
---

# Sevastopol

> **One-line summary:** Jan Wolter's Kiev variant: 7 columns (`[4,4,4,3,3,3,3]`) plus a 28-card Stock (4 exact row-deals of 7), free-stack same-suit building.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `sevastopol` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Sevastopol](https://solitaireengine.org/?game=sevastopol) |

---

## 1. History & Lineage

- **Inventor:** Created by Jan Wolter for *Politaire* `[WolterSolitaire]` and also implemented in `[PySolFC]`.
- **Lineage:** Direct sibling of [Kiev](./kiev.md) (reducing four columns from 4 cards to 3 so the remaining 28-card Stock deals 4 exact rows of 7).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau:** 7 columns (`[4, 4, 4, 3, 3, 3, 3]` = 24 dealt), only top cards face-up.
- **Stock:** Remaining 28 cards face-down (4 exact row-deals of 7).
- **Foundations:** 4 empty slots for completed 13-card King-to-Ace same-suit runs.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**; any face-up card moves with every card on top of it (Yukon-style free-stack movement); Kings only fill empty columns.
- **Stock:** Clicking Stock deals 1 face-up card onto each of the 7 columns (empty columns allowed). No redeals.
- **Foundations:** Completed 13-card King-to-Ace same-suit runs automatically sweep to Foundations.

### Win & Loss Conditions
- **Victory:** All 4 complete King-to-Ace same-suit runs swept to Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 28 cards; 4 full row-deals of 7 |
| `2..5` | Foundations | 4 slots for completed K→A same-suit runs |
| `6..12` | Tableau | 7 columns (`[4,4,4,3,3,3,3]`), top face-up |

### Callbacks & Shared Helpers
- Reuses `kiev_eval`, `kiev_pick`, `kiev_drop`, `kiev_stock`, `kiev_te`, and `kiev_status` in [games/yukon.eats](../../../games/yukon.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (17 hidden tableau cards + 28 hidden Stock cards).
- **Search Profile:** Fewer initial hidden cards and 4 clean row-deals make Sevastopol slightly smoother to open up than Kiev.

---

## 5. References

- `[WolterSolitaire]` — Politaire *Sevastopol* listing (`politaire.com/help/sevastopol`).
- `[PySolFC]` — *Sevastopol* rules (`pysolfc.sourceforge.io/doc/rules/sevastopol.html`).

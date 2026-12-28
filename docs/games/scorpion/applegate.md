---
id: "applegate"
name: "Applegate"
aka: []
family: "Scorpion"
ancestor: "scorpion"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/scorpion.eats"
---

# Applegate

> **One-line summary:** Scorpion variant with 3 open Reserve cards: col 1 all face-up, cols 2–7 each have 2 face-down cards; free-stack same-suit building.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `applegate` |
| **Family** | [Scorpion](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/scorpion.eats](../../../games/scorpion.eats) |
| **Play Online** | [Play Applegate](https://solitaireengine.org/?game=applegate) |

---

## 1. History & Lineage

- **Lineage:** Distinct 7×7 + 3-reserve variant of [Scorpion](./scorpion.md) documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau:** 7 columns of 7 cards each (49 dealt). Column 1 is completely face-up; columns 2–7 each have their bottom 2 cards face-down (12 hidden total).
- **Reserve:** Remaining 3 cards dealt face-up into 3 open reserve slots (playable to Tableau at any time; cannot be refilled).
- **Foundations:** 4 empty slots for completed 13-card King-to-Ace same-suit runs.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**; any face-up card moves with every card on top of it (free-stack movement). Only a **King** (or stack headed by a King) may fill an empty column.
- **Foundations:** Completed 13-card King-to-Ace same-suit runs automatically sweep to Foundations.

### Win & Loss Conditions
- **Victory:** All 4 complete King-to-Ace same-suit runs swept to Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..2` | Open Reserve | 3 face-up reserve cards (no drop) |
| `3..6` | Foundations | 4 slots for completed K→A same-suit runs |
| `7..13` | Tableau | 7 columns of 7 (col 1 open, cols 2–7 bottom 2 face-down) |

### Callbacks & Shared Helpers
- `app_deal`, `app_eval`, `app_pick`, `app_drop`, `app_te`, and `app_status` in [games/scorpion.eats](../../../games/scorpion.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (12 hidden cards across columns 2–7).
- **Search Profile:** Having the 3 reserve cards immediately visible and individually playable gives stronger tactical control than classic Scorpion's 3-card Stock dump.

---

## 5. References

- `[PySolFC]` — *Applegate* rules (`pysolfc.sourceforge.io/doc/rules/applegate.html`).
- `[WolterSolitaire]` — Politaire *Applegate* listing (`politaire.com/help/applegate`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

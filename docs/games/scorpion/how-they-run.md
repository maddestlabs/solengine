---
id: "how_they_run"
name: "How They Run"
aka: []
family: "Scorpion"
ancestor: "three_blind_mice"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/scorpion.eats"
---

# How They Run

> **One-line summary:** Three Blind Mice with 2 reusable Free Cells: 10×5 Scorpion tableau (9 face-down in last 3 columns) plus 2 initially filled Free Cells.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `how_they_run` |
| **Family** | [Scorpion](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/scorpion.eats](../../../games/scorpion.eats) |
| **Play Online** | [Play How They Run](https://solitaireengine.org/?game=how_they_run) |

---

## 1. History & Lineage

- **Lineage:** FreeCell-enhanced descendant of [Three Blind Mice](./three-blind-mice.md), converting the 2 reserve cards into reusable Free Cells once played, documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau:** 10 columns of 5 cards each (50 cards). The first 7 columns are completely face-up; the last 3 columns each have 3 face-down cards beneath 2 face-up cards (9 hidden total).
- **Free Cells:** 2 single-card cells, initially dealt the remaining 2 cards face-up; reusable as Free Cells once emptied.
- **Foundations:** 4 empty slots for completed 13-card King-to-Ace same-suit runs.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**; any face-up card moves with every card resting on top of it (free-stack movement). Only a **King** (or stack headed by a King) may fill an empty column.
- **Free Cells:** Single exposed cards may move into an empty cell and play back onto a matching Tableau card.
- **Foundations:** Completed 13-card King-to-Ace same-suit runs sweep automatically to Foundations.

### Win & Loss Conditions
- **Victory:** All 4 complete King-to-Ace same-suit runs swept to Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Free Cells | 2 pre-filled reusable single-card cells |
| `2..5` | Foundations | 4 slots for completed K→A same-suit runs |
| `6..15` | Tableau | 10 columns of 5 (first 7 open, last 3 have 3 face-down) |

### Callbacks & Shared Helpers
- `htr_deal`, `htr_eval`, `htr_pick`, `htr_drop`, `htr_te`, and `htr_status` in [games/scorpion.eats](../../../games/scorpion.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (9 hidden cards in columns 8–10).
- **Search Profile:** Reusable Free Cells significantly boost solvability over classic Three Blind Mice by allowing buried Kings and aces to be unblocked.

---

## 5. References

- `[PySolFC]` — *How They Run* rules (`pysolfc.sourceforge.io/doc/rules/howtheyrun.html`).
- `[WolterSolitaire]` — Politaire *How They Run* listing (`politaire.com/help/howtheyrun`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

---
id: "ten_across"
name: "Ten Across"
aka: []
family: "Scorpion"
ancestor: "scorpion"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/scorpion.eats"
---

# Ten Across

> **One-line summary:** Symmetric 10×5 Scorpion with 2 pre-filled Free Cells and a V-shaped hidden card layout (`0,1,2,3,4,4,3,2,1,0`).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `ten_across` |
| **Family** | [Scorpion](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/scorpion.eats](../../../games/scorpion.eats) |
| **Play Online** | [Play Ten Across](https://solitaireengine.org/?game=ten_across) |

---

## 1. History & Lineage

- **Lineage:** Symmetric 10-column FreeCell/Scorpion hybrid documented in `[PySolFC]` and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau:** 10 columns of 5 cards each (50 dealt). Face-down card counts form a symmetric V-pattern across the 10 columns: `[0, 1, 2, 3, 4, 4, 3, 2, 1, 0]` (20 hidden cards total).
- **Free Cells:** Remaining 2 cards are dealt face-up into 2 reusable single-card Free Cells.
- **Foundations:** 4 empty slots for completed 13-card King-to-Ace same-suit runs.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**; any face-up card moves with every card on top of it (free-stack movement). Only a **King** (or stack headed by a King) may fill an empty column.
- **Free Cells:** Reusable single-card cells once emptied.
- **Foundations:** Completed 13-card King-to-Ace same-suit runs automatically sweep to Foundations.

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
| `6..15` | Tableau | 10×5 columns (`[0,1,2,3,4,4,3,2,1,0]` hidden) |

### Callbacks & Shared Helpers
- `ta_deal` alongside `htr_eval`, `htr_pick`, `htr_drop`, `htr_te`, and `htr_status` in [games/scorpion.eats](../../../games/scorpion.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (20 hidden cards in the center V).
- **Search Profile:** Outer open columns and 2 reusable Free Cells give clean leverage to excavate the deep center columns.

---

## 5. References

- `[PySolFC]` — *Ten Across* rules (`pysolfc.sourceforge.io/doc/rules/tenacross.html`).
- `[WolterSolitaire]` — Politaire *Ten Across* listing (`politaire.com/help/tenacross`).

---
id: "sarlacc"
name: "Sarlacc"
aka: []
family: "FreeCell"
ancestor: "freecell"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
---

# Sarlacc

> **One-line summary:** Jan Wolter's 6-cell open FreeCell variant: all 52 cards dealt face-up across 10 columns with 6 empty Free Cells, alternating-color descending builds, and supermoves.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `sarlacc` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Sarlacc](https://solitaireengine.org/?game=sarlacc) |

---

## 1. History & Lineage

- **Inventor:** Jan Wolter `[WolterSolitaire]`.
- **Lineage:** Six-cell open variant of [FreeCell](./freecell.md), documented across `[WolterSolitaire]` and `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Free Cells:** 6 empty single-card holding cells.
- **Tableau:** 10 open columns (`[6, 6, 5×8]` = 52 face-up cards).
- **Foundations:** 4 empty suit piles (A→K).

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered runs move via FreeCell supermove capacity; **any** card or valid sequence fills an empty column.
- **Free Cells:** Hold at most 1 card each.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..5` | Free Cells | 6 empty single-card cells |
| `6..9` | Foundations | Build up in suit A→K |
| `10..19` | Tableau | 10 open columns (`[6,6,5×8]`) |

### Callbacks & Shared Helpers
- `srl_eval`, `srl_pick`, `srl_drop`, and `srl_status` delegating to shared `fc_*` helpers in [games/freecell.eats](../../../games/freecell.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Fully open (52 visible cards).
- **Search Profile:** Six Free Cells and 10 short columns yield near-100% solvability in native FreeCell search.

---

## 5. References

- `[WolterSolitaire]` — Politaire *Sarlacc* listing (`politaire.com/help/sarlacc`).
- `[PySolFC]` — *Sarlacc* rules (`pysolfc.sourceforge.io/doc/rules/sarlacc.html`).

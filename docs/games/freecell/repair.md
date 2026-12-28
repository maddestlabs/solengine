---
id: "repair"
name: "Repair"
aka: []
family: "FreeCell"
ancestor: "freecell"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
---

# Repair

> **One-line summary:** Two-deck open FreeCell across 10 columns of 10 cards with 4 pre-filled Free Cells and movable alternating-color sequences.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `repair` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Repair](https://solitaireengine.org/?game=repair) |

---

## 1. History & Lineage

- **Lineage:** Two-deck open expansion of [FreeCell](./freecell.md) featuring 4 initially occupied cells and unrestricted ordered-run movement, documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards), all dealt **face-up**.
- **Tableau:** 10 open columns of 10 cards each (100 cards).
- **Free Cells:** 4 single-card cells, each initially dealt 1 of the remaining 4 cards.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; properly ordered alternating-color sequences move together freely between columns. Any card or valid sequence may fill an empty column.
- **Free Cells:** Each cell holds at most 1 single card.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..3` | Free Cells | 4 single-card cells (all 4 pre-filled on deal) |
| `4..11` | Foundations | 8 piles, build up in suit A→K |
| `12..21` | Tableau | 10 open columns of 10 (`[10×10]`) |

### Callbacks & Shared Helpers
- `rep_eval`, `rep_pick`, `rep_drop`, and `rep_status` in [games/freecell.eats](../../../games/freecell.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Opening up the 4 pre-filled Free Cells and an empty column early unlocks smooth two-deck foundation building.

---

## 5. References

- `[PySolFC]` — *Repair* rules (`pysolfc.sourceforge.io/doc/rules/repair.html`).
- `[WolterSolitaire]` — Politaire *Repair* listing (`politaire.com/help/repair`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

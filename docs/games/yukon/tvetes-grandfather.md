---
id: "tvetes_grandfather"
name: "Tvete's Grandfather"
aka:
  - "Grandfather (Tvete)"
family: "Yukon"
ancestor: "russian_solitaire"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
---

# Tvete's Grandfather

> **One-line summary:** Paul Olav Tvete's KPatience Yukon classic: 7 columns with uneven hidden bases building down in suit with free-stack moves, Kings on spaces, and 2 unshuffled gather-and-redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `tvetes_grandfather` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Tvete's Grandfather](https://solitaireengine.org/?game=tvetes_grandfather) |

---

## 1. History & Lineage

- **Origin:** Popularized by Paul Olav Tvete in KDE's *KPatience* (distinct from the two-deck *Grandfather* patience), documented across `[PySolFC]` and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Tableau:** All 52 cards dealt across 7 columns with uneven face-down base counts (`0, 2, 4, 6, 3, 5, 1` hidden) and remaining cards dealt face-up atop the 7 columns.
- **Foundations:** 4 empty suit piles (A→K).

### Play Mechanics
- **Tableau Building:** Build down in **same suit** with Yukon free-stack moves; **Kings only** fill empty columns.
- **Redeals:** Up to **2 unshuffled redeals**: clicking the redeal pile gathers all remaining tableau cards column-by-column and redeals them in the same pattern.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations.
- **Loss / Deadlock:** Both redeals exhausted with no legal moves remaining.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Redeal | 2 unshuffled gather-and-redeals |
| `2..5` | Foundations | Build up in suit A→K |
| `6..12` | Tableau | 7 columns; down same-suit free-stack, Kings empty |

### Callbacks & Shared Helpers
- `tgf_redeal_pattern`, `tgf_deal`, `tgf_drop`, `tgf_stock` paired with `chs_*` in [games/yukon.eats](../../../games/yukon.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (21 hidden tableau cards).
- **Search Profile:** Unshuffled redeals preserve ordered same-suit runs across passes.

---

## 5. References

- `[PySolFC]` — *Tvete's Grandfather* rules (`pysolfc.sourceforge.io/doc/rules/tvetesgrandfather.html`).
- `[WolterSolitaire]` — Politaire *Tvete's Grandfather* listing (`politaire.com/help/tvetesgrandfather`).

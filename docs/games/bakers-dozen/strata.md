---
id: "strata"
name: "Strata"
aka: []
family: "Baker's Dozen"
ancestor: "bakers_dozen"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/bakers_dozen.eats"
---

# Strata

> **One-line summary:** Two-deck open Baker's Dozen across 8 deep columns of 13 cards, building down alternating colors with 2 shuffled redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `strata` |
| **Family** | [Baker's Dozen](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `placeholder` |
| **Eatscript Source** | [games/bakers_dozen.eats](../../../games/bakers_dozen.eats) |
| **Play Online** | [Play Strata](https://solitaireengine.org/?game=strata) |

---

## 1. History & Lineage

- **Lineage:** Deep two-deck open column puzzle documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards), all dealt **face-up**.
- **Tableau:** 8 open columns of 13 cards each (`[13×8]`).
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**, moving one card at a time; any single card fills an empty column.
- **Redeals:** Up to **2 shuffled redeals** — gather all remaining tableau cards, shuffle, and re-deal across the 8 columns.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain after 2 redeals.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Shuffled Redeal | Up to 2 shuffled redeals |
| `2..9` | Foundations | Build up in suit A→K |
| `10..17` | Tableau | 8 open columns of 13 (`[13×8]`) |

### Callbacks & Shared Helpers
- `strt_eval`, `strt_pick`, `strt_drop`, `strt_redeal`, and `strt_status` in [games/bakers_dozen.eats](../../../games/bakers_dozen.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information before reshuffles).
- **Search Profile:** Deep 13-card columns require digging out Aces early; clearing a column opens up rapid alternating-color reorganizations.

---

## 5. References

- `[PySolFC]` — *Strata* rules (`pysolfc.sourceforge.io/doc/rules/strata.html`).
- `[WolterSolitaire]` — Politaire *Strata* listing (`politaire.com/help/strata`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

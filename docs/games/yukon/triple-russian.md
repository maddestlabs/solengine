---
id: "triple_russian"
name: "Triple Russian"
aka:
  - "Triple Russian Solitaire"
family: "Yukon"
ancestor: "double_russian"
decks: 3
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
---

# Triple Russian

> **One-line summary:** Three-deck Russian Solitaire dealing all 156 cards across 13 columns (`[6..18]`) with same-suit Yukon free-stack movement, Kings on spaces, and 12 suit Foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `triple_russian` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 3 (156 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `placeholder` |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Triple Russian](https://solitaireengine.org/?game=triple_russian) |

---

## 1. History & Lineage

- **Lineage:** Three-deck scaling of [Russian Solitaire](./russian-solitaire.md) and [Double Russian](./double-russian.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 3 standard 52-card decks (156 cards).
- **Tableau:** All 156 cards dealt across 13 columns (`[6..18]`), with `0..12` face-down base cards per column and the rest face-up.
- **Foundations:** 12 empty suit piles (A→K).
- **Stock:** None.

### Play Mechanics
- **Tableau Building:** Build down in **same suit** with Yukon free-stack moves; **Kings only** fill empty columns.
- **Foundations:** Build up in suit from Ace to King across 12 piles.

### Win & Loss Conditions
- **Victory:** All 156 cards built onto the 12 Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..11` | Foundations | 12 piles, build up in suit A→K |
| `12..24` | Tableau | 13 columns (`[6..18]` = 156 cards) |

### Callbacks & Shared Helpers
- `tyk_drop_suit` and shared `myk_*` helpers in [games/yukon.eats](../../../games/yukon.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (78 hidden base cards).
- **Search Profile:** Strict same-suit free-stack building across 156 cards has a very low natural win rate.

---

## 5. References

- `[PySolFC]` — *Triple Russian Solitaire* rules (`pysolfc.sourceforge.io/doc/rules/triplerussiansolitaire.html`).
- `[WolterSolitaire]` — Politaire *Triple Russian* listing (`politaire.com/help/triplerussian`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

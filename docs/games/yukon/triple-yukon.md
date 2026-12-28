---
id: "triple_yukon"
name: "Triple Yukon"
aka: []
family: "Yukon"
ancestor: "double_yukon"
decks: 3
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
---

# Triple Yukon

> **One-line summary:** Three-deck Yukon dealing all 156 cards across 13 columns (`[6..18]`) with alternating-color free-stack movement, Kings on spaces, and 12 suit Foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `triple_yukon` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 3 (156 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `placeholder` |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Triple Yukon](https://solitaireengine.org/?game=triple_yukon) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Three-deck scaling of [Yukon](./yukon.md) and [Double Yukon](./double-yukon.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 3 standard 52-card decks (156 cards).
- **Tableau:** All 156 cards dealt across 13 columns (`[6..18]`), with `0..12` face-down base cards per column and the rest face-up.
- **Foundations:** 12 empty suit piles (A→K).
- **Stock:** None.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors** with Yukon free-stack moves (any face-up card and all cards atop it move together); **Kings only** fill empty columns.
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
- `tyk_*` delegating to shared `myk_*` helpers in [games/yukon.eats](../../../games/yukon.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (78 hidden base cards).
- **Search Profile:** Very high free-stack branching factor across 13 columns (156 cards).

---

## 5. References

- `[PySolFC]` — *Triple Yukon* rules (`pysolfc.sourceforge.io/doc/rules/tripleyukon.html`).
- `[WolterSolitaire]` — Politaire *Triple Yukon* listing (`politaire.com/help/tripleyukon`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

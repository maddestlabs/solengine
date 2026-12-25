---
id: "quadruple_yukon"
name: "Quadruple Yukon"
aka: []
family: "Yukon"
ancestor: "triple_yukon"
decks: 4
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
---

# Quadruple Yukon

> **One-line summary:** Four-deck Yukon dealing all 208 cards across 16 columns (`[6..13, 13..20]`) with alternating-color free-stack movement, Kings on spaces, and 16 suit Foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `quadruple_yukon` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 4 (208 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `placeholder` |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Quadruple Yukon](https://solitaireengine.org/?game=quadruple_yukon) |

---

## 1. History & Lineage

- **Lineage:** Four-deck scaling of [Yukon](./yukon.md) and [Triple Yukon](./triple-yukon.md), documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 4 standard 52-card decks (208 cards).
- **Tableau:** All 208 cards dealt across 16 columns (`[6..13, 13..20]`), with `0..15` face-down base cards per column and the rest face-up.
- **Foundations:** 16 empty suit piles (A→K).
- **Stock:** None.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors** with Yukon free-stack moves; **Kings only** fill empty columns.
- **Foundations:** Build up in suit from Ace to King across 16 piles.

### Win & Loss Conditions
- **Victory:** All 208 cards built onto the 16 Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..15` | Foundations | 16 piles, build up in suit A→K |
| `16..31` | Tableau | 16 columns (`[6..13, 13..20]` = 208 cards) |

### Callbacks & Shared Helpers
- `qyk_*` delegating to shared `myk_*` helpers in [games/yukon.eats](../../../games/yukon.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (120 hidden base cards).
- **Search Profile:** Massive 4-deck free-stack branching across 16 columns (208 cards).

---

## 5. References

- `[GoodsolPGS]` — *Quadruple Yukon* rules (`goodsol.com/games/quadrupleyukon.html`).
- `[PySolFC]` — *Quadruple Yukon* rules (`pysolfc.sourceforge.io/doc/rules/quadrupleyukon.html`).
- `[WolterSolitaire]` — Politaire *Quadruple Yukon* listing (`politaire.com/help/quadrupleyukon`).

---
id: "quadruple_klondike"
name: "Quadruple Klondike"
aka: []
family: "Klondike"
ancestor: "triple_klondike"
decks: 4
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Quadruple Klondike

> **One-line summary:** Four-deck Klondike by Thomas Warfield with a 16-column triangle (1–16 = 136 cards), 16 suit Foundations, and a 72-card Draw-1 Stock with unlimited redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `quadruple_klondike` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 4 (208 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Quadruple Klondike](https://solitaireengine.org/?game=quadruple_klondike) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (popularized in *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Four-deck scaling of [Klondike](./klondike.md) and [Triple Klondike](./triple-klondike.md), documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 4 standard 52-card decks (208 cards).
- **Tableau:** 16 columns dealt in a triangle (`[1..16]` = 136 cards), only top cards face-up.
- **Stock:** Remaining 72 cards face-down.
- **Foundations:** 16 empty suit piles (A→K).

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered runs move together; **Kings only** fill empty columns.
- **Stock & Waste:** Draw 1 card at a time to Waste with **unlimited redeals**.
- **Foundations:** Build up in suit from Ace to King across 16 piles.

### Win & Loss Conditions
- **Victory:** All 208 cards built onto the 16 Foundations.
- **Loss / Deadlock:** No productive moves remain across the tableau and stock cycle.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Stock & Waste | 72 cards; Draw 1, unlimited redeals |
| `2..17` | Foundations | 16 piles, build up in suit A→K |
| `18..33` | Tableau | 1–16 triangle (136 cards) |

### Callbacks & Shared Helpers
- `qk_eval`, `qk_pick`, `qk_drop`, `k1_stock`, `qk_te`, and `qk_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (120 hidden tableau cards + 72 Stock cards).
- **Search Profile:** Deep 16-card right-hand columns make uncovering hidden cards the dominant early heuristic.

---

## 5. References

- `[GoodsolPGS]` — *Quadruple Klondike* rules (`goodsol.com/games/quadrupleklondike.html`).
- `[PySolFC]` — *Quadruple Klondike* rules (`pysolfc.sourceforge.io/doc/rules/quadrupleklondike.html`).
- `[WolterSolitaire]` — Politaire *Quadruple Klondike* listing (`politaire.com/help/quadrupleklondike`).

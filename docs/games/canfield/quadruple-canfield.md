---
id: "quadruple_canfield"
name: "Quadruple Canfield"
aka: []
family: "Canfield"
ancestor: "triple_canfield"
decks: 4
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/canfield.eats"
---

# Quadruple Canfield

> **One-line summary:** Four-deck Canfield with 16 wrapping suit Foundations, a 39-card auto-refilling Reserve, 8 alternating-color tableau columns, and Draw-3 Stock with unlimited redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `quadruple_canfield` |
| **Family** | [Canfield](./README.md) |
| **Decks** | 4 (208 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats) |
| **Play Online** | [Play Quadruple Canfield](https://solitaireengine.org/?game=quadruple_canfield) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Four-deck expansion of [Canfield](./canfield.md) and [Triple Canfield](./triple-canfield.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 4 standard 52-card decks (208 cards).
- **Foundations:** 16 piles; 1 starter card is dealt to Foundation 1 to set the wrapping **base rank**.
- **Reserve:** 39 cards (top face-up, auto-refills empty tableau columns).
- **Tableau:** 8 columns of 1 face-up card each.
- **Stock:** Remaining 160 cards face-down.

### Play Mechanics
- **Foundations:** Build up in suit from the dealt base rank, **wrapping K→A** (13 cards each).
- **Tableau Building:** Build down in **alternating colors** (wrapping A→K); ordered runs move together; empty spaces auto-refill from Reserve (and accept any card/run once Reserve clears).
- **Stock & Waste:** Draw 3 cards at a time to Waste with **unlimited redeals**.

### Win & Loss Conditions
- **Victory:** All 208 cards built onto the 16 Foundations.
- **Loss / Deadlock:** No productive moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Stock & Waste | 160 cards; Draw 3, unlimited redeals |
| `2..17` | Foundations | 16 piles; wrap K→A in suit from `BASE_RANK` |
| `18` | Reserve | 39 cards; auto-refills empty tableau |
| `19..26` | Tableau | 8 columns (alt-color wrap) |

### Callbacks & Shared Helpers
- `qcf_*` delegating to shared `mcf_*` helpers in [games/canfield.eats](../../../games/canfield.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (38 hidden Reserve cards + 160 Stock cards).
- **Search Profile:** Large 208-card horizon with 160 Stock cards; clearing the 39-card Reserve is the primary milestone.

---

## 5. References

- `[PySolFC]` — *Quadruple Canfield* rules (`pysolfc.sourceforge.io/doc/rules/quadruplecanfield.html`).
- `[WolterSolitaire]` — Politaire *Quadruple Canfield* listing (`politaire.com/help/quadruplecanfield`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

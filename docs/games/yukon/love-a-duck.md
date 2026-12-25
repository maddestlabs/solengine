---
id: "love_a_duck"
name: "Love a Duck"
aka: []
family: "Yukon"
ancestor: "yukon"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
---

# Love a Duck

> **One-line summary:** Jan Wolter's open-information Yukon variant dealing all 52 cards face-up across 11 columns with alternating-color free-stack movement and Kings-only empty spaces.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `love_a_duck` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Love a Duck](https://solitaireengine.org/?game=love_a_duck) |

---

## 1. History & Lineage

- **Inventor:** Jan Wolter `[WolterSolitaire]`.
- **Lineage:** Open-information 11-column variant of [Yukon](./yukon.md), documented across `[WolterSolitaire]` and `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Tableau:** All 52 cards dealt face-up across 11 open columns (`[5×8, 4×3]`).
- **Foundations:** 4 empty suit piles (A→K).

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors** with Yukon free-stack moves (any face-up card and all cards atop it move together); **Kings only** fill empty columns.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `2..5` | Foundations | Build up in suit A→K |
| `6..16` | Tableau | 11 open columns (`[5×8, 4×3]`) |

### Callbacks & Shared Helpers
- `lad_eval`, `lad_pick`, `lad_drop`, and `chs_status` in [games/yukon.eats](../../../games/yukon.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Fully open (52 visible cards).
- **Search Profile:** Short 4–5 card open columns with alternating-color free-stack moves yield fast native solves.

---

## 5. References

- `[WolterSolitaire]` — Politaire *Love a Duck* listing (`politaire.com/help/loveaduck`).
- `[PySolFC]` — *Love a Duck* rules (`pysolfc.sourceforge.io/doc/rules/loveaduck.html`).

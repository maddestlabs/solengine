---
id: "double_yukon"
name: "Double Yukon"
aka: []
family: "Yukon"
ancestor: "yukon"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
video: null
---

# Double Yukon

> **One-line summary:** Two-deck Yukon across 10 tableau columns (104 cards dealt `[5, 7, 8, 9, 10, 11, 12, 13, 14, 15]`) with alternating-color free-stack movement and Kings-only spaces.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `double_yukon` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open *(45 face-down, 59 face-up)* |
| **Status** | `implemented` |
| **Seed Status** | `placeholder` |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Double Yukon](https://solitaireengine.org/?game=double_yukon) |

---

## 1. History & Lineage

- **Nomenclature & Reference Coverage:** Documented in `[PySolFC]`, `[WolterSolitaire]` (Politaire), and `[GoodsolPGS]`.
- **Lineage:** Standard two-deck expansion of [Yukon](./yukon.md), paired with its same-suit sibling [Double Russian](./double-russian.md).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau (10 columns):** All 104 cards dealt in `[5, 7, 8, 9, 10, 11, 12, 13, 14, 15]` (column 1 has 0 face-down + 5 face-up; columns 2–10 have `1..9` face-down + 6 face-up each) `[GoodsolPGS]`.
- **Foundations (8 piles):** Start empty. No Stock or Waste.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau:** Build down in **alternating colors**; any face-up card moves with all cards stacked above it regardless of sequence; **Kings only** fill empty spaces `[PySolFC]`.

### Win & Loss Conditions
- **Victory:** All 104 cards moved to the 8 Foundations.
- **Loss / Deadlock:** No productive legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..7` | Foundations | 8 suit-up A→K foundations |
| `8..17` | Tableau | 10 columns (`[5,7,8,9,10,11,12,13,14,15]`), alt-color down, free-stack, Kings only to empty |

### Callbacks & Shared Helpers
- `on_deal`: `dyk_deal` — sets `0..9` face-down cards across `10..19`.
- `eval_heuristic`: `dyk_eval`.
- `can_pick` / `can_drop`: `dyk_pick` / `dyk_drop_alt`.
- `on_turn_end`: `dyk_te`.
- `get_status`: `dyk_status` — victory at 104 foundation cards.

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (45 hidden tableau cards).
- **Search Profile:** High branching factor across 10 columns and 104 cards, supported natively via `AnyFaceUp` + `AltColor` in `solitaire_solver.cpp`.

---

## 5. References

- `[PySolFC]` — PySolFC Rules for *Double Yukon* (`doubleyukon.html`).
- `[WolterSolitaire]` — Politaire Rules for *Double Yukon* (`politaire.com/help/doubleyukon`).
- `[GoodsolPGS]` — Pretty Good Solitaire Rules for *Double Yukon* (`goodsol.com/games/doubleyukon.html`).

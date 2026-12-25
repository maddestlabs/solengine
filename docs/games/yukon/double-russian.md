---
id: "double_russian"
name: "Double Russian"
aka: ["Double Russian Solitaire"]
family: "Yukon"
ancestor: "russian_solitaire"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
video: null
---

# Double Russian

> **One-line summary:** Two-deck Russian Solitaire across 10 tableau columns (104 cards dealt `[5, 7, 8, 9, 10, 11, 12, 13, 14, 15]`) with same-suit free-stack building and Kings-only spaces.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `double_russian` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open *(45 face-down, 59 face-up)* |
| **Status** | `implemented` |
| **Seed Status** | `placeholder` |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Double Russian](https://solitaireengine.org/?game=double_russian) |

---

## 1. History & Lineage

- **Nomenclature & Reference Coverage:** Documented as *Double Russian* in `[WolterSolitaire]` (Politaire) and `[GoodsolPGS]`, and as *Double Russian Solitaire* in `[PySolFC]`.
- **Lineage:** Two-deck expansion of [Russian Solitaire](./russian-solitaire.md) and same-suit counterpart to [Double Yukon](./double-yukon.md).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau (10 columns):** All 104 cards dealt in `[5, 7, 8, 9, 10, 11, 12, 13, 14, 15]` (`0..9` face-down cards beneath face-up cards).
- **Foundations (8 piles):** Start empty. No Stock or Waste.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau:** Build down in the **same suit**; any face-up card moves with all cards stacked above it regardless of sequence; **Kings only** fill empty spaces `[PySolFC]`.

### Win & Loss Conditions
- **Victory:** All 104 cards moved to the 8 Foundations.
- **Loss / Deadlock:** No productive legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..7` | Foundations | 8 suit-up A→K foundations |
| `8..17` | Tableau | 10 columns (`[5,7,8,9,10,11,12,13,14,15]`), same-suit down, free-stack, Kings only to empty |

### Callbacks & Shared Helpers
- `on_deal`: `dyk_deal`.
- `eval_heuristic`: `dyk_eval`.
- `can_pick` / `can_drop`: `dyk_pick` / `dyk_drop_suit`.
- `on_turn_end`: `dyk_te`.
- `get_status`: `dyk_status`.

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (45 hidden tableau cards).
- **Search Profile:** Tighter than Double Yukon due to same-suit building across 10 columns; supported natively via `AnyFaceUp` + `SameSuit` in `solitaire_solver.cpp`.

---

## 5. References

- `[PySolFC]` — PySolFC Rules for *Double Russian Solitaire* (`doublerussiansolitaire.html`).
- `[WolterSolitaire]` — Politaire Rules for *Double Russian* (`politaire.com/help/doublerussian`).
- `[GoodsolPGS]` — Pretty Good Solitaire game catalog (*Double Russian*).

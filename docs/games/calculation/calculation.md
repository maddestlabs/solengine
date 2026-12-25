---
id: "calculation"
name: "Calculation"
aka: ["Broken Intervals", "Hopscotch"]
family: "Calculation"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/calculation.eats"
video: null
---

# Calculation

> **One-line summary:** Widely hailed as the greatest pure-skill single-deck solitaire — build 4 suitless Foundations in arithmetic steps of **+1, +2, +3, and +4** using 4 strategic waste piles.

| Field | Value |
| :--- | :--- |
| **Game ID** | `calculation` |
| **Family** | Calculation |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (48-card Stock turned one at a time) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/calculation.eats](../../../games/calculation.eats#L8-L221) |
| **Play Online** | [Play Calculation](https://solitaireengine.org/?game=calculation) |

---

## 1. History & Lineage

- **The Connoisseur's Patience:** Celebrated by both Morehead & Mott-Smith `[MoreheadMottSmith1949]` and David Parlett `[Parlett1979]` as one of the highest-skill patiences ever invented — because suits are completely irrelevant and every card's fate depends entirely on how wisely you pack the 4 waste piles.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Foundations (4 piles):** One Ace (`1`), Two (`2`), Three (`3`), and Four (`4`) of any suit are pre-placed on Foundations 1–4.
- **Waste / Tableau Piles (4 piles):** Start empty.
- **Stock:** Remaining 48 cards face-down (0 redeals).

### Play Mechanics
- **Arithmetic Foundation Sequences (Suitless, Wrapping):** Each Foundation builds in a fixed modular interval (`+1`, `+2`, `+3`, `+4` mod 13), all ending on **King (`K`)**:
  - **+1:** `A, 2, 3, 4, 5, 6, 7, 8, 9, 10, J, Q, K`
  - **+2:** `2, 4, 6, 8, 10, Q, A, 3, 5, 7, 9, J, K`
  - **+3:** `3, 6, 9, Q, 2, 5, 8, J, A, 4, 7, 10, K`
  - **+4:** `4, 8, Q, 3, 7, J, 2, 6, 10, A, 5, 9, K`
- **Waste Piles:** Turn 1 card from Stock and either play it to a Foundation or place it onto **any** of the 4 Waste piles. Cards on Waste piles can **never** move between Waste piles — only the top card of each Waste pile may move to a Foundation.

### Win & Loss Conditions
- **Victory:** All 52 cards reach the 4 Foundations (all four piles end on King).
- **Loss / Deadlock:** Stock is exhausted and no Waste top card can play.

---

## 3. Eatscript Implementation Mapping

Defined in [games/calculation.eats](../../../games/calculation.eats#L8-L221):
- **Zone Map:** `0` Stock, `1` Draw slot, `2..5` Foundations (`+1`..`+4`, with live next-rank zone badges via `calc_refresh_badges()`), `6..9` 4 Waste piles.
- **Heuristic (`calc_min_dist`):** Computes exact modular distance until each rank is needed so you avoid burying soon-needed cards beneath late cards like Kings.

---

## 4. Solver Considerations

- **Skill Ceiling:** Beginners win ~10–15%; masters who dedicate one Waste pile as a **King dumpster** and stack descending modular sequences in the other three win **~70–85%+** `[MoreheadMottSmith1949]`, `[WolterSolitaire]`.

---

## 5. References
- `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[WolterSolitaire]`, `[GoodsolPGS]`, `[PySolFC]`.

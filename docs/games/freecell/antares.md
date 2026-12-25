---
id: "antares"
name: "Antares"
aka: []
family: "FreeCell"
ancestor: "freecell"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
video: null
---

# Antares

> **One-line summary:** Thomas Warfield's split-board hybrid of FreeCell and Scorpion: 4 FreeCells, 4 alternating-color FreeCell columns on the left, and 4 same-suit Scorpion columns on the right.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `antares` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open *(all 52 cards dealt face-up)* |
| **Status** | `implemented` |
| **Seed Status** | `verified` *(seed `2026`)* |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Antares](https://solitaireengine.org/?game=antares) |

---

## 1. History & Lineage

- **Inventor:** Created by **Thomas Warfield** (`[GoodsolPGS]`, `[PySolFC]`).
- **Nomenclature & Reference Coverage:** Documented in `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]` (Politaire).
- **Lineage:** A deliberate split-board synthesis of [FreeCell](./freecell.md) and [Scorpion](../scorpion/README.md).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **FreeCells (4 slots):** Start empty.
- **Foundations (4 piles):** Start empty.
- **Tableau (8 columns, all face-up):**
  - **Left 4 columns (FreeCell half):** 7 cards each (28 cards).
  - **Right 4 columns (Scorpion half):** 6 cards each (24 cards) `[PySolFC]`.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **FreeCells:** Each of the 4 cells holds at most 1 card.
- **Left 4 Columns (FreeCell Half):** Build down in **alternating colors**. Ordered alternating-color runs move within FreeCell supermove capacity. **Any card** (or legal run) fills an empty space `[PySolFC]`, `[GoodsolPGS]`.
- **Right 4 Columns (Scorpion Half):** Build down in the **same suit**. **Any face-up card** may be moved together with all cards above it regardless of sequence. **Kings only** (or groups headed by a King) fill an empty space `[PySolFC]`, `[GoodsolPGS]`.
- **Cross-Half Moves:** Cards or groups legally picked from either half may be dropped onto the other half as long as the bottom card of the moved group satisfies the destination half's build or empty-column rule `[PySolFC]`, `[GoodsolPGS]`.

### Win & Loss Conditions
- **Victory:** All 52 cards moved to the 4 Foundations.
- **Loss / Deadlock:** No productive legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..3` | FreeCells | 4 single-card holding cells |
| `4..7` | Foundations | Suit-up A→K |
| `8..11` | FreeCell Half | 4 columns of 7; alt-color down, supermove runs, any card to empty |
| `12..15` | Scorpion Half | 4 columns of 6; same-suit down, arbitrary group moves, Kings only to empty |

### Callbacks & Shared Helpers
- `on_deal`: `ant_on_deal` — badges columns `8..11` (`FREECELL`) and `12..15` (`SCORPION`).
- `eval_heuristic`: `ant_eval` — rewards foundation progress (`+200`), empty cells (`+30`), empty columns, and half-specific ordered pairs.
- `can_pick`: `ant_pick` — enforces FreeCell supermove rules on `8..11` and Scorpion arbitrary-group rules on `12..15`.
- `can_drop`: `ant_drop` — enforces half-specific build/empty rules across `8..11` and `12..15`, allowing cross-half transfers.
- `get_status`: `fc4_status` → `fc_status(4, 7)`.

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Branching Factor:** High on the Scorpion half due to arbitrary substack moves, balanced by full visibility and 4 FreeCells. Supported natively via `antaresSplit` in `solitaire_solver.cpp` for fast guaranteed-solvable generation.

---

## 5. References

- `[GoodsolPGS]` — Pretty Good Solitaire Rules for *Antares* (`goodsol.com/games/antares.html`).
- `[PySolFC]` — PySolFC Rules for *Antares* (`antares.html`).
- `[WolterSolitaire]` — Politaire Rules for *Antares* (`politaire.com/help/antares`).

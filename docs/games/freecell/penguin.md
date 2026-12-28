---
id: "penguin"
name: "Penguin"
aka: ["Parlett's Penguin"]
family: "FreeCell"
ancestor: "bakers_game"
decks: 1
info_type: "open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/freecell.eats"
video: null
---

# Penguin

> **One-line summary:** David Parlett's beloved open-cell solitaire — 7 Flipper cells, a dynamic "Beak" base rank with 3 pre-placed Foundations, and wrapping same-suit ordered runs.

| Field | Value |
| :--- | :--- |
| **Game ID** | `penguin` |
| **Family** | [FreeCell Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information — all 52 cards visible at deal) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats#L340-L540) |
| **Play Online** | [Play Penguin](https://solitaireengine.org/?game=penguin) |

---

## 1. History & Lineage

- **Invention (1979):** Created by British card-game historian **David Parlett** and first published in *The Penguin Book of Patience* `[Parlett1979]`, named playfully after his publisher, Penguin Books.
- **Design Philosophy:** Parlett sought an open-information cell game with the depth of *Baker's Game* and *Eight Off* but with greater tactical elasticity — substituting 7 generous holding cells (the **"Flipper"**) and a dynamic wrapping base rank (the **"Beak"**) that changes which cards are high and low on every deal `[Parlett1979]`, `[ParlettSite]`.
- **Lineage:** Descendant of [Baker's Game](bakers-game.md) and [Eight Off](eight-off.md); a celebrated modern classic across `[GoodsolPGS]`, `[PySolFC]`, and `[BVSSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, dealt completely face-up.
- **The Beak (`BEAK_RANK`):** The first card dealt into Column 1 sets the **Beak** rank. The other **3 cards** of that rank are immediately extracted onto the first 3 Foundations; the 4th Foundation starts empty (waiting for the original Beak card).
- **Tableau (7 columns):** 49 remaining cards arranged as 7 columns of 7 cards each.
- **Flipper Cells (7 cells):** Start empty; each holds at most 1 card.

### Play Mechanics
- **Foundations:** Build **up in suit** from `BEAK_RANK`, wrapping King → Ace as needed until each pile holds 13 cards.
- **Tableau:** Build **down in the same suit**, wrapping Ace → King (stopping before `BEAK_RANK` so you never build *on top of* a Beak card).
  - Any **ordered same-suit run** may move together as a unit regardless of how many Flipper cells are empty.
  - **Empty Tableau Columns:** May only be filled by a card (or valid run starting with a card) of the **top rank** — i.e., one rank below `BEAK_RANK` (`((BEAK_RANK - 2 + 13) % 13) + 1`, equivalent to Kings when `BEAK_RANK` is Ace).
- **Flipper Cells:** Hold any single exposed card temporarily.

### Win & Loss Conditions
- **Victory:** All 52 cards reach the 4 Foundations.
- **Loss / Deadlock:** No legal moves remain.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| **Group Movement** | Parlett's original rules allow moving any ordered same-suit sequence freely without supermove limits `[Parlett1979]`. | **Unrestricted ordered same-suit runs** (`penguin_pick` validates suit/rank continuity without cell-capacity gating). |
| **Empty Column Fill** | Strictly one rank below the Beak (the "high" card of the deal). | **Enforced** via `penguin_top_rank()`, displayed live on the zone badge (`SPACE: <rank>`). |

---

## 3. Eatscript Implementation Mapping

Defined in [games/freecell.eats](../../../games/freecell.eats#L340-L540).

### Zone Map
| Zone Index | Role | Count | Initial State |
| :---: | :--- | :---: | :--- |
| `0..6` | Flipper Cells | 7 | Empty |
| `7..10` | Foundations | 4 | 3 pre-filled with `BEAK_RANK`, 1 empty |
| `11..17` | Tableau Columns | 7 | 7 face-up cards each (49 total) |

### Callbacks & Shared Helpers
- `penguin_on_deal()` — reads `BEAK_RANK` from `(11, 0)`, extracts the other 3 matching cards onto `7..9`, rebalances columns `11..17` to 7 cards each, and updates `BEAK` / `SPACE` badges.
- `penguin_pick(z, i)` / `penguin_drop(from_z, i, to_z)` — wrapping same-suit rules with `BEAK_RANK` boundary protection.
- `penguin_eval()` — scores Foundations (`+300`), empty Flipper cells (`+14`), empty columns (`+35`), same-suit sequences (`+28`), and penalizes buried low-relative-rank cards.

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Solvability:** Because of the 7 Flipper cells and free ordered-run movement, Penguin is highly winnable (~95%+ under strong search `[BlakeGent2019]`, `[WolterSolitaire]`) despite strict same-suit building.
- **Key Heuristic Feature:** Relative rank `(r - BEAK_RANK + 13) % 13` is essential — burying cards with relative rank `0..3` deep in a column is the primary cause of deadlock.

---

## 5. References
- `[Parlett1979]`, `[ParlettSite]`, `[BlakeGent2019]`, `[WolterSolitaire]`, `[GoodsolPGS]`, `[PySolFC]`.

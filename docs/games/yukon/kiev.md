---
id: "kiev"
name: "Kiev"
aka: []
family: "Yukon"
ancestor: "ukrainian_solitaire"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
video: null
---

# Kiev

> **One-line summary:** A Spider-dealt sibling of Ukrainian Solitaire: 7 columns of 4 (3 face-down, 1 face-up), a 24-card row-deal Stock, same-suit free-stack building, and K→A run collection.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `kiev` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open *(21 face-down tableau + 24-card Stock)* |
| **Status** | `implemented` |
| **Seed Status** | `verified` *(seed `41`)* |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Kiev](https://solitaireengine.org/?game=kiev) |

---

## 1. History & Lineage

- **Nomenclature & Reference Coverage:** Documented across `[PySolFC]`, `[WolterSolitaire]` (Politaire), and `[GoodsolPGS]`.
- **Lineage:** Directly derived from [Ukrainian Solitaire](./ukrainian-solitaire.md), replacing the all-in Yukon opening deal with a 7×4 tableau and a 24-card Spider-style row-deal Stock.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau (7 columns):** 4 cards per column (3 face-down, 1 face-up; 28 cards total) `[PySolFC]`.
- **Stock (1 pile):** Remaining 24 cards face-down.
- **Foundations (4 piles):** Start empty; receive completed K→A same-suit runs.

### Play Mechanics
- **Tableau:** Build down in the **same suit**; any face-up card moves with all cards above it regardless of sequence; **Kings only** fill empty spaces `[PySolFC]`.
- **Stock:** Click to deal 1 face-up card onto each of the 7 tableau columns (three full rows of 7, then 3; 0 redeals) `[PySolFC]`.
- **Completed-Run Foundations:** Complete 13-card K→A same-suit runs automatically collect to Foundations `[PySolFC]`.

### Win & Loss Conditions
- **Victory:** All 4 suits (52 cards) collected as K→A runs.
- **Loss / Deadlock:** Stock is exhausted and no productive legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 24 cards; deals 1 face-up card per column (`6..12`), 0 redeals |
| `2..5` | Foundations | Receive completed K→A same-suit runs |
| `6..12` | Tableau | 7 columns × 4 (3 down, 1 up), same-suit down, free-stack, Kings only to empty |

### Callbacks & Shared Helpers
- `eval_heuristic`: `ukr_eval`.
- `can_pick` / `can_drop`: `ukr_pick` / `ukr_drop`.
- `on_stock_click`: `kiev_stock` — deals 1 face-up card to each of `6..12` and runs `ukr_collect()`.
- `on_turn_end`: `ukr_te` — flips exposed tops and collects completed runs.
- `get_status`: `ukr_status`.

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (21 hidden tableau + 24-card Stock).
- **Search Profile:** Native solver handles `CompletedRun` + `DealAllColumns` (with `requireNonEmptyBeforeStockDeal = false` for `kiev`).

---

## 5. References

- `[PySolFC]` — PySolFC Rules for *Kiev* (`kiev.html`).
- `[WolterSolitaire]` — Politaire Rules for *Kiev* (`politaire.com/help/kiev`).
- `[GoodsolPGS]` — Pretty Good Solitaire Rules for *Kiev* (`goodsol.com/games/kiev.html`).

---
id: "pas_seul"
name: "Pas Seul"
aka: []
family: "Klondike"
ancestor: "blind_alleys"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Pas Seul

> **One-line summary:** The stricter single-pass sibling of Blind Alleys: 6 columns of 3 cards, Draw 1 to Waste with no redeals, any card to empty spaces, and worrying back permitted.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `pas_seul` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open *(12 face-down tableau cards + 34-card Stock)* |
| **Status** | `implemented` |
| **Seed Status** | `verified` *(seed `21`)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Pas Seul](https://solitaireengine.org/?game=pas_seul) |

---

## 1. History & Lineage

- **Nomenclature & Reference Coverage:** Named from the French ballet term for a solo dance sequence. Documented in `[PySolFC]` and `[WolterSolitaire]` (Politaire).
- **Lineage:** Directly paired with [Blind Alleys](./blind-alleys.md), sharing the same 6×3 Klondike layout while tightening the Stock to a single pass (0 redeals).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau (6 columns):** 3 cards per column (2 face-down, 1 face-up; 18 cards total).
- **Foundations (4 piles):** Start empty.
- **Stock & Waste:** Remaining 34 cards form the Stock.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King. Cards may be moved back down from Foundations to the tableau ("worrying back") `[PySolFC]`.
- **Tableau:** Build down in alternating colors. Ordered alternating-color sequences move together as a unit.
- **Empty Columns:** Any card or valid alternating-color sequence may fill an empty tableau space `[PySolFC]`.
- **Stock & Waste:** Draw 1 card at a time from Stock to Waste. **No redeals** (1 pass only) `[PySolFC]`.

### Win & Loss Conditions
- **Victory:** All 52 cards moved to the 4 Foundations.
- **Loss / Deadlock:** Single pass through the Stock is exhausted and no productive legal moves remain.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| **Initial deal** | 6×3 (2 down, 1 up) in `[PySolFC]` / `[WolterSolitaire]`; some digital ports deal 6×1 open | 6×3 (2 down, 1 up), matching `[PySolFC]` and `[WolterSolitaire]` |
| **Worrying back** | Explicitly permitted in `[PySolFC]` | Permitted (`ba_can_pick` allows top of `2..5`) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 34 cards; Draw 1 to Waste, 0 redeals |
| `1` | Waste | Top card playable |
| `2..5` | Foundations | Suit-up A→K; worrying back allowed |
| `6..11` | Tableau | 6 columns × 3 (2 down, 1 up); alt-color down, any card to empty |

### Callbacks & Shared Helpers
- `eval_heuristic`: `ba_eval` — foundation progress minus hidden-card penalty across `6..11`.
- `can_pick`: `ba_can_pick` — top of Waste, top of Foundations, or ordered alt-color run on `6..11`.
- `can_drop`: `ba_can_drop` — delegates to `kv_can_drop(2, 5, 6, 11, "alt_color", "any", False, False, ...)`.
- `on_stock_click`: `wh_stock` — `kv_stock_waste(1, 0)`.
- `on_turn_end`: `ba_on_turn_end` — flips newly exposed face-down tableau cards.
- `get_status`: `klondike_status` — victory at 52 foundation cards.

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (12 hidden tableau cards + 34-card Stock).
- **Branching Factor:** Low-to-moderate (6 tableau columns, single-pass Stock), though worrying back introduces reversible foundation-to-tableau cycles.
- **Heuristic:** `ba_eval` rewards foundation cards (`+120`) and penalizes unrevealed tableau cards (`-25`).

---

## 5. References

- `[PySolFC]` — PySolFC Rules for *Pas Seul* (`passeul.html`).
- `[WolterSolitaire]` — Politaire Rules for *Pas Seul* (`politaire.com/help/passeul`).

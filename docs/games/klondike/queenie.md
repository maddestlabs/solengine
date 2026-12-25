---
id: "queenie"
name: "Queenie"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Queenie

> **One-line summary:** A single-deck hybrid of Klondike, Yukon, and Spider: a 7-column open triangle with Yukon-style arbitrary group movement, Kings-only empty spaces, and row-by-row deals from the Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `queenie` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open *(all 28 tableau cards face-up; 24-card Stock hidden)* |
| **Status** | `implemented` |
| **Seed Status** | `verified` *(seed `2026`)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Queenie](https://solitaireengine.org/?game=queenie) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Nomenclature & Reference Coverage:** Documented in modern solitaire compendiums including `[PySolFC]`, `[WolterSolitaire]` (Politaire), and `[GoodsolPGS]`.
- **Lineage:** Blends the 7-column triangular deal of [Klondike](./klondike.md) with the arbitrary face-up substack movement of [Yukon](../yukon/README.md) and the row-deal Stock mechanic of [Easthaven](./easthaven.md) and [Spider](../spider/README.md).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau (7 columns):** Dealt in a Klondike triangle (`1, 2, 3, 4, 5, 6, 7` = 28 cards), **all face-up**.
- **Foundations (4 piles):** Start empty.
- **Stock (1 pile):** Remaining 24 cards face-down. No Waste pile.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King. Cards placed on Foundations do not return to play `[PySolFC]`.
- **Tableau:** Build down in alternating colors. **Yukon-style group movement:** any face-up card may be picked up and moved together with all cards stacked on top of it, regardless of whether those cards form a legal sequence, as long as the bottom card of the moved group legally builds onto the target column `[PySolFC]`.
- **Empty Columns:** Only a King (or a group headed by a King) may fill an empty tableau column `[PySolFC]`.
- **Stock:** Clicking the Stock deals 1 face-up card onto each of the 7 tableau columns (three full rows of 7, then a final partial row of 3). No redeals.

### Win & Loss Conditions
- **Victory:** All 52 cards moved to the 4 Foundations.
- **Loss / Deadlock:** Stock is exhausted and no productive legal moves remain.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| **Worrying back from Foundations** | Disallowed in `[PySolFC]` | Disallowed (`qni_can_pick` excludes zones `2..5`) |
| **Empty-column deal restriction** | Allowed even with empty columns in `[PySolFC]` / `[GoodsolPGS]` | Allowed (`easthaven_stock` deals across `6..12`) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 24 cards; deals 1 face-up card per column (`6..12`), 0 redeals |
| `1` | Waste | Unused (`deal_to_all_columns`) |
| `2..5` | Foundations | Suit-up A→K; no worrying back |
| `6..12` | Tableau | 7 columns (`1..7` all face-up), Yukon group movement, Kings only to empty |

### Callbacks & Shared Helpers
- `eval_heuristic`: `qni_eval` — foundation progress plus bonuses for empty columns and ordered alternating-color pairs.
- `can_pick`: `qni_can_pick` — any face-up card on tableau `6..12`.
- `can_drop`: `qni_can_drop` — delegates to `kv_can_drop(..., "alt_color", "king", False, False, ...)`.
- `on_stock_click`: `easthaven_stock` — deals 1 face-up card to each of columns `6..12`.
- `get_status`: `klondike_status` — victory at 52 foundation cards.

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (all tableau cards visible; Stock hidden during human play, visible in thoughtful solver mode).
- **Branching Factor:** Higher than standard Klondike due to arbitrary Yukon-style substack splits, offset by the single-deck 24-card Stock and Kings-only empty-column restriction.
- **Heuristic:** `qni_eval` rewards foundation cards (`+120`), empty columns (`+15`), and adjacent alternating-color descending pairs (`+12`) to encourage clean sequence formation before Stock deals.

---

## 5. References

- `[PySolFC]` — PySolFC Rules for *Queenie* (`queenie.html`).
- `[WolterSolitaire]` — Politaire Rules for *Queenie* (`politaire.com/help/queenie`).
- `[GoodsolPGS]` — Pretty Good Solitaire rules reference for *Queenie*.

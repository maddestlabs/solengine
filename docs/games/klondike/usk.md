---
id: "usk"
name: "Usk"
aka: []
family: "Klondike"
ancestor: "somerset"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Usk

> **One-line summary:** Somerset's tactical sibling: all 52 cards dealt face-up across 10 columns (8,8,8,7..1), ordered sequence movement, Kings-only empty spaces, and one gather-and-redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `usk` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open *(all 52 cards dealt face-up)* |
| **Status** | `implemented` |
| **Seed Status** | `verified` *(seed `9`)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Usk](https://solitaireengine.org/?game=usk) |

---

## 1. History & Lineage

- **Nomenclature & Reference Coverage:** Documented in `[PySolFC]`, `[WolterSolitaire]` (Politaire), `[GoodsolPGS]`, and `[BVSSolitaire]`.
- **Lineage:** Directly related to [Somerset](./somerset.md), sharing the same 52-card open 10-column distribution (`8, 8, 8, 7, 6, 5, 4, 3, 2, 1`), while adding ordered sequence movement, Kings-only empty spaces, and a single redeal.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau (10 columns):** All 52 cards dealt **face-up** in columns of `8, 8, 8, 7, 6, 5, 4, 3, 2, 1`.
- **Foundations (4 piles):** Start empty.
- **Redeal Slot:** Zone `0` triggers the single allowed redeal.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau:** Build down in alternating colors. Ordered alternating-color sequences may be moved together as a unit `[GoodsolPGS]`, `[PySolFC]`.
- **Empty Columns:** Only a King (or a valid sequence headed by a King) may fill an empty tableau column `[PySolFC]`, `[GoodsolPGS]`.
- **Redeal (1 allowed):** Clicking the Redeal slot once gathers all remaining tableau cards column by column (right-to-left, bottom-to-top) and redeals them face-up from left to right into the `8, 8, 8, 7, 6, 5, 4, 3, 2, 1` pattern `[GoodsolPGS]`, `[BVSSolitaire]`.

### Win & Loss Conditions
- **Victory:** All 52 cards moved to the 4 Foundations.
- **Loss / Deadlock:** Redeal is spent and no productive legal moves remain.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| **Redeal method** | Deterministic column-by-column gather-and-redeal (`[GoodsolPGS]`, `[BVSSolitaire]`) vs. shuffled redeal (`[PySolFC]`) | Deterministic right-to-left gather-and-redeal (preserves open-information skill and replay determinism) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Redeal | Click once to gather and redeal remaining tableau cards (`stock_deal_mode: "custom"`) |
| `1` | Waste | Unused |
| `2..5` | Foundations | Suit-up A→K |
| `6..15` | Tableau | 10 open columns (`8,8,8,7..1`); alt-color down, ordered runs, Kings only to empty |

### Callbacks & Shared Helpers
- `eval_heuristic`: `usk_eval` — foundation progress, unspent redeal bonus, and ordered alternating-color pair bonus.
- `on_deal`: `usk_on_deal` — resets `REDEALS` stat to `0` and updates zone `0` badge.
- `can_pick`: `usk_can_pick` — `kv_can_pick(False, 6, 15, "alt_color", False, z, i)`.
- `can_drop`: `usk_can_drop` — `kv_can_drop(2, 5, 6, 15, "alt_color", "king", False, False, fz, i, tz)`.
- `on_stock_click`: `usk_stock` — gathers `15..6` into zone `0` and redeals face-up in the `8,8,8,7..1` pattern.
- `get_status`: `klondike_status` — victory at 52 foundation cards.

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information, including deterministic redeal outcome).
- **Branching Factor:** Moderate; ordered sequence moves create partial-split choices, while the single redeal acts as a strategic state reset when initial tableau progress stalls.
- **Heuristic:** `usk_eval` rewards foundation cards (`+120`), preserving the redeal until needed (`+30`), and ordered alternating-color pairs (`+14`).

---

## 5. References

- `[PySolFC]` — PySolFC Rules for *Usk* (`usk.html`).
- `[WolterSolitaire]` — Politaire Rules for *Usk* (`politaire.com/help/usk`).
- `[GoodsolPGS]` — Pretty Good Solitaire rules reference for *Usk*.
- `[BVSSolitaire]` — BVS Solitaire Collection rules reference for *Usk*.

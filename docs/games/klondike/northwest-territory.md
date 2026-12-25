---
id: "northwest_territory"
name: "Northwest Territory"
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

# Northwest Territory

> **One-line summary:** A single-deck Klondike-meets-Raglan reserve game with an 8-column triangle (1 to 8, top face-up) paired with 16 open reserve cards and no Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `northwest_territory` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open *(28 face-down tableau cards; 8 tableau tops + 16 reserve cards face-up)* |
| **Status** | `implemented` |
| **Seed Status** | `verified` *(seed `21`)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Northwest Territory](https://solitaireengine.org/?game=northwest_territory) |

---

## 1. History & Lineage

- **Nomenclature & Reference Coverage:** Documented in `[PySolFC]`, `[WolterSolitaire]` (Politaire), and `[GoodsolPGS]`.
- **Lineage:** Bridges [Klondike](./klondike.md) (triangular half-open tableau, ordered alternating-color runs, Kings-only spaces) and [Raglan](../beleaguered-castle/raglan.md) / [King Albert](./king-albert.md) (open individual reserve cards with no Stock).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau (8 columns):** Dealt in a triangle (`1, 2, 3, 4, 5, 6, 7, 8` = 36 cards), with only the top card of each column face-up `[PySolFC]`.
- **Open Reserve (16 slots):** Remaining 16 cards are dealt face-up into 16 individual reserve slots `[PySolFC]`, `[GoodsolPGS]`.
- **Foundations (4 piles):** Start empty. No Stock or Waste.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau:** Build down in alternating colors. Ordered alternating-color sequences move together as a unit `[PySolFC]`.
- **Empty Columns:** Only a King (or a valid sequence headed by a King) may fill an empty tableau column `[GoodsolPGS]`.
- **Reserve:** All 16 reserve cards are immediately available to play onto the tableau or foundations. Empty reserve slots cannot be refilled `[PySolFC]`.

### Win & Loss Conditions
- **Victory:** All 52 cards moved to the 4 Foundations.
- **Loss / Deadlock:** No productive legal moves remain.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| **Empty tableau spaces** | Kings only (`[GoodsolPGS]`) vs. any card in some casual ports | Kings only (`[GoodsolPGS]` standard) |
| **Tableau visibility** | Only top card face-up (`[PySolFC]`) vs. all face-up in some casual ports | Only top card face-up (`[PySolFC]`) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..15` | Open Reserve | 16 single-card face-up reserve slots (FreeCell layout; cannot be refilled) |
| `16..19` | Foundations | Suit-up A→K |
| `20..27` | Tableau | 8 triangle columns (`1..8`, top face-up); alt-color down, ordered runs, Kings only to empty |

### Callbacks & Shared Helpers
- `on_deal`: `nwt_on_deal` — flips non-top tableau cards on `20..27` face-down after FreeCell-layout deal.
- `eval_heuristic`: `nwt_eval` — foundation progress minus hidden-card penalty plus empty-reserve bonus.
- `can_pick`: `nwt_can_pick` — any reserve card `0..15`, top of foundations `16..19`, or ordered alt-color run on `20..27`.
- `can_drop`: `nwt_can_drop` — forbids drops onto reserve `0..15`; delegates to `kv_can_drop(16, 19, 20, 27, "alt_color", "king", False, False, ...)`.
- `on_turn_end`: `nwt_on_turn_end` — flips newly exposed face-down cards on `20..27`.
- `get_status`: `nwt_status` — victory at 52 foundation cards.

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (28 hidden tableau cards; 16 open reserve cards give high early tactical clarity).
- **Branching Factor:** Moderate-to-high early on due to 16 immediately playable reserve cards, shrinking rapidly as reserve slots clear.
- **Heuristic:** `nwt_eval` rewards foundation progress (`+120`), uncovering hidden tableau cards (`-25` each), and clearing reserve slots (`+18` each).

---

## 5. References

- `[PySolFC]` — PySolFC Rules for *Northwest Territory* (`northwestterritory.html`).
- `[WolterSolitaire]` — Politaire Rules for *Northwest Territory* (`politaire.com/help/northwestterritory`).
- `[GoodsolPGS]` — Pretty Good Solitaire rules reference for *Northwest Territory*.

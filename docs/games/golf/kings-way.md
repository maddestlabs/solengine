---
id: "kings_way"
name: "King's Way"
aka: ["Kings' Way"]
family: "Golf"
ancestor: "golf"
decks: 2
info_type: "half_open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/golf.eats"
video: null
---

# King's Way

> **One-line summary:** Two-deck Golf variant anchored by 8 immovable Kings — clear 40 tableau cards onto an alternating-color wrapping Waste and bank Waste Aces to power 1 partial Stock rebuild.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `kings_way` |
| **Also Known As** | Kings' Way |
| **Family** | [Golf](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/golf.eats](../../../games/golf.eats) |
| **Play Online** | [Play King's Way](https://solitaireengine.org/?game=kings_way) |

---

## 1. History & Lineage

*King's Way* (also spelled *Kings' Way*) adapts two-deck *Golf* with alternating-color wrapping Waste play, eight immovable base Kings, and an Ace-banked partial redeal `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Tableau (`3..10`):** All 8 Kings are placed face-up at the base of 8 columns, topped by 1 face-down card and 4 face-up cards each (48 cards total).
- **Stock (`0`) & Waste (`1`):** 1 starter card turned to Waste, 55 in Stock. Waste builds **up or down in alternating colors** (wrapping A ↔ K); Kings never move.
- **Ace Reserve (`2`):** Aces exposed on top of the Waste may be parked here; once Stock empties, 1 redeal pulls 1 bottom non-King tableau card into Stock per banked Ace.
- **Victory:** All 40 non-King tableau cards cleared onto the Waste.

---

## 3. Eatscript Implementation Mapping

Defined in [games/golf.eats](../../../games/golf.eats): `kw_deal`, `kw_eval`, `kw_pick`, `kw_drop`, `kw_click`, `kw_stock`, `kw_te`, `kw_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 25` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

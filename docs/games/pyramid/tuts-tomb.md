---
id: "tuts_tomb"
name: "Tut's Tomb"
aka: ["King Tut", "Tutankhamen"]
family: "Pyramid"
ancestor: "pyramid"
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "documented"
eatscript: "../../../games/pyramid.eats"
video: null
---

# Tut's Tomb

> **One-line summary:** Also called *King Tut* — the King of Spades crowns the apex of the 28-card Pyramid; deal 3 cards at a time from Stock with unlimited redeals, clearing pairs totaling 13.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `tuts_tomb` |
| **Family** | [Pyramid Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/pyramid.eats](../../../games/pyramid.eats#L378) |
| **Play Online** | [Play Tut's Tomb](https://solitaireengine.org/?game=tuts_tomb) |

---

## 1. History & Lineage

- **Origin:** A popular digital variant of [Pyramid](./pyramid.md) widely known as *Tut's Tomb* or *King Tut* `[GoodsolPGS]`, `[PySolFC]`, `[SolitaireForever2]`, combining Draw-3 unlimited redeals with the thematic pre-placement of the King of Spades at the top of the Pyramid.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Pyramid:** 28 face-up cards in a 7-row overlapping triangle (`zones 3..30`). `tuts_deal()` guarantees the **King of Spades** (`K♠`) is swapped into the apex (`zone 3`).
- **Stock:** Remaining 24 cards face-down (`stock_deal_mode: "waste_draw_3"`, `max_redeals: -1`).

### Play Mechanics
- Remove any two exposed cards (from the Pyramid and/or the top of the Draw-3 Waste pile) whose ranks sum to **13**. **Kings** (`13`) clear alone.
- Click Stock to turn **3 cards** at a time into the Waste pile, with **unlimited redeals**.

### Win & Loss Conditions
- **Victory:** Clear all 28 cards from the Pyramid — culminating in clearing the King of Spades at the apex.
- **Loss:** No legal matches remain across the entire Draw-3 Stock cycle.

---

## 3. Eatscript Implementation Mapping

Defined in [games/pyramid.eats](../../../games/pyramid.eats#L378) (`layout: "pyramid"`, `tableaus: 28`, `foundations: 1`, `stock_deal_count: 3`, `max_redeals: -1`).

| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 24 cards; Draw 3, unlimited redeals |
| `1` | Waste | Draw-3 pile; top card playable |
| `2` | Foundation | Cleared Kings and 13-pairs |
| `3..30` | Pyramid | 28 face-up cards (`zone 3` fixed to `K♠`) |

- **Callbacks:** `tuts_deal`, `tuts_can_pick`, `tuts_can_drop`, `tuts_can_target`, `tuts_on_target`, `tuts_click`, `tuts_stock`, `pyr_status`, `pyramid_eval`.

---

## 4. Solver Considerations

- Pre-placing a King at the apex means the final card is always a solo clear once uncovered, while Draw-3 introduces stride parity constraints across the Stock.
- **Seed Status:** `verified` (seed `2026` replay-verified via `solcli.exe`).

---

## 5. References

- `[GoodsolPGS]`, `[PySolFC]`, `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "london_express"
name: "London Express"
aka: ["London Train Solitaire", "Victorian Express"]
family: "London Express"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "documented"
eatscript: "../../../games/london_express.eats"
video: null
---

# London Express

> **One-line summary:** A 4-leg Victorian railway solitaire campaign across London — clear exposed cards ±1 rank between Paddington, Kew Gardens, Baker Street, King's Cross, and Victoria Terminus.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `london_express` |
| **Family** | London Express |
| **Decks** | 1 (52 cards + 2 Jokers) |
| **Information Model** | Half-Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/london_express.eats](../../../games/london_express.eats#L915) |
| **Play Online** | [Play London Express](https://solitaireengine.org/?game=london_express) |

---

## 1. History & Lineage

- **Origin:** An original SolEngine narrative/campaign solitaire (2026), registered alongside the `london_express_campaign` series preset with scrolling carriage-window lighting and synchronized train audio.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck plus **2 Jokers** (`jokers: 2`).
- **Tableau:** 20 single-card positions configured per rail leg (`layout: "grid"`), with covered cards hidden until unblocked.
- **Foundation:** 1 starter card dealt face-up; remaining cards form the Stock (`stock_deal_mode: "deal_to_foundation"`, `max_redeals: 0`).

### Play Mechanics
- Travel across **4 sequential rail legs**: *Paddington → Kew Gardens → Baker Street → King's Cross → Victoria Terminus*.
- Clear exposed tableau cards **±1 rank** regardless of suit, wrapping `K ↔ A`.
- **Special Items & Tags:** Collect passenger fares (`FARES`), spend **Express Pass** (`PASS`) wild charges to play any exposed card (including Sealed Luggage), and clear **Conductor Key** (`KEY`) cards to unlock Sealed Luggage on the current leg. Take on provisions at each depot between legs.

### Win & Loss Conditions
- **Victory:** Clear all 4 legs and arrive at Victoria Terminus (`le_leg() >= 4`).
- **Loss:** Run out of legal plays, Express Passes, and Stock on any leg.

---

## 3. Eatscript Implementation Mapping

Defined in [games/london_express.eats](../../../games/london_express.eats#L915) (`series_id: "london_express_campaign"`, `tableaus: 20`, `foundations: 1`, `supports_solver: True`).

- **Callbacks:** `le_configure`, `le_layout`, `le_deal`, `le_can_pick`, `le_can_drop`, `le_on_drop`, `le_on_click`, `le_on_stock`, `le_on_turn_end`, `le_card_action`, `le_status`, `le_eval`.
- **Stats:** `LEG` (1–4), `FARES` (GBP collected), `PASS` (Express Pass wild charges).

---

## 4. Solver Considerations

- `le_status()` returns `"victory"` when the current leg is cleared inside solver simulation (`is_solver_sim()`), enabling live per-leg hints and autoplay.
- **Seed Status:** `not_applicable` for single-pass `solcli.exe` full-campaign replay (seed `1863` replays Leg 1 cleanly at `40/40` moves with `Solved: yes`, stopping before inter-leg depot transitions).

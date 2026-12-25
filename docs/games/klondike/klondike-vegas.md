---
id: "klondike_vegas"
name: "Klondike (Vegas)"
aka: ["Vegas Solitaire", "Las Vegas Klondike"]
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Klondike (Vegas)

> **One-line summary:** Las Vegas casino Klondike — buy the deck for \$52, earn \$5 per foundation card, and play through the Stock in a single Draw-1 pass with zero redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `klondike_vegas` |
| **Family** | [Klondike Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats#L620) |
| **Play Online** | [Play Klondike (Vegas)](https://solitaireengine.org/?game=klondike_vegas) |

---

## 1. History & Lineage

- **Origin:** Popularized in Las Vegas casino-style scoring adaptations of [Klondike](./klondike.md) `[MoreheadMottSmith1949]`, `[Parlett1979]` and widely known from classic digital solitaire collections `[GoodsolPGS]`, `[PySolFC]`. Mirrors the \$52 buy-in / \$5-per-card payout structure of [Saratoga Canfield](../canfield/saratoga-canfield.md).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau:** 7 columns dealt 1, 2, 3, 4, 5, 6, 7 cards (28 cards total); only the top card of each column is face-up.
- **Foundations:** 4 empty piles.
- **Stock:** Remaining 24 cards face-down.

### Play Mechanics
- **Foundations:** Build **up by suit** from Ace to King. Each card moved to a Foundation pays **+\$5** against the starting **-\$52** buy-in.
- **Tableau:** Build **down in alternating colors** (`move_group: "ordered"`). Only **Kings** (or ordered runs headed by a King) may fill empty columns.
- **Stock / Waste:** Click Stock to turn **1 card** face-up to Waste (`stock_deal_mode: "waste_draw_1"`). **Single pass only** (`max_redeals: 0`).

### Win & Loss Conditions
- **Victory:** Build all 52 cards onto the 4 Foundations (maximum bankroll **+\$208**; break-even is 11 foundation cards / **+\$3**).
- **Loss:** Stock is exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

Defined in [games/klondike.eats](../../../games/klondike.eats#L620) (`layout: "columns"`).

| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..5` | Foundations | Suit up A → K (+\$5 each) |
| `6..12` | Tableau | 7 columns (1..7); alternating color down; Kings fill empty |

- **Callbacks:** `vegas_on_deal`, `klondike_can_pick`, `klondike_can_drop`, `vegas_stock`, `vegas_on_turn_end`, `klondike_status`, `klondike_eval`.
- **Stats:** `BANK` (running dollar bankroll).

---

## 4. Solver Considerations

- Single-pass Draw-1 Klondike has zero waste-cycling, drastically reducing state space and lowering winnability compared to unlimited-redeal Klondike `[WolterSolitaire]`, `[BlakeGent2019]`.
- **Seed Status:** `verified` (seed `25` replay-verified via `solcli.exe`).

---

## 5. References

- `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[GoodsolPGS]`, `[PySolFC]`, `[WolterSolitaire]`, `[BlakeGent2019]` — See [REFERENCES.md](../REFERENCES.md).

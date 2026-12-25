---
id: "saratoga_canfield"
name: "Saratoga Canfield"
aka: ["Casino Canfield", "Canfield (1-Pass)"]
family: "Canfield"
ancestor: "canfield"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/canfield.eats"
video: null
---

# Saratoga Canfield

> **One-line summary:** Richard Canfield's 1890s Saratoga Club casino rules — buy the deck for \$52, earn \$5 per foundation card, and play through the Stock in a single Draw-3 pass with zero redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `saratoga_canfield` |
| **Family** | [Canfield Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats#L613) |
| **Play Online** | [Play Saratoga Canfield](https://solitaireengine.org/?game=saratoga_canfield) |

---

## 1. History & Lineage

- **Origin:** Named for Richard A. Canfield's 1890s Saratoga Club casino in Saratoga Springs, New York, where players famously purchased the deck for \$52 and were paid \$5 for every card built onto the foundations `[MoreheadMottSmith1949]`, `[Parlett1979]`.
- **Lineage:** Direct casino-scoring variant of [Canfield](./canfield.md) (recorded earlier in `[Hoyle1907]` and stabilized in `[USPC1913]`). Unlike standard Canfield's unlimited redeals, Saratoga Canfield enforces a strict **single pass** through the Stock (Draw 3, 0 redeals).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Reserve:** 13 cards dealt to the Reserve pile (top card face-up and playable).
- **Foundations:** 4 piles; 1 starter card is dealt face-up to establish `BASE_RANK`. All 4 foundations start on this rank.
- **Tableau:** 4 columns of 1 face-up card each.
- **Stock:** Remaining 34 cards face-down.

### Play Mechanics
- **Foundations:** Build **up in suit** from `BASE_RANK`, wrapping `K → A`. Each foundation card pays **+\$5** (the initial starter card brings the starting `-$52` bankroll to `-$47`).
- **Tableau:** Build **down in alternating colors**, wrapping `A → K`. Whole columns move together (`move_group: "whole_column"`).
- **Empty Columns:** Automatically refilled from the Reserve until the Reserve is empty; thereafter any card or column may fill an empty space.
- **Stock / Waste:** Click Stock to turn **3 cards** face-up to Waste. **Single pass only** (`max_redeals: 0`). Only the top Waste card is playable.

### Win & Loss Conditions
- **Victory:** Build all 52 cards onto the 4 Foundations (maximum bankroll **+\$208**; break-even is 11 foundation cards / **+\$3**).
- **Loss:** Stock is exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

Defined in [games/canfield.eats](../../../games/canfield.eats#L613) (`layout: "canfield"`).

| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | Draw 3, 0 redeals |
| `1` | Waste | Top card playable |
| `2..5` | Foundations | Suit up wrapping `K → A` from `BASE_RANK` |
| `6` | Reserve | 13 cards; auto-refills empty tableau columns |
| `7..10` | Tableau | 4 columns; alternating color down, whole-column move |

- **Callbacks:** `saratoga_on_deal`, `canfield_can_pick`, `canfield_drop_alt`, `saratoga_stock_3`, `saratoga_on_turn_end`, `canfield_status`, `canfield_eval`.
- **Stats:** `BANK` (running dollar bankroll), `BASE_RANK` (starter foundation rank).

---

## 4. Solver Considerations

- With Draw-3 and **zero redeals**, Saratoga Canfield has a small search tree per seed (typically only a few hundred states) and a much lower full-clear win rate than unlimited-redeal Canfield `[WolterSolitaire]`.
- **Seed Status:** `verified` (seed `49248` replay-verified via `solcli.exe` — 95 moves, 3,443 states; first full 52-card clear found in seeds `1..49,248`, underscoring how rare single-pass Draw-3 clears are compared to the casino break-even goal of 11+ cards / `+$3`).

---

## 5. References

- `[Hoyle1907]`, `[USPC1913]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

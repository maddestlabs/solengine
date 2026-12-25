---
id: "tam_o_shanter"
name: "Tam O'Shanter"
aka: ["Auld Lang Syne (Shuffled Aces)"]
family: "Sir Tommy"
ancestor: "auld_lang_syne"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Tam O'Shanter

> **One-line summary:** Strict variant of *Auld Lang Syne* where all 4 Aces remain shuffled in the deck — deal 4 cards at a time onto 4 reserve piles and build suitless Foundations from Ace to King.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `tam_o_shanter` |
| **Family** | Sir Tommy |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats#L407) |
| **Play Online** | [Play Tam O'Shanter](https://solitaireengine.org/?game=tam_o_shanter) |

---

## 1. History & Lineage

- **Origin:** A Victorian variant of [Auld Lang Syne](../auld-lang-syne/auld-lang-syne.md) documented by Mary Whitmore Jones `[Jones1888]` and `[Parlett1979]`, named after Robert Burns's poem *Tam o' Shanter*. Unlike *Auld Lang Syne* (which pre-places the four Aces on the Foundations), *Tam O'Shanter* leaves all four Aces shuffled inside the Stock, making an already infamous luck game dramatically harder to win `[KellerWorstSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck. All 4 Foundations and 4 Reserve Piles start empty; all 52 cards begin in the Stock (including the four Aces).

### Play Mechanics
- **Stock:** Click Stock to deal **1 face-up card onto each of the 4 Reserve Piles** (4 cards per click; **no redeals**).
- **Foundations:** Start empty; place any Ace and build **up in rank to King regardless of suit** (`foundation_mode: "rank_up"`).
- **Reserve Piles (4):** **No tableau building** (`tableau_build: "none"`, `empty_tableau: "none"`). Only top cards may move directly to Foundations.

### Win & Loss Conditions
- **Victory:** Build all 52 cards onto the 4 Foundations (Ace to King).
- **Loss:** Stock is exhausted and no top reserve cards can play onto Foundations.

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats#L407) (`layout: "columns"`, `stock_deal_mode: "deal_to_all_columns"`, `stock_deal_count: 4`, `prefer_curated_solvable: True`).

| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 52 cards; deals 4 across Reserve Piles, 0 redeals |
| `1` | Waste | Unused (`deal_to_all_columns`) |
| `2..5` | Foundations | Rank up A → K regardless of suit |
| `6..9` | Reserve Piles | 4 LIFO piles; no building |

- **Callbacks:** `tos_on_deal`, `als_can_pick`, `als_can_drop`, `als_stock`, `st_status`, `als_eval`.

---

## 4. Solver Considerations

- Almost purely deterministic with negligible branching (typically `< 50` states per deal, ~2 ms/seed), and an extraordinarily low natural win rate (`~0.01%`). `prefer_curated_solvable: True` ensures curated winning seeds are surfaced.
- **Seed Status:** `verified` (seeds `20351`, `22901` replay-verified via `solcli.exe`).

---

## 5. References

- `[Jones1888]`, `[Parlett1979]`, `[KellerWorstSolitaire]`, `[GoodsolPGS]`, `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

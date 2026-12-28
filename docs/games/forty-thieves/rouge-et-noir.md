---
id: "rouge_et_noir"
name: "Rouge et Noir"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Rouge et Noir

> **One-line summary:** Charles Jewell's 2-deck hybrid of Klondike and Spider: build 4 Left Foundations up from Ace to King by color (2 red, 2 black) and clear four 13-card King-to-Ace alternating-color runs onto the 4 Right Foundations from 10 stepped columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `rouge_et_noir` |
| **Family** | [Forty Thieves](./README.md) |
| **Inventor** | Charles Jewell |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Rouge et Noir](https://solitaireengine.org/?game=rouge_et_noir) |

---

## 1. History & Lineage

- **Inventor:** Charles Jewell `[GoodsolPGS]`, `[BVSSolitaire]`, `[Parlett1979]`.
- **Lineage:** Strategic two-deck hybrid combining Klondike-style ascending foundations (built by color) with Spider-style completed-sequence clearing and row deals, widely documented in `[Parlett1979]`, `[BVSSolitaire]`, `[GoodsolPGS]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau (10 columns):** Stepped deal `[8, 7, 6, 5, 4, 3, 2, 1, 1, 0]` (37 cards dealt); only the top card of each non-empty column is face-up, and the 10th column starts empty.
- **Left Foundations (4 piles):** Start empty; built up `A → K` **by color** (2 red Aces, 2 black Aces; red on red, black on black).
- **Right Foundations (4 piles):** Start empty; receive completed 13-card `K → A` **alternating-color** runs from the tableau (2 starting with a red King, 2 starting with a black King).
- **Stock:** Remaining 67 cards face-down.

### Play Mechanics
- **Tableau Building:** Build **down in alternating colors**. Any ordered descending alternating-color sequence (or partial sequence) may be moved together.
- **Empty Columns:** Only a **King** (or a valid sequence beginning with a King) may fill an empty tableau column.
- **Left Foundations:** Exposed Aces start the 4 color foundations (enforcing the 2-red / 2-black split so all 104 cards remain clearable); build up by matching color (`A → K`).
- **Right Foundations:** Completed 13-card `K → A` alternating-color sequences on the tableau may be moved (and automatically clear at turn end, respecting the 2 Red-K / 2 Black-K split) to the 4 Right Foundations.
- **Stock:** Clicking Stock deals **1 face-up card onto each of the 10 tableau columns** (6 full deals of 10 plus a final deal of 7). **No redeals.**
- **Victory:** All 104 cards moved to the 8 Foundations.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 67 cards; deals 1 face-up card per tableau column (no redeals) |
| `1` | Waste | Unused (`deal_to_all_columns`) |
| `2..5` | Left Foundations (4) | Build up `A → K` by color (2 red, 2 black) |
| `6..9` | Right Foundations (4) | Completed 13-card `K → A` alternating-color runs (2 Red-K, 2 Black-K) |
| `10..19` | Tableau (10) | `[8, 7, 6, 5, 4, 3, 2, 1, 1, 0]`; alt-color down, Kings on empty |

### Callbacks & Shared Helpers
- `ren_eval`, `ren_pick`, `ren_drop`, `ren_on_stock`, `ren_te`, and `ft_status` in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations
- **Seed Status:** `verified` (replay-verified solvable seeds `[29, 33, 43]` via `solcli.exe` using the dedicated native solver in `src/game/solver/solver_specialized.cpp`).

---

## 5. References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — [Rouge et Noir rules](https://www.bvssolitaire.com/rules/rouge-et-noir.htm).
- `[GoodsolPGS]` — *Pretty Good Solitaire* (`goodsol.com/pgshelp/rouge_et_noir.htm`).
- `[WolterSolitaire]` — Politaire *Rouge et Noir* listing.

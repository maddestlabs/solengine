---
id: "spiderette_one_suit"
name: "Spiderette One Suit"
aka: ["One-Suit Spiderette"]
family: "Spider"
ancestor: "spiderette"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
---

# Spiderette One Suit

> **One-line summary:** Introductory single-suit Spiderette using four copies of Spades (52 cards) dealt into a 7-column Klondike triangle.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `spiderette_one_suit` |
| **Family** | [Spider](./README.md) |
| **Decks** | 1 (52 cards — 4 copies of Spades) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Spiderette One Suit](https://solitaireengine.org/?game=spiderette_one_suit) |

---

## 1. History & Lineage

- **Lineage:** One-suit relaxation of [Spiderette](./spiderette.md), mirroring the relationship between [Spider (1 Suit)](./spider.md) and classic four-suit Spider `[SolSuite]`, `[GoodsolPGS]`.
- **Nomenclature & Aliases:** Listed as *Spiderette One Suit* in `[SolSuite]` and `[GoodsolPGS]`, and commonly referred to as *One-Suit Spiderette*.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 52 cards consisting of four complete Spade suits (Ace through King × 4).
- **Tableau:** 7 columns dealt in a Klondike triangle (`1, 2, 3, 4, 5, 6, 7` = 28 cards); only the top card of each column starts face-up.
- **Stock:** Remaining 24 cards face-down.
- **Foundations:** 4 empty slots for completed 13-card King-to-Ace runs.

### Play Mechanics
- **Tableau Building:** Build down by rank (since all cards are Spades, every descending sequence is movable as a unit). Any card or descending sequence may fill an empty column.
- **Stock Deals:** Clicking Stock deals 1 face-up card onto each of the 7 tableau columns (3 full deals of 7 plus a final deal of 3 cards). All 7 columns must be non-empty before dealing from Stock. No redeals.
- **Foundations:** Completed 13-card King-to-Ace runs automatically sweep off the tableau to an empty Foundation slot (`+100` score).

### Win & Loss Conditions
- **Victory:** All 4 complete King-to-Ace runs are swept to Foundations.
- **Loss / Deadlock:** No productive moves remain and the Stock is exhausted (or blocked by an empty column that cannot be filled).

### Rule Ambiguities & SolEngine Conventions
| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| **Empty columns on Stock deal** | Forbidden vs. allowed | All 7 columns must be non-empty `[SolSuite]` |
| **Final Stock deal (3 cards)** | Leftmost 3 columns | Deals to columns 1–3 sequentially |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 24 cards; deals 7 per click (3×7 + 3) |
| `1..4` | Foundations | 4 slots for completed K→A runs |
| `5..11` | Tableau | 7 columns (`[1, 2, 3, 4, 5, 6, 7]`), top face-up |

### Callbacks & Shared Helpers
- Reuses the native 7-column Spiderette bindings in [games/spider.eats](../../../games/spider.eats): `sp_eval`, `sp_can_pick`, `sp_can_drop`, `sp_on_stock`, `sp_on_turn_end`, `sp_status`.

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (21 hidden tableau cards + 24 hidden stock cards); thoughtful solver has full visibility.
- **Heuristic:** `sp_eval` rewards completed runs (`+1000`), empty columns (`+40`), descending pairs (`+25`), and penalizes hidden cards (`-15`).
- **Winnability:** High (~90% human estimate in `[SolSuite]`), making seed verification fast and reliable.

---

## 5. References

- `[SolSuite]` — *Spiderette One Suit* rules and game metadata (`solsuite.com/games/spiderette_one_suit.htm`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

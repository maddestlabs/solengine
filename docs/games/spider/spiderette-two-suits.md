---
id: "spiderette_two_suits"
name: "Spiderette Two Suits"
aka: ["Two-Suit Spiderette"]
family: "Spider"
ancestor: "spiderette"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
---

# Spiderette Two Suits

> **One-line summary:** Balanced two-suit Spiderette using two copies each of Spades and Hearts (52 cards) on a 7-column Klondike triangle.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `spiderette_two_suits` |
| **Family** | [Spider](./README.md) |
| **Decks** | 1 (52 cards — 2× Spades, 2× Hearts) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Spiderette Two Suits](https://solitaireengine.org/?game=spiderette_two_suits) |

---

## 1. History & Lineage

- **Lineage:** Intermediate two-suit tier of [Spiderette](./spiderette.md), bridging [Spiderette One Suit](./spiderette-one-suit.md) and classic four-suit Spiderette `[SolSuite]`, `[GoodsolPGS]`.
- **Nomenclature & Aliases:** Listed as *Spiderette Two Suits* in `[SolSuite]` and `[GoodsolPGS]`, and commonly referred to as *Two-Suit Spiderette*.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 52 cards consisting of two complete Spade suits and two complete Heart suits.
- **Tableau:** 7 columns dealt in a Klondike triangle (`1, 2, 3, 4, 5, 6, 7` = 28 cards); only the top card of each column starts face-up.
- **Stock:** Remaining 24 cards face-down.
- **Foundations:** 4 empty slots for completed 13-card same-suit King-to-Ace runs.

### Play Mechanics
- **Tableau Building:** Build down by rank regardless of suit, but only **same-suit** descending sequences move together as a unit. Any card or valid same-suit run may fill an empty column.
- **Stock Deals:** Clicking Stock deals 1 face-up card onto each of the 7 tableau columns (3×7 + 3). All 7 columns must be non-empty before dealing. No redeals.
- **Foundations:** Completed 13-card King-to-Ace same-suit runs automatically sweep to an empty Foundation slot (`+100` score).

### Win & Loss Conditions
- **Victory:** All 4 complete King-to-Ace same-suit runs are swept to Foundations.
- **Loss / Deadlock:** No legal moves remain.

### Rule Ambiguities & SolEngine Conventions
| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| **Empty columns on Stock deal** | Forbidden vs. allowed | All 7 columns must be non-empty `[SolSuite]` |
| **Two-suit pairing** | Spades + Hearts | 2× Spades + 2× Hearts |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 24 cards; deals 7 per click (3×7 + 3) |
| `1..4` | Foundations | 4 slots for completed K→A same-suit runs |
| `5..11` | Tableau | 7 columns (`[1, 2, 3, 4, 5, 6, 7]`), top face-up |

### Callbacks & Shared Helpers
- Reuses `sp_eval`, `sp_can_pick`, `sp_can_drop`, `sp_on_stock`, `sp_on_turn_end`, `sp_status` in [games/spider.eats](../../../games/spider.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (21 hidden tableau cards + 24 hidden stock cards).
- **Heuristic:** `sp_eval` prioritizes completed runs (`+1000`), empty columns (`+40`), same-suit pairs (`+25`) over mixed-suit pairs (`+5`), and uncovering face-down cards (`-15`).
- **Winnability:** Tighter than 2-deck Spider (2 Suits) due to the 7-column layout; creating an empty column early is critical to untangling suit collisions.

---

## 5. References

- `[SolSuite]` — *Spiderette Two Suits* rules and game metadata (`solsuite.com/games/spiderette_two_suits.htm`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

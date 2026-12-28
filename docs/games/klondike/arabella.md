---
id: "arabella"
name: "Arabella"
aka: []
family: "Klondike"
ancestor: "triple_klondike"
decks: 3
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Arabella

> **One-line summary:** Three-deck Triple Klondike hybrid using Spider tableau building (down regardless of suit, moving same-suit runs) with Kings on empty spaces.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `arabella` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 3 (156 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Arabella](https://solitaireengine.org/?game=arabella) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Three-deck Spider-style hybrid of [Triple Klondike](./triple-klondike.md) (analogous to [Lady Jane](./lady-jane.md) in two decks), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 3 standard 52-card decks (156 cards).
- **Tableau:** 13 columns dealt in a triangle (`[1..13]` = 91 cards), with only the top card of each column face-up.
- **Stock:** Remaining 65 cards face-down.
- **Foundations:** 12 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down **regardless of suit**; only descending **same-suit** sequences may be moved together; **Kings only** (or King-led same-suit runs) fill empty columns.
- **Stock & Waste:** Draw 1 card at a time to Waste with **unlimited redeals**.
- **Foundations:** Build up in suit from Ace to King across 12 piles.

### Win & Loss Conditions
- **Victory:** All 156 cards built onto the 12 Foundations (A→K in suit).
- **Loss / Deadlock:** No productive moves remain across the tableau and stock cycle.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 65 cards; Draw 1, unlimited redeals |
| `1` | Waste | Top card playable |
| `2..13` | Foundations | 12 piles, build up in suit A→K |
| `14..26` | Tableau | 13 columns (`1..13` triangle) |

### Callbacks & Shared Helpers
- `arabella` definition sharing the 3-deck Klondike layout with Spider same-suit run picking in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (78 hidden tableau cards + 65 Stock cards).
- **Search Profile:** Any-suit drops make it easy to uncover face-down cards, while preferring same-suit builds preserves movable runs.

---

## 5. References

- `[PySolFC]` — *Arabella* rules (`pysolfc.sourceforge.io/doc/rules/arabella.html`).
- `[WolterSolitaire]` — Politaire *Arabella* listing (`politaire.com/help/arabella`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

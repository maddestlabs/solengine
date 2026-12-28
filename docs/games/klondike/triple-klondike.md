---
id: "triple_klondike"
name: "Triple Klondike"
aka: []
family: "Klondike"
ancestor: "klondike"
decks: 3
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Triple Klondike

> **One-line summary:** Three-deck Klondike with a 13-column triangle (1–13), 12 suit foundations, Draw-1 Stock, and unlimited redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `triple_klondike` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 3 (156 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Triple Klondike](https://solitaireengine.org/?game=triple_klondike) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Three-deck scaling of [Klondike](./klondike.md) and [Double Klondike](./double-klondike.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 3 standard 52-card decks (156 cards).
- **Tableau:** 13 columns dealt in a triangle (`[1..13]` = 91 cards), with only the top card of each column face-up.
- **Stock:** Remaining 65 cards face-down.
- **Foundations:** 12 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered runs move together; **Kings only** (or King-led sequences) fill empty columns.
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
- `triple_klondike` definition and 3-deck Klondike helpers in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (78 hidden tableau cards + 65 Stock cards).
- **Search Profile:** Deep 13-card columns require prioritizing hidden-card flips early while using the unlimited Draw-1 Stock cycle to feed foundations.

---

## 5. References

- `[PySolFC]` — *Triple Klondike* rules (`pysolfc.sourceforge.io/doc/rules/tripleklondike.html`).
- `[WolterSolitaire]` — Politaire *Triple Klondike* listing (`politaire.com/help/tripleklondike`).
- `[GoodsolPGS]` — *Triple Klondike* rules (`goodsol.com/games/tripleklondike.html`).

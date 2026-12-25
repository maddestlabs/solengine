---
id: "racing_aces"
name: "Racing Aces"
aka: []
family: "Aces and Kings"
ancestor: "aces_and_kings"
decks: 3
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/aces_and_kings.eats"
---

# Racing Aces

> **One-line summary:** Three-deck Aces and Kings by Thomas Warfield with 16 suitless racing Foundations (4 Aces up, 4 Sixes down, 4 Sevens up, 4 Kings down), three 13-card Reserves, and 6 tableau slots.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `racing_aces` |
| **Family** | Aces and Kings |
| **Decks** | 3 (156 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/aces_and_kings.eats](../../../games/aces_and_kings.eats) |
| **Play Online** | [Play Racing Aces](https://solitaireengine.org/?game=racing_aces) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Three-deck four-track expansion of [Aces and Kings](./aces-and-kings.md), documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 3 standard 52-card decks (156 cards).
- **Reserves:** 3 face-up reserve piles of 13 cards each (39 cards).
- **Tableau:** 6 single-card slots dealt 1 face-up card each.
- **Stock:** Remaining 111 cards face-down.
- **Foundations:** 16 empty suitless piles in four groups of 4: Aces UP, Sixes DOWN, Sevens UP, Kings DOWN.

### Play Mechanics
- **Foundations:** Build regardless of suit (wrapping if needed, max 13 cards per pile): 4 Aces UP, 4 Sixes DOWN, 4 Sevens UP, 4 Kings DOWN. Top cards may shift freely between matching Foundations.
- **Tableau:** No building on the 6 slots; emptied slots auto-refill from Stock (and from Waste once Stock is empty).
- **Stock & Waste:** Draw 1 card at a time to Waste; **no redeals**.

### Win & Loss Conditions
- **Victory:** All 156 cards built onto the 16 Foundations.
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Stock & Waste | 111 cards; Draw 1, 0 redeals |
| `2..17` | 16 Foundations | 4 A-up, 4 6-down, 4 7-up, 4 K-down (suitless) |
| `18..20` | 3 Reserves | Three 13-card face-up piles |
| `21..26` | 6 Tableau Slots | Single-card auto-refilling slots |

### Callbacks & Shared Helpers
- `ra_eval`, `ra_pick`, `ra_drop`, `aak_stock`, `ra_te`, and `ra_status` in [games/aces_and_kings.eats](../../../games/aces_and_kings.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (111 Stock cards).
- **Search Profile:** Four intersecting foundation tracks with cross-foundation shifting make *Racing Aces* a deep tactical puzzle (~15% win rate).

---

## 5. References

- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
- `[PySolFC]` — *Racing Aces* rules (`pysolfc.sourceforge.io/doc/rules/racingaces.html`).
- `[WolterSolitaire]` — Politaire *Racing Aces* listing (`politaire.com/help/racingaces`).

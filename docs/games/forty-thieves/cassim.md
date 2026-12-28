---
id: "cassim"
name: "Cassim"
aka: []
family: "Forty Thieves"
ancestor: "big_forty"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
---

# Cassim

> **One-line summary:** One-deck Big Forty with 4 pre-placed Aces: 7 open columns of 4 building down in same suit with movable runs and unlimited redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `cassim` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Cassim](https://solitaireengine.org/?game=cassim) |

---

## 1. History & Lineage

- **Lineage:** Compact single-deck cousin of [Big Forty](./big-forty.md) (named after Ali Baba's brother Cassim from *Ali Baba and the Forty Thieves*), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Foundations:** All 4 Aces are pre-placed on the 4 Foundations.
- **Tableau:** 7 open columns of 4 cards each (28 cards face-up).
- **Stock:** Remaining 20 cards face-down.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**; properly ordered same-suit descending runs move together as a unit; any card or valid run fills an empty column.
- **Stock & Waste:** Draw 1 card at a time to Waste with **unlimited redeals**.
- **Foundations:** Build up in suit from the pre-placed Aces to Kings.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain across a full Stock cycle.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 20 cards; Draw 1, unlimited redeals |
| `1` | Waste | Top card playable |
| `2..5` | Foundations | 4 pre-placed Aces; build up in suit to King |
| `6..12` | Tableau | 7 open columns of 4 |

### Callbacks & Shared Helpers
- `cas_deal`, `cas_eval`, `cas_pick`, `cas_drop`, `cas_stock`, and `ffav_status` in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (20-card Stock).
- **Search Profile:** Pre-placed Aces, 7 open columns, sequence movement, and unlimited redeals make Cassim very approachable and fast to solve.

---

## 5. References

- `[PySolFC]` — *Cassim* rules (`pysolfc.sourceforge.io/doc/rules/cassim.html`).
- `[WolterSolitaire]` — Politaire *Cassim* listing (`politaire.com/help/cassim`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

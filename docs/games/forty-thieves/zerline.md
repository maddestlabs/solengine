---
id: "zerline"
name: "Zerline"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
---

# Zerline

> **One-line summary:** German two-deck classic where Kings are low and Queens are high: 8 Foundations build K→A→…→Q in suit, 8 open 5-card columns build down any suit (Queens to empty), with 4 storage cells.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `zerline` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Zerline](https://solitaireengine.org/?game=zerline) |

---

## 1. History & Lineage

- **Lineage:** Traditional German two-deck patience with King-low / Queen-high rank order, documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 8 open columns of 5 face-up cards each (40 cards).
- **Reserve Cells:** 4 empty single-card storage slots.
- **Stock:** Remaining 64 cards face-down.
- **Foundations:** 8 empty piles.

### Play Mechanics
- **Foundations:** Start on **Kings** and build up in suit wrapping around to **Queens** (`K → A → 2 → ... → J → Q`, 13 cards each).
- **Tableau Building:** Build down **regardless of suit** (wrapping A→K), moving **one card at a time**.
- **Empty Columns:** Only a **Queen** may fill an empty tableau column.
- **Reserve Cells:** Up to 4 single cards from the tableau may be parked temporarily in the 4 reserve cells and played back to Foundations or Tableau.
- **Stock & Waste:** Draw 1 card at a time to Waste; **no redeals**.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (K→Q in suit).
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 64 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | 8 piles; K→A→…→Q in suit |
| `10..13` | Reserve Cells | 4 single-card storage slots |
| `14..21` | Tableau | 8 open columns × 5 cards (Queens on empty) |

### Callbacks & Shared Helpers
- `zrl_eval`, `zrl_pick`, `zrl_drop`, `ft_on_stock`, and `ft_status` in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (40 open tableau cards + 64 hidden Stock cards).
- **Search Profile:** Uncovering Kings early to open the foundations while keeping at least 1–2 storage cells free is essential.

---

## 5. References

- `[GoodsolPGS]` — *Zerline* rules (`goodsol.com/games/zerline.html`).
- `[PySolFC]` — *Zerline* rules (`pysolfc.sourceforge.io/doc/rules/zerline.html`).
- `[WolterSolitaire]` — Politaire *Zerline* listing (`politaire.com/help/zerline`).

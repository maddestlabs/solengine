---
id: "mamy_susan"
name: "Mamy Susan"
aka: []
family: "Terrace"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/terrace.eats"
---

# Mamy Susan

> **One-line summary:** Forty Thieves meets Terrace: 10×4 open alternating-color tableau, 6-card foundation-only Reserve, and Draw-1 Stock with no redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `mamy_susan` |
| **Family** | [Terrace](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/terrace.eats](../../../games/terrace.eats) |
| **Play Online** | [Play Mamy Susan](https://solitaireengine.org/?game=mamy_susan) |

---

## 1. History & Lineage

- **Lineage:** Hybrid combining the 10×4 single-card tableau of [Forty Thieves](../forty-thieves/forty-thieves.md) (switched to alternating colors) with the foundation-only reserve mechanic of [Terrace](./terrace.md), documented in `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 10 open columns of 4 cards each (40 cards face-up).
- **Reserve:** 6 cards dealt into a single Reserve pile with only the top card face-up.
- **Stock:** Remaining 58 cards face-down.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**, moving one card at a time. Any single card may fill an empty column.
- **Reserve:** Only the top card is available, and it may play **only to the Foundations** `[PySolFC]`, `[GoodsolPGS]`.
- **Stock & Waste:** Draw 1 card at a time to Waste; no redeals.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 58 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | 8 piles, build up in suit A→K |
| `10..19` | Tableau | 10 open columns of 4 (`[4×10]`) |
| `20` | Reserve | 6 cards (top face-up); plays to Foundations only |

### Callbacks & Shared Helpers
- `msus_deal`, `msus_eval`, `msus_pick`, `msus_drop`, `msus_te`, `t2_stock`, and `t2_status` in [games/terrace.eats](../../../games/terrace.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (58-card Stock + 5 face-down Reserve cards).
- **Search Profile:** Alternating-color building across 10 open columns makes creating empty columns and managing the Waste far more forgiving than same-suit Forty Thieves, while the 6-card foundation-only Reserve requires steady foundation progress.

---

## 5. References

- `[GoodsolPGS]` — *Mamy Susan* rules (`goodsol.com/games/mamysusan.html`).
- `[PySolFC]` — *Mamy Susan* rules (`pysolfc.sourceforge.io/doc/rules/mamysusan.html`).
- `[WolterSolitaire]` — Politaire *Mamy Susan* listing (`politaire.com/help/mamysusan`).

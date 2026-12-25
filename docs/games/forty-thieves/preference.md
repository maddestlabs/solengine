---
id: "preference"
name: "Preference"
aka: []
family: "Forty Thieves"
ancestor: "fortunes_favor"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
---

# Preference

> **One-line summary:** Tighter Fortune's Favor with 8 auto-refilling single-card columns, 4 pre-placed Aces, and single-pass Draw-1 Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `preference` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Preference](https://solitaireengine.org/?game=preference) |

---

## 1. History & Lineage

- **Lineage:** Eight-column tightening of [Fortune's Favor](./fortunes-favor.md) (which uses 12 columns), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Foundations:** All 4 Aces are pre-placed on the 4 Foundations.
- **Tableau:** 8 open columns, each dealt 1 card.
- **Stock:** Remaining 40 cards face-down.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**, moving one card at a time. Empty columns **automatically refill** from Waste (or Stock if Waste is empty).
- **Stock & Waste:** Draw 1 card at a time to Waste; no redeals.
- **Foundations:** Build up in suit from the pre-placed Aces to Kings.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 40 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable; auto-refills empty columns |
| `2..5` | Foundations | 4 pre-placed Aces; build up in suit to King |
| `6..13` | Tableau | 8 columns of 1 (auto-refill) |

### Callbacks & Shared Helpers
- `pref_deal`, `pref_eval`, `pref_pick`, `pref_drop`, `pref_te`, `ft_on_stock`, and `ffav_status` in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (40-card hidden Stock).
- **Search Profile:** Four fewer columns than Fortune's Favor make column discipline critical while keeping single-deck native search very fast.

---

## 5. References

- `[PySolFC]` — *Preference* rules (`pysolfc.sourceforge.io/doc/rules/preference.html`).
- `[WolterSolitaire]` — Politaire *Preference* listing (`politaire.com/help/preference`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

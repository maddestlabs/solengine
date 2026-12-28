---
id: "empress_of_italy"
name: "Empress of Italy"
aka: []
family: "Terrace"
ancestor: "terrace"
decks: 4
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/terrace.eats"
---

# Empress of Italy

> **One-line summary:** Four-deck Terrace / Queen of Italy expansion by Thomas Warfield with 16 alternating-color wrapping Foundations, 11 auto-refilling Tableau columns, and a 19-card Terrace Reserve.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `empress_of_italy` |
| **Family** | [Terrace](./README.md) |
| **Decks** | 4 (208 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `placeholder` |
| **Eatscript Source** | [games/terrace.eats](../../../games/terrace.eats) |
| **Play Online** | [Play Empress of Italy](https://solitaireengine.org/?game=empress_of_italy) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Four-deck scaling of [Terrace](./terrace.md) (*Queen of Italy*), documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 4 standard 52-card decks (208 cards).
- **Foundations:** 16 piles; 1 starter card is dealt face-up to Foundation 1 to establish the **base rank** for all 16 Foundations.
- **Terrace Reserve:** 19 cards dealt face-up into a single Reserve pile.
- **Tableau:** 11 columns of 1 face-up card each.
- **Stock:** Remaining 177 cards face-down.

### Play Mechanics
- **Foundations:** Build **up in alternating colors** from the dealt base rank, **wrapping King to Ace** (13 cards per pile).
- **Tableau:** Build **down in alternating colors** (wrapping Ace to King), moving **one card at a time**. Empty tableau columns auto-refill from Waste (or Stock if Waste is empty).
- **Terrace Reserve:** Only the top card is playable, and it may play **only directly to the Foundations**.
- **Stock & Waste:** Draw 1 card at a time to Waste; **no redeals**.

### Win & Loss Conditions
- **Victory:** All 208 cards built onto the 16 Foundations.
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 177 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..17` | Foundations | 16 piles; up alt-color wrap K→A from `BASE_RANK` |
| `18..28` | Tableau | 11 columns × 1 (auto-refill from Waste/Stock) |
| `29` | Terrace Reserve | 19 face-up cards; plays to Foundations only |

### Callbacks & Shared Helpers
- `eoi_deal`, `eoi_eval`, `eoi_pick`, `eoi_drop`, `t2_stock`, `eoi_te`, and `eoi_status` in [games/terrace.eats](../../../games/terrace.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (19 visible Reserve cards + 177 hidden Stock cards).
- **Search Profile:** Prioritizing Reserve-to-Foundation plays prevents the 19-card Terrace from becoming stranded at the end of the 4-deck Stock.

---

## 5. References

- `[GoodsolPGS]` — *Empress of Italy* rules (`goodsol.com/games/empressofitaly.html`).
- `[PySolFC]` — *Empress of Italy* rules (`pysolfc.sourceforge.io/doc/rules/empressofitaly.html`).
- `[WolterSolitaire]` — Politaire *Empress of Italy* listing (`politaire.com/help/empressofitaly`).

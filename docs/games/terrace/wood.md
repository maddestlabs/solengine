---
id: "wood"
name: "Wood"
aka: []
family: "Terrace"
ancestor: "terrace"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/terrace.eats"
---

# Wood

> **One-line summary:** Two-deck Terrace cousin with 8 auto-refilling Tableau columns, 8 alternating-color wrapping Foundations from a dealt base rank, and a 10-card foundation-only Reserve.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `wood` |
| **Family** | [Terrace](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/terrace.eats](../../../games/terrace.eats) |
| **Play Online** | [Play Wood](https://solitaireengine.org/?game=wood) |

---

## 1. History & Lineage

- **Lineage:** Compact 10-card-reserve cousin of [Terrace](./terrace.md) and [Signora](./signora.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Foundations:** 8 piles; 1 starter card is dealt to Foundation 1 to set the wrapping **base rank**.
- **Terrace Reserve:** 10 face-up cards.
- **Tableau:** 8 columns dealt 1 face-up card each.
- **Stock:** Remaining 85 cards face-down.

### Play Mechanics
- **Foundations:** Build **up in alternating colors** from the dealt base rank, **wrapping King to Ace** (13 cards each).
- **Tableau:** Build **down in alternating colors** (wrapping A→K), moving **one card at a time**. Emptied columns auto-refill from Waste (or Stock).
- **Terrace Reserve:** Top card plays **only directly to the Foundations**.
- **Stock & Waste:** Draw 1 card at a time to Waste; **no redeals**.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations.
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Stock & Waste | 85 cards; Draw 1, 0 redeals |
| `2..9` | Foundations | 8 piles; up alt-color wrap K→A from `BASE_RANK` |
| `10..17` | Tableau | 8 columns (1 each, auto-refill from Waste/Stock) |
| `18` | Terrace Reserve | 10 face-up cards; plays to Foundations only |

### Callbacks & Shared Helpers
- `wd_deal`, `wd_eval`, `wd_pick`, `wd_drop`, `wd_te` delegating to shared `t2_*` helpers in [games/terrace.eats](../../../games/terrace.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (85 Stock cards).
- **Search Profile:** Shares the 2-deck Terrace solver profile; clearing the 10-card Reserve early prevents late-game stranding.

---

## 5. References

- `[PySolFC]` — *Wood* rules (`pysolfc.sourceforge.io/doc/rules/wood.html`).
- `[WolterSolitaire]` — Politaire *Wood* listing (`politaire.com/help/wood`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

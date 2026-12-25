---
id: "acey_and_kingsley"
name: "Acey and Kingsley"
aka: []
family: "Aces and Kings"
ancestor: "aces_and_kings"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/aces_and_kings.eats"
---

# Acey and Kingsley

> **One-line summary:** Two-deck Aces and Kings variant by Thomas Warfield with 4 Aces and 4 Kings pre-dealt to the 8 suitless dual Foundations and auto-refilling tableau slots.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `acey_and_kingsley` |
| **Family** | Aces and Kings |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `placeholder` |
| **Eatscript Source** | [games/aces_and_kings.eats](../../../games/aces_and_kings.eats) |
| **Play Online** | [Play Acey and Kingsley](https://solitaireengine.org/?game=acey_and_kingsley) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Pre-seeded variant of [Aces and Kings](./aces-and-kings.md), documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Foundations:** 8 piles — **4 Aces** are pre-dealt to Foundations 1–4 and **4 Kings** are pre-dealt to Foundations 5–8.
- **Reserves:** 2 face-up reserve piles of 13 cards each (26 cards).
- **Tableau:** 4 single-card tableau slots dealt 1 face-up card each.
- **Stock:** Remaining 66 cards face-down.

### Play Mechanics
- **Foundations:** Foundations 1–4 build **up** from Ace to King regardless of suit; Foundations 5–8 build **down** from King to Ace regardless of suit. Top cards may shift between foundations.
- **Tableau:** No building on the tableau. Emptied slots auto-refill from the Stock (and from Waste once Stock is empty).
- **Reserves:** Top card of each 13-card reserve plays to the Foundations.
- **Stock & Waste:** Draw 1 card at a time to Waste; **no redeals**.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations.
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 66 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..5` | Foundations Up | Pre-seeded with 4 Aces (A→K, any suit) |
| `6..9` | Foundations Down | Pre-seeded with 4 Kings (K→A, any suit) |
| `10..11` | Reserves | Two 13-card face-up piles |
| `12..15` | Tableau Slots | 4 single-card slots (auto-refill from Stock) |

### Callbacks & Shared Helpers
- `ak2_deal`, `ak2_te`, and shared `aak_*` callbacks in [games/aces_and_kings.eats](../../../games/aces_and_kings.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (66 hidden Stock cards).
- **Search Profile:** Cross-foundation transfers ("worrying") and preserving reserve access are central to clearing both 13-card stacks.

---

## 5. References

- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
- `[PySolFC]` — *Acey and Kingsley* rules (`pysolfc.sourceforge.io/doc/rules/aceyandkingsley.html`).
- `[WolterSolitaire]` — Politaire *Acey and Kingsley* listing (`politaire.com/help/aceyandkingsley`).

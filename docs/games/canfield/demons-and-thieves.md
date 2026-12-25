---
id: "demons_and_thieves"
name: "Demons and Thieves"
aka: []
family: "Canfield"
ancestor: "canfield"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/canfield.eats"
---

# Demons and Thieves

> **One-line summary:** Two-deck Canfield + Forty Thieves hybrid by Thomas Warfield with 8 wrapping Foundations, a 13-card Reserve, 4 alternating-color Canfield columns, and 5 same-suit Forty Thieves columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `demons_and_thieves` |
| **Family** | [Canfield](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats) |
| **Play Online** | [Play Demons and Thieves](https://solitaireengine.org/?game=demons_and_thieves) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Hybrid combining [Canfield](./canfield.md) ("Demon") on the left wing with [Forty Thieves](../forty-thieves/forty-thieves.md) on the right wing, documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Foundations:** 8 piles; 1 card is dealt face-up to Foundation 1 to establish the **base rank** for all 8 Foundations.
- **Reserve:** 13 cards dealt to a Reserve pile (top card face-up).
- **Left Tableau (Canfield Wing):** 4 columns of 1 face-up card each.
- **Right Tableau (Forty Thieves Wing):** 5 columns of 8 face-up cards each (40 cards).
- **Stock:** Remaining 46 cards face-down.

### Play Mechanics
- **Foundations:** Build up in suit from the dealt base rank, **wrapping King to Ace**.
- **Left Tableau (4 columns):** Build down in **alternating colors**; ordered alternating-color runs move together; any card or valid run fills an empty column.
- **Right Tableau (5 columns):** Build down in **same suit**; ordered same-suit runs move together; any card or valid run fills an empty column.
- **Reserve:** Top card plays to Foundations or either Tableau wing; newly exposed Reserve cards flip face-up automatically.
- **Stock & Waste:** Draw 1 card at a time to Waste with **2 redeals** (3 passes total).

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations.
- **Loss / Deadlock:** All 3 passes through the Stock are exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 46 cards; Draw 1, 2 redeals |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | 8 piles; wrap K→A from `BASE_RANK` |
| `10` | Reserve | 13 cards (top face-up) |
| `11..14` | Left Tableau | 4 Canfield columns (alt-color) |
| `15..19` | Right Tableau | 5 Forty Thieves columns (8 cards each, same-suit) |

### Callbacks & Shared Helpers
- `dt_deal`, `dt_eval`, `dt_pick`, `dt_drop`, `dt_stock`, `dt_te`, and `dt_status` in [games/canfield.eats](../../../games/canfield.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (12 hidden Reserve cards + 46 hidden Stock cards).
- **Search Profile:** Clearing the 13-card Reserve and carving empty spaces in the 5 deep Forty Thieves columns are key to unlocking buried base-rank cards.

---

## 5. References

- `[GoodsolPGS]` — *Demons and Thieves* rules (`goodsol.com/games/demonsandthieves.html`).
- `[PySolFC]` — *Demons and Thieves* rules (`pysolfc.sourceforge.io/doc/rules/demonsandthieves.html`).
- `[WolterSolitaire]` — Politaire *Demons and Thieves* listing (`politaire.com/help/demonsandthieves`).

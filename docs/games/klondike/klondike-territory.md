---
id: "klondike_territory"
name: "Klondike Territory"
aka: []
family: "Klondike"
ancestor: "northwest_territory"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Klondike Territory

> **One-line summary:** Klondike with its entire 24-card Stock dealt face-up as an open Reserve alongside the classic 1–7 Klondike triangle.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `klondike_territory` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Klondike Territory](https://solitaireengine.org/?game=klondike_territory) |

---

## 1. History & Lineage

- **Lineage:** Seven-column sibling of [Northwest Territory](./northwest-territory.md) (which uses an 8-column triangle + 16-card open reserve), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau:** 7 columns dealt in a classic Klondike triangle (`[1, 2, 3, 4, 5, 6, 7]` = 28 cards), only top cards face-up.
- **Reserve:** All 24 remaining cards dealt face-up into 24 open single-card reserve slots (playable at any time; cannot be refilled).
- **Foundations:** 4 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered runs move together; only a **King** (or run headed by a King) may fill an empty column.
- **Reserve:** Any of the 24 reserve cards may play onto a Foundation or Tableau column; empty reserve slots stay empty.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..23` | Open Reserve | 24 face-up reserve cards (no drop) |
| `24..27` | Foundations | Build up in suit A→K |
| `28..34` | Tableau | 1–7 Klondike triangle |

### Callbacks & Shared Helpers
- `kt_on_deal`, `kt_eval`, `kt_pick`, `kt_drop`, `kt_te`, and `kt_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (21 hidden tableau cards; all 24 reserve cards completely visible).
- **Search Profile:** Full visibility and random access to all 24 reserve cards yield a very high win rate.

---

## 5. References

- `[PySolFC]` — *Klondike Territory* rules (`pysolfc.sourceforge.io/doc/rules/klondiketerritory.html`).
- `[WolterSolitaire]` — Politaire *Klondike Territory* listing (`politaire.com/help/klondiketerritory`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

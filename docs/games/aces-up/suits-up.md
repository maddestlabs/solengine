---
id: "suits_up"
name: "Suits Up"
aka:
  - "Deck"
family: "Aces Up"
ancestor: "aces_up"
decks: 1
info_type: "half_open"
mechanic: "pairing"
status: "implemented"
eatscript: "../../../games/aces_up.eats"
---

# Suits Up

> **One-line summary:** Aces Up cousin (also known as *Deck*) discarding any exposed top card outranked by another same-suit top card (Aces high); discard 48 cards leaving 4 to win.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `suits_up` |
| **Family** | Aces Up |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/aces_up.eats](../../../games/aces_up.eats) |
| **Play Online** | [Play Suits Up](https://solitaireengine.org/?game=suits_up) |

---

## 1. History & Lineage

- **Lineage:** Direct cousin of [Aces Up](./aces-up.md) (cataloged as *Deck* in `[PySolFC]`), documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Tableau:** 4 piles dealt 1 face-up card each.
- **Stock:** Remaining 48 cards face-down.
- **Discard:** 1 pile for removed cards.

### Play Mechanics
- **Discarding:** Discard any exposed top tableau card if another tableau pile displays a **higher-ranked card of the same suit** (Aces high).
- **Empty Spaces:** Move any exposed top card into an empty tableau pile.
- **Stock:** Clicking the Stock deals 1 face-up card onto each of the 4 tableau piles (no redeals).

### Win & Loss Conditions
- **Victory:** Stock is empty and 48 cards have been discarded, leaving only 4 cards (one per suit).
- **Loss / Deadlock:** Stock exhausted and no legal discards or empty-column moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 48 cards; deals 4 per click |
| `2` | Discard | Cleared outranked cards (win at 48) |
| `3..6` | Tableau | 4 piles; any top card fills empty piles |

### Callbacks & Shared Helpers
- `su_status` paired with shared `aces_up_*` callbacks in [games/aces_up.eats](../../../games/aces_up.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (48 Stock cards).
- **Search Profile:** Shares the fast `Aces Up` decision profile with compact 4-pile branching.

---

## 5. References

- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
- `[PySolFC]` — *Deck* rules (`pysolfc.sourceforge.io/doc/rules/deck.html`).
- `[WolterSolitaire]` — Politaire *Suits Up* listing (`politaire.com/help/suitsup`).

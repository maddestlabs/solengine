---
id: "chequers"
name: "Chequers"
aka: []
family: "St. Helena"
ancestor: "st_helena"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/st_helena.eats"
---

# Chequers

> **One-line summary:** Two-deck open dual-foundation puzzle with 25 four-card piles plus a 4-card auto-refilling Reserve, building up or down in suit (wrapping K↔A).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `chequers` |
| **Family** | St. Helena |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/st_helena.eats](../../../games/st_helena.eats) |
| **Play Online** | [Play Chequers](https://solitaireengine.org/?game=chequers) |

---

## 1. History & Lineage

- **Lineage:** Open 25-pile cousin of [St. Helena](./st-helena.md) and [Capricieuse](./capricieuse.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 25 open piles of 4 face-up cards each (100 cards).
- **Reserve:** Remaining 4 cards in a Reserve pile (top face-up).
- **Foundations:** 8 empty suit piles (4 Up from Aces, 4 Down from Kings).

### Play Mechanics
- **Foundations:** Foundations 1–4 build **up in suit** from Ace to King; Foundations 5–8 build **down in suit** from King to Ace.
- **Tableau Building:** Build **up or down in suit** (**wrapping K↔A**), moving **one card at a time**.
- **Empty Columns:** Automatically refilled from the 4-card Reserve; once the Reserve is empty, **any** single card may fill an empty pile.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `2..5` | Foundations Up | 4 piles; A→K in suit |
| `6..9` | Foundations Down | 4 piles; K→A in suit |
| `10..34` | Tableau | 25 open piles × 4 cards |
| `35` | Reserve | 4 cards; auto-refills empty piles |

### Callbacks & Shared Helpers
- `chq_deal`, `chq_eval`, `chq_pick`, `chq_drop`, `chq_te`, and `chq_status` in [games/st_helena.eats](../../../games/st_helena.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (100 open tableau cards + 4-card Reserve).
- **Search Profile:** Bidirectional wrapping same-suit building across 25 piles creates rich puzzle paths once the 4-card Reserve empties into free working spaces.

---

## 5. References

- `[PySolFC]` — *Chequers* rules (`pysolfc.sourceforge.io/doc/rules/chequers.html`).
- `[WolterSolitaire]` — Politaire *Chequers* listing (`politaire.com/help/chequers`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

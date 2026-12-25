---
id: "little_billie"
name: "Little Billie"
aka:
  - "Little Billee"
family: "Fan"
ancestor: "buffalo_bill"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
---

# Little Billie

> **One-line summary:** Classic two-deck open fan puzzle by Mary Whitmore Jones (~1900) with 24 open 4-card fans, 8 pre-filled single-card Reserve Cells, and 8 dual (4 Ace-up, 4 King-down) Foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `little_billie` |
| **Family** | [Fan](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Little Billie](https://solitaireengine.org/?game=little_billie) |

---

## 1. History & Lineage

- **Origin:** Described by Mary Whitmore Jones around 1900; direct parent of David Parlett's [Buffalo Bill](./buffalo-bill.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Fans:** 24 open fans of 4 face-up cards each (96 cards).
- **Reserve Cells:** 8 single-card cells, each pre-filled with 1 face-up card (8 cards).
- **Foundations:** 8 empty suit piles (4 Up from Aces, 4 Down from Kings).

### Play Mechanics
- **No Building on Fans:** Cards cannot be stacked onto fans, and emptied fans cannot be refilled.
- **Reserve Cells:** Top cards from fans may be moved into empty Reserve Cells (1 card per cell) to uncover buried cards.
- **Foundations:** Foundations 1–4 build **up in suit** from Ace to King; Foundations 5–8 build **down in suit** from King to Ace.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..7` | Reserve Cells | 8 single-card cells (pre-filled with 1 each) |
| `8..11` | Foundations Up | 4 piles; A→K in suit |
| `12..15` | Foundations Down | 4 piles; K→A in suit |
| `16..39` | Fans | 24 open fans × 4 cards (no building) |

### Callbacks & Shared Helpers
- `lb_deal`, `lb_eval`, `lb_pick`, `lb_drop`, and `lb_status` in [games/fan.eats](../../../games/fan.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Fully open (104 visible cards).
- **Search Profile:** No tableau-to-tableau building keeps branching compact, focusing search on optimal Reserve Cell usage.

---

## 5. References

- `[PySolFC]` — *Little Billie* rules (`pysolfc.sourceforge.io/doc/rules/littlebillie.html`).
- `[WolterSolitaire]` — Politaire *Little Billie* listing (`politaire.com/help/littlebillie`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

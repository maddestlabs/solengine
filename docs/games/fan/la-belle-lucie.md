---
id: "la_belle_lucie"
name: "La Belle Lucie"
aka: ["Midnight Oil", "Clover Leaf", "Three Shuffles and a Draw"]
family: "Fan"
ancestor: null
decks: 1
info_type: "open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/fan.eats"
video: null
---

# La Belle Lucie

> **One-line summary:** The quintessential Victorian fan patience — 18 open fans of 3 cards, strict same-suit single-card building, empty fans stay empty, and 2 shuffled redeals.

| Field | Value |
| :--- | :--- |
| **Game ID** | `la_belle_lucie` |
| **Family** | [Fan Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (all 52 cards visible at deal) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats#L74-L113) |
| **Play Online** | [Play La Belle Lucie](https://solitaireengine.org/?game=la_belle_lucie) |

---

## 1. History & Lineage

- **19th-Century Classic:** One of the oldest and most celebrated English/French fan patiences, appearing in Lady Adelaide Cadogan `[Cadogan1870]`, `[Dick1883]`, `[MoreheadMottSmith1949]`, and `[Parlett1979]`.
- **The "Merci" Rule:** Traditional parlor play sometimes permits a single emergency extraction ("*merci*") of one buried card on the final redeal (the *Three Shuffles and a Draw* variant); strict digital rules omit the *merci* `[Parlett1979]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, dealt completely face-up.
- **Tableau (18 fans):** 17 fans of 3 cards + 1 single-card fan (52 cards).
- **Foundations (4 piles):** Start empty.

### Play Mechanics
- **Foundations:** Build **up in suit** from Ace to King.
- **Tableau:** Build **down in the same suit** (single top card only).
- **Empty Fans:** **Cannot be filled** once emptied.
- **Redeals:** Up to **2 shuffled redeals** — gather all remaining tableau cards, shuffle, and re-deal into fresh fans of 3 (with any remainder in the final fan).

### Win & Loss Conditions
- **Victory:** All 52 cards reach the 4 Foundations.
- **Loss / Deadlock:** Both redeals are used and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

Defined in [games/fan.eats](../../../games/fan.eats#L74-L113) with `layout: "fan_grid"`, `tableaus: 18`, `foundations: 4`, `max_redeals: 2`.

---

## 4. Solver Considerations

- Even with 2 shuffled redeals, La Belle Lucie is a demanding classic (~15–25% winnable under strong play without the *merci* rule `[WolterSolitaire]`, `[GoodsolPGS]`).
- Focus on freeing buried Aces/Twos and unblocking Kings before spending a redeal.

---

## 5. References
- `[Cadogan1870]`, `[Dick1883]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[WolterSolitaire]`, `[GoodsolPGS]`.

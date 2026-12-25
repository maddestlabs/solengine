---
id: "scorpion"
name: "Scorpion"
aka: ["Scorpion Solitaire"]
family: "Scorpion"
ancestor: "spider_4_suits"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/scorpion.eats"
video: null
---

# Scorpion

> **One-line summary:** The stinging hybrid of Spider and Yukon — build 4 complete K→A same-suit runs on 7 columns using free-stack movement, with only Kings allowed in empty spaces and a 3-card reserve tail.

| Field | Value |
| :--- | :--- |
| **Game ID** | `scorpion` |
| **Family** | [Scorpion Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (12 face-down tableau cards + 3-card Stock tail) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/scorpion.eats](../../../games/scorpion.eats#L10-L170) |
| **Play Online** | [Play Scorpion](https://solitaireengine.org/?game=scorpion) |

---

## 1. History & Lineage

- **Origin:** Classic 20th-century single-deck patience documented in `[MoreheadMottSmith1949]` and `[Parlett1979]`. Its 3-card reserve stock is affectionately called the **Scorpion's Tail** — held back until you need a last-ditch injection of fresh cards onto columns 1–3.
- **Lineage:** Hybrid descendant of [Spider](../spider/spider.md) (in-tableau K→A same-suit runs) and [Yukon](../yukon/yukon.md) (free-stack movement); direct parent of [Wasp](wasp.md).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau (7 columns):** 7 cards per column (49 cards). The bottom 3 cards of Columns 1–4 start **face-down** (12 hidden cards); all other tableau cards start face-up.
- **Stock ("Tail"):** Remaining 3 cards face-down.
- **Foundations (4 piles):** Receive completed K→A same-suit runs.

### Play Mechanics
- **Free-Stack Movement:** Pick up **any face-up card** together with **all cards resting on top of it**, regardless of whether they form an ordered sequence.
- **Building:** Drop onto a tableau top card that is **one rank higher in the same suit** (`Q♠` on `K♠`).
- **Empty Columns:** **Only a King** (with any cards above it) may fill an empty column.
- **Stock Tail:** Click Stock once (at any time) to deal the 3 reserve cards face-up onto the first 3 tableau columns.
- **Clearing Runs:** Completed K→A same-suit runs automatically move to Foundations (`+100` score).

### Win & Loss Conditions
- **Victory:** All 4 K→A same-suit runs reach the Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

Defined in [games/scorpion.eats](../../../games/scorpion.eats#L10-L170).
- **Zone Map:** `0` Stock (3), `2..5` Foundations (4), `6..12` Tableau columns (`[7×7]`).
- **Callbacks:** `scorp_on_deal`, `scorp_can_pick`, `scorpion_drop` (`king_only_empty = True`), `scorp_on_stock`, `scorp_on_turn_end`, `scorp_status`, `scorp_eval`.

---

## 4. Solver Considerations

- Scorpion is notoriously unforgiving — because every Ace is a dead end (nothing can be built on an Ace) and empty spaces accept only Kings, human win rates are typically **~5–10%**, with thoughtful solvability around ~20–30% `[WolterSolitaire]`, `[GoodsolPGS]`.
- Delay dealing the 3-card Stock tail until you have uncovered as many of the 12 face-down cards as possible.

---

## 5. References
- `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[WolterSolitaire]`, `[GoodsolPGS]`, `[PySolFC]`.

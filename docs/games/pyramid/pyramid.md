---
id: "pyramid"
name: "Pyramid"
aka: ["Pile of 28", "Solitaire 13"]
family: "Pyramid"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "pairing"
status: "documented"
eatscript: "../../../games/pyramid.eats"
video: null
---

# Pyramid

> **One-line summary:** The quintessential addition-pairing solitaire — dismantle a 28-card overlapping triangle by pairing uncovered cards that sum to 13.

| Field | Value |
| :--- | :--- |
| **Game ID** | `pyramid` |
| **Family** | [Pyramid Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (28 face-up Pyramid cards + 24 face-down Stock cards) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/pyramid.eats](../../../games/pyramid.eats#L15-L188) |
| **Play Online** | [Play Pyramid](https://solitaireengine.org/?game=pyramid) |

---

## 1. History & Lineage

- **Early 20th-Century Favorite:** Standard in `[MoreheadMottSmith1949]` and `[Parlett1979]`, evolving out of 19th-century addition patiences like *Monte Carlo* and *Thirteens* by introducing a **2D overlapping planar pyramid** where each upper card is blocked by the two cards resting directly beneath it.
- **Lineage:** Parent of open-information [Giza](giza.md) (invented by Michael Keller) and numerous stock-rule variants (*Tut's Tomb*, *Relaxed Pyramid*, *Apophis*).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Pyramid (28 cards):** 7 overlapping rows of `1, 2, 3, 4, 5, 6, 7` face-up cards. A card is **uncovered** only when neither of the two cards directly below it remains.
- **Stock:** Remaining 24 cards face-down.
- **Waste & Foundation (Discard):** Start empty.

### Play Mechanics
- **Pair to 13:** Drag one uncovered card onto another uncovered card (from Pyramid, Stock top, or Waste top) whose ranks sum to **13** (`A+Q`, `2+J`, `3+10`, `4+9`, `5+8`, `6+7`) to discard both (`+20` points).
- **Kings (`13`):** Click or drag any uncovered King directly to the Discard pile (`+10` points).
- **Stock / Waste:** Click Stock to turn 1 card to the Waste. **2 redeals** (3 passes total through the Stock).

### Win & Loss Conditions
- **Victory:** All 28 cards in the Pyramid are cleared (`pyr_remaining() == 0`).
- **Loss / Deadlock:** No valid 13-pairs remain and redeals are exhausted.

---

## 3. Eatscript Implementation Mapping

Defined in [games/pyramid.eats](../../../games/pyramid.eats#L15-L188).
- **Zone Map:** `0` Stock (24), `1` Waste, `2` Discard/Foundation, `3..30` 28 Pyramid slots (blocking checked algebraically in `pyr_is_uncovered()`).
- **Callbacks:** `pyramid_eval`, `pyramid_deal`, `pyramid_pick`, `pyramid_drop`, `pyramid_can_target`, `pyramid_on_target`, `pyramid_click`, `pyramid_stock`, `pyr_status`.

---

## 4. Solver Considerations

- Strict Pyramid (clearing all 28 cards with 2 redeals) has a modest win rate (~3–10% depending on whether the Stock top is directly playable alongside the Waste `[WolterSolitaire]`, `[GoodsolPGS]`).
- **Blocking Deadlocks:** A deal is immediately unsolvable if a card sits directly above all remaining copies of its complement rank (e.g., an Ace covering the only reachable Queen).

---

## 5. References
- `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[KellerSolLab]`, `[WolterSolitaire]`, `[GoodsolPGS]`, `[PySolFC]`.

---
id: "tri_peaks"
name: "TriPeaks"
aka: ["Tri-Peaks", "Three Peaks", "Triple Peaks", "Tri Towers"]
family: "Golf"
ancestor: "golf"
decks: 1
info_type: "half_open"
mechanic: "sequence"
status: "documented"
eatscript: "../../../games/golf.eats"
video: null
---

# TriPeaks

> **One-line summary:** Robert Hogue's 1989 Golf evolution — three overlapping card pyramids, King↔Ace wrapping, and exhilarating combo streaks.

| Field | Value |
| :--- | :--- |
| **Game ID** | `tri_peaks` |
| **Family** | [Golf Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (18 face-down peak cards + 23 stock cards) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/golf.eats](../../../games/golf.eats#L106-L140) · [L826-L867](../../../games/golf.eats#L826-L867) |
| **Play Online** | [Play TriPeaks](https://solitaireengine.org/?game=tri_peaks) |

---

## 1. History & Lineage

- **Invention (1989):** Created by **Robert Hogue** in 1989 and included in the **Microsoft Entertainment Pack 3** (1991), where its fast pace, wrapping King↔Ace runs, and peak-clearing combo multipliers made it an instant desktop favorite `[GoodsolPGS]`, `[PySolFC]`.
- **Lineage:** Combines the ±1 sequential clearing of [Golf](golf.md) with the overlapping planar blocking geometry of [Pyramid](../pyramid/pyramid.md).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau (28 cards in 3 peaks):** 18 face-down cards in the top 3 rows of three joined pyramids, covered by a base row of 10 face-up cards.
- **Foundation:** 1 starter card dealt face-up from Stock.
- **Stock:** Remaining 23 cards face-down.

### Play Mechanics
- Play any **unblocked, face-up** peak card that is **±1 in rank** from the top Foundation card (regardless of suit).
- **Wrapping Enabled:** Kings and Aces wrap freely (`K ↔ A`), enabling huge unbroken streaks.
- Clearing both cards beneath a face-down card immediately reveals it.
- Click Stock to deal 1 fresh card onto the Foundation (resets current streak). **0 redeals.**

### Win & Loss Conditions
- **Victory:** All 28 cards across the three peaks are cleared.
- **Loss / Deadlock:** Stock is exhausted and no unblocked peak card can be played.

---

## 3. Eatscript Implementation Mapping

Defined in [games/golf.eats](../../../games/golf.eats#L106-L140) and [L826-L867](../../../games/golf.eats#L826-L867).
- **Zone Map:** `0` Stock (23), `1` Foundation (1 starter), `2..29` 28 single-card peak slots using `is_card_blocked(z, i)`.
- **Callbacks:** `tp_eval`, `tp_deal`, `tp_pick`, `tp_drop`, `tp_click`, `tp_stock`, `tp_status`.

---

## 4. Solver Considerations

- With King↔Ace wrapping and 23 stock cards, TriPeaks is far more forgiving than classic Golf — thoughtful solvability exceeds **~90%**, and skilled human play wins ~50–65% of deals `[WolterSolitaire]`, `[GoodsolPGS]`.
- Prefer moves that **uncover face-down peak cards** over moves that only clear already-exposed base-row cards.

---

## 5. References
- `[WolterSolitaire]`, `[GoodsolPGS]`, `[PySolFC]`, `[BVSSolitaire]`.

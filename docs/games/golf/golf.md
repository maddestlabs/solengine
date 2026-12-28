---
id: "golf"
name: "Golf"
aka: ["Classic Golf", "One-Foundation Golf"]
family: "Golf"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "sequence"
status: "documented"
eatscript: "../../../games/golf.eats"
video: null
---

# Golf

> **One-line summary:** The brisk, addictive sequential-clearing classic — 7 open columns of 5 cards cleared ±1 in rank onto a single Foundation, where Kings are dead ends.

| Field | Value |
| :--- | :--- |
| **Game ID** | `golf` |
| **Family** | [Golf Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (35 face-up tableau cards + 16 face-down stock cards) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/golf.eats](../../../games/golf.eats#L79-L105) · [L783-L824](../../../games/golf.eats#L783-L824) |
| **Play Online** | [Play Golf](https://solitaireengine.org/?game=golf) |

---

## 1. History & Lineage

- **Classic Print Appearance (1949):** Codified by Morehead & Mott-Smith `[MoreheadMottSmith1949]` and David Parlett `[Parlett1979]`. Traditionally played across **9 deals ("holes")** with the number of cards remaining on the tableau scored like golf strokes (par 36 for 9 holes; lower is better).
- **Lineage:** Direct ancestor of [TriPeaks](tri-peaks.md) (1989) and David Parlett's open-information masterpiece [Black Hole](black-hole.md) (1979).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau (7 columns):** 5 face-up cards per column (35 cards total); only the exposed bottom card of each column is playable.
- **Foundation (1 pile):** 1 starter card dealt face-up from Stock.
- **Stock:** Remaining 16 cards face-down.

### Play Mechanics
- **Building:** Play any exposed tableau card that is **one rank higher or one rank lower** than the top Foundation card, regardless of suit.
- **No Wrapping / Dead-End Kings:** **Nothing may be played onto a King** (`allow_on_king = False`, `wrap_king_ace = False`) — playing a King stops the current streak and forces a Stock draw `[MoreheadMottSmith1949]`, `[Parlett1979]`.
- **Stock:** Click Stock to deal 1 fresh card onto the Foundation (resets streak). **0 redeals.**

### Win & Loss Conditions
- **Victory:** All 35 tableau cards are cleared onto the Foundation.
- **Loss / Deadlock:** Stock is empty and no exposed tableau card is ±1 from the Foundation.

---

## 3. Eatscript Implementation Mapping

Defined in [games/golf.eats](../../../games/golf.eats#L79-L105) and [L783-L824](../../../games/golf.eats#L783-L824).
- **Zone Map:** `0` Stock (16), `1` Foundation (1 starter), `2..8` Tableau columns (`[5,5,5,5,5,5,5]`).
- **Callbacks:** `g_eval`, `g_deal`, `g_pick`, `g_drop`, `g_click`, `g_stock`, `g_status`.

---

## 4. Solver Considerations

- Under strict classic no-wrap / dead-end-King rules, Golf is surprisingly challenging: thoughtful solvability is roughly ~25–30%, while blind play clears all 35 cards roughly **~5–10%** of deals `[WolterSolitaire]`, `[BlakeGent2019]`.
- Prioritize clearing cards that uncover long alternating chains (`Q-J-Q-K`) and save Queens/Aces before playing dead-end Kings.

---

## 5. References
- `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[WolterSolitaire]`, `[BlakeGent2019]`, `[GoodsolPGS]`, `[PySolFC]`.

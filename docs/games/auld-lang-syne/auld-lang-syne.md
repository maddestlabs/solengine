---
id: "auld_lang_syne"
name: "Auld Lang Syne"
aka: ["Scots Wha Hae"]
family: "Auld Lang Syne"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Auld Lang Syne

> **One-line summary:** The infamous Victorian solitaire curiosity — 4 pre-placed Aces build up regardless of suit, no tableau building, and 4 cards dealt per turn — immortalized by Michael Keller's essay on rulebook transcription errors.

| Field | Value |
| :--- | :--- |
| **Game ID** | `auld_lang_syne` |
| **Family** | Auld Lang Syne (Sir Tommy) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (48-card Stock dealt 4 at a time) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats#L205-L251) |
| **Play Online** | [Play Auld Lang Syne](https://solitaireengine.org/?game=auld_lang_syne) |

---

## 1. History & Lineage

- **The Famous Rulebook Mistake:** In his landmark essay *"The Worst Solitaire Mistake? — Auld Lang Syne"* `[KellerWorstSolitaire]`, historian **Michael Keller** traced how *Auld Lang Syne* arose in 19th-century patience books (`[Dick1883]`, `[Jones1888]`) as a mis-transcribed variant of *Sir Tommy* / *Tam O'Shanter* — removing the player's choice of where to place drawn cards so that all 4 reserve piles are dealt mechanically from the Stock.
- **Why SolEngine Keeps It:** Alongside its skill-based sibling *Sir Tommy*, Auld Lang Syne is preserved as a piece of solitaire history — and SolEngine's **Guaranteed Solvable Mode (`Shift + N`)** makes even this ~0.02%-winnable curiosity actually beatable!

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Foundations (4 piles):** All **4 Aces** are pre-placed on the Foundations at the start of the deal. Build **up in rank (`A → K`) regardless of suit**.
- **Reserve Piles (4 piles):** Start empty. **No tableau building** is permitted; only the top card of each reserve pile may move onto a Foundation.
- **Stock (48 cards):** Click Stock to deal **1 face-up card onto each of the 4 reserve piles** (12 deals total, **0 redeals**).
- **Victory:** All 52 cards reach the 4 Foundations.

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats#L205-L251) with `prefer_curated_solvable: True`, `stock_deal_mode: "deal_to_all_columns"`, `stock_deal_count: 4`, `max_redeals: 0`.

---

## 4. Solver Considerations

- Under random deals, Auld Lang Syne is almost pure luck with a natural win rate of roughly **~0.02% (about 1 in 5,000 deals)** `[KellerWorstSolitaire]`, `[WolterSolitaire]`. SolEngine's curated solvable seeds (`demo_seed: 4753`) let players experience a winning deal on demand.

---

## 5. References
- `[Dick1883]`, `[Jones1888]`, `[KellerWorstSolitaire]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[WolterSolitaire]`.

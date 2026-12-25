---
id: "bristol"
name: "Bristol"
aka: []
family: "Fan"
ancestor: "la_belle_lucie"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/fan.eats"
video: null
---

# Bristol

> **One-line summary:** 1-deck Fan patience invented by Albert H. Morehead and Geoffrey Mott-Smith (1949) — 8 fans of 3 (Kings sink to bottom) + 3 Stock-fed reserve piles, building both fans and Foundations regardless of suit.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `bristol` |
| **Family** | [Fan](./README.md) |
| **Inventor(s)** | Albert H. Morehead & Geoffrey Mott-Smith (1949) |
| **Decks** | 1 (52 cards) |
| **Deal** | 8 fans of 3 (Kings moved to bottom of fan) + 3 reserve cards (25 in Stock) |
| **Build Rule** | Any suit down on fans; Foundations any suit up (Ace to King) |
| **Move Group** | Single card only |
| **Empty Spaces** | Empty fans are never filled; Reserves are refilled only by Stock deals |
| **Redeals** | 0 |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Bristol](https://solitaireengine.org/?game=bristol) |

## 1. Formal Rules

<GameLayoutDiagram />

Invented by **Albert H. Morehead** and **Geoffrey Mott-Smith** and introduced in *The Complete Book of Solitaire and Patience Games* (1949) `[MoreheadMottSmith1949]`, `[Parlett1979]`:

1. **Setup & Deal:**
   - Deal **24 cards face-up** into **8 horizontal fans** of 3 cards each (arranged in 2 rows of 4 fans below the 4 Foundations).
   - **Special King Rule:** Any **King** dealt into a fan anywhere other than its bottom position is immediately moved to the bottom of that fan.
   - Deal **3 cards face-up** in a row along the bottom next to the Stock to start the **3 Reserve (waste) piles**. The remaining **25 cards** form the Stock.
2. **Foundations (4 piles):**
   - Start empty. Aces are played to the Foundations as they become available.
   - Build **up regardless of suit** from Ace to King.
3. **Tableau Fans (8 fans):**
   - Only the top (rightmost) card of each fan is available for play.
   - Build **down regardless of suit**, moving **one card at a time**.
   - **Empty fans are never filled** — once cleared, a fan space stays empty for the rest of the deal.
4. **Stock & Reserve Piles (3 piles):**
   - The top card of each Reserve pile is available to play onto the Foundations or the 8 Tableau Fans.
   - **Cards cannot be built onto the Reserve piles** — only cards dealt from the Stock enter them.
   - Click the Stock to deal **3 cards at a time**, one face-up onto each of the 3 Reserve piles (including any empty Reserve slots; the final deal places the last remaining card). There is **no redeal**.

## 2. Rule Ambiguities & SolEngine Conventions

- **Initial Reserve Deal (25 vs. 28 in Stock):** Following Morehead & Mott-Smith `[MoreheadMottSmith1949]` and Wikipedia, SolEngine deals 3 initial face-up cards to the Reserve piles (leaving 25 in Stock). Some digital adaptations (such as Hardwood Solitaire III) leave the 3 Reserve slots empty at deal (28 in Stock) and omit the King-to-bottom rule; SolEngine implements the canonical Morehead & Mott-Smith ruleset with the authentic 4-Foundations / 2×4-Fans / Stock+3-Reserves table layout.

## 3. Solver Considerations

- **Seed Status:** Verified via `solcli` (updated after fixing the Reserve-drop bug and adding the King-to-bottom deal rule).

## 4. References

- `[MoreheadMottSmith1949]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- Wikipedia: [Bristol (card game)](https://en.wikipedia.org/wiki/Bristol_(card_game))

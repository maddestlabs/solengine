---
id: "belvedere"
name: "Belvedere"
aka: []
family: "Fan"
ancestor: "bristol"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/fan.eats"
video: null
---

# Belvedere

> **One-line summary:** Direct *Bristol* variant with one Ace pre-placed on the Foundations — 8 fans of 3 (Kings sink to bottom) + 3 Stock-fed reserve piles, building both fans and Foundations regardless of suit.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `belvedere` |
| **Family** | [Fan](./README.md) |
| **Parent Game** | [Bristol](./bristol.md) |
| **Decks** | 1 (52 cards) |
| **Deal** | 1 pre-placed Ace + 8 fans of 3 (Kings moved to bottom of fan) + 3 reserve cards (24 in Stock) |
| **Build Rule** | Any suit down on fans; Foundations any suit up (Ace to King) |
| **Move Group** | Single card only |
| **Empty Spaces** | Empty fans are never filled; Reserves are refilled only by Stock deals |
| **Redeals** | 0 |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Belvedere](https://solitaireengine.org/?game=belvedere) |

## 1. Formal Rules

<GameLayoutDiagram />

Belvedere plays identically to [Bristol](./bristol.md) (invented by Albert H. Morehead & Geoffrey Mott-Smith, 1949), except that **one Ace is separated from the deck at the start and pre-placed on a Foundation** `[Parlett1979]`, `[BVSSolitaire]`:

1. **Setup & Deal:**
   - Pre-place **1 Ace** face-up on the first Foundation.
   - Deal **24 cards face-up** into **8 horizontal fans** of 3 cards each (arranged in 2 rows of 4 fans below the 4 Foundations).
   - **Special King Rule:** Any **King** dealt into a fan anywhere other than its bottom position is immediately moved to the bottom of that fan.
   - Deal **3 cards face-up** along the bottom next to the Stock to start the **3 Reserve piles**. The remaining **24 cards** form the Stock (8 clean deals of 3).
2. **Foundations (4 piles):**
   - Build **up regardless of suit** from Ace to King.
3. **Tableau Fans (8 fans):**
   - Only the top (rightmost) card of each fan is available for play.
   - Build **down regardless of suit**, moving **one card at a time**.
   - **Empty fans are never filled.**
4. **Stock & Reserve Piles (3 piles):**
   - The top card of each Reserve pile is playable onto Foundations or Fans.
   - **Cards cannot be built onto the Reserve piles**; click the Stock to deal **3 cards at a time** (1 onto each Reserve pile). No redeal.

## 2. Solver Considerations

- **Seed Status:** Verified via `solcli` under the corrected suitless-foundation and King-to-bottom rules.

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

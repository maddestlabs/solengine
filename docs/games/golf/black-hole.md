---
id: "black_hole"
name: "Black Hole"
aka: ["Parlett's Black Hole"]
family: "Golf"
ancestor: "golf"
decks: 1
info_type: "open"
mechanic: "sequence"
status: "documented"
eatscript: "../../../games/golf.eats"
video: null
---

# Black Hole

> **One-line summary:** David Parlett's pure-skill open Golf puzzle — the Ace of Spades sits at the center of 17 three-card fans, and every single card must be sucked into the Black Hole in one unbroken ±1 chain.

| Field | Value |
| :--- | :--- |
| **Game ID** | `black_hole` |
| **Family** | [Golf Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information — all 52 cards visible at deal) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/golf.eats](../../../games/golf.eats#L915-L955) |
| **Play Online** | [Play Black Hole](https://solitaireengine.org/?game=black_hole) |

---

## 1. History & Lineage

- **Invention (1979):** Created by **David Parlett** and published in *The Penguin Book of Patience* `[Parlett1979]`, `[ParlettSite]`.
- **Mathematical Fame:** Because Black Hole has **zero hidden cards** and **zero stock**, every deal is a pure combinatorial puzzle (proved NP-complete in the generalized case, and heavily studied by automated planning & SAT solvers `[BlakeGent2019]`).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, dealt completely face-up.
- **Center Foundation ("Black Hole"):** Starts with the **Ace of Spades (`A♠`)**.
- **Tableau (17 fans):** Remaining 51 cards dealt into **17 piles of 3 face-up cards** arranged radially around the center.

### Play Mechanics
- Move the top card of any of the 17 fans onto the center Foundation if it is **±1 in rank** (regardless of suit), **wrapping King ↔ Ace**.
- There is **no Stock** and **no empty-pile building** — you must chain all 51 cards into the Black Hole without breaking sequence.

### Win & Loss Conditions
- **Victory:** All 52 cards reside in the center Black Hole.
- **Loss / Deadlock:** No exposed fan top card is ±1 from the Foundation.

---

## 3. Eatscript Implementation Mapping

Defined in [games/golf.eats](../../../games/golf.eats#L915-L955) using the `radial_clock` layout with `tableaus: 17`, `tableau_deal_counts: [3×17]`, `foundations: 1`, `stock_deal_mode: "none"`.

---

## 4. Solver Considerations

- **Solvability:** Remarkably high for such a tight puzzle — exact solver studies show **~86.9%** of random Black Hole deals are solvable `[BlakeGent2019]`, `[WolterSolitaire]`.
- **Key Strategy:** Avoid emptying a rank prematurely (if all four 7s are already in the Black Hole, you can never cross between 6 and 8 again!). Always track bottlenecks and keep tall 3-card fans balanced.

---

## 5. References
- `[Parlett1979]`, `[ParlettSite]`, `[BlakeGent2019]`, `[WolterSolitaire]`, `[GoodsolPGS]`, `[PySolFC]`.

---
id: "big_ben"
name: "Big Ben"
aka: ["L'Horloge", "Father Time"]
family: "Clock"
ancestor: "grandfathers_clock"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/clock.eats"
video: null
---

# Big Ben

> **One-line summary:** Double-deck clock patience with 12 inner foundations built up by suit and 12 outer 3-card fans built down by suit.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `big_ben` |
| **Family** | [Clock](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Eatscript Source** | [games/clock.eats](../../../games/clock.eats) |
| **Play Online** | [Play Big Ben](https://solitaireengine.org/?game=big_ben) |

## 1. Formal Rules

<GameLayoutDiagram />
Also called *L'Horloge* and *Father Time*, **Big Ben** is the two-deck expansion of [Grandfather's Clock](./grandfathers-clock.md) `[BVSSolitaire]`, `[SolitaireForever2]`, `[PySolFC]`. Twelve starter cards seed the inner clock (`1: 6♠, 2: 7♥, 3: 8♣, 4: 9♦, 5: 10♠, 6: J♥, 7: Q♣, 8: K♦, 9: 2♠, 10: 3♥, 11: 4♣, 12: 5♦`), 36 cards form 12 outer fans of 3, and 56 cards remain in Stock.

- **Inner Clock Foundations (`0..11`):** Build **up by suit** (wrapping K → A) until each shows its hour rank (`A=1..Q=12`).
- **Outer Tableau Fans (`12..23`):** Build **down by suit** (wrapping K on A), single cards only. Empty fans cannot be filled manually.
- **Stock & Waste (`25`, `24`):** Clicking Stock tops up any outer fan holding fewer than 3 cards back to 3; if all 12 fans already have 3+ cards, turns 1 card to Waste (0 redeals).

## 2. Solver Considerations

- **Seed Status:** `verified` (seed `41` verified via `solcli`).

## 3. References

- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

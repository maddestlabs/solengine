---
id: "legion"
name: "Legion"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Legion

> **One-line summary:** Symmetric 8-column Klondike variant dealing 1-3-5-7-7-5-3-1 cards with alternating face-up and face-down layers, Draw 1, and no redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `legion` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Legion](https://solitaireengine.org/?game=legion) |

---

## 1. History & Lineage

*Legion* reshapes *Klondike* into a symmetric 8-column chevron (`1-3-5-7-7-5-3-1`) where every other card is dealt face-up, pairing partial lookahead with an unforgiving single-pass Stock `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck.
- **Tableau (`6..13`):** 8 columns dealt `[1, 3, 5, 7, 7, 5, 3, 1]` (32 cards), alternating face-up (even indices `0, 2, 4, 6`) and face-down (odd indices `1, 3, 5`) so every top card starts face-up.
- **Foundations (`2..5`):** 4 empty piles; build up in suit from Ace to King.
- **Stock (`0`) & Waste (`1`):** Remaining 20 cards in Stock; Draw 1 to Waste, 0 redeals.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered face-up alternating-color sequences move together; **Kings only** fill empty columns. Exposing a face-down card flips it face-up.

---

## 3. Eatscript Implementation Mapping

Defined in [games/klondike.eats](../../../games/klondike.eats): `leg_deal`, `leg_eval`, `leg_pick`, `leg_drop`, `leg_stock`, `leg_te`, `klondike_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 21` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

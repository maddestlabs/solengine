---
id: "scotch_patience"
name: "Scotch Patience"
aka: ["Scotch"]
family: "Fan"
ancestor: "la_belle_lucie"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
video: null
---

# Scotch Patience

> **One-line summary:** Open one-deck fan patience — 18 fans built down regardless of suit (no empty fills), while 4 foundations build up in alternating colors.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `scotch_patience` |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Scotch Patience](https://solitaireengine.org/?game=scotch_patience) |

---

## 1. History & Lineage

*Scotch Patience* (often shortened to *Scotch*) inverts the usual foundation/tableau contrast of the *Fan* family: tableau fans build down **regardless of suit**, while the four foundations build upward in **alternating colors** `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (52 cards).
- **Foundations (`2..5`):** 4 empty piles (build up in **alternating colors**, A → K).
- **Fans (`6..23`):** 18 fans dealt face-up (sixteen fans of 3 cards and two fans of 2 cards = 52 cards).

### Play Mechanics
- **Foundations:** Build up in **alternating colors** from Ace to King.
- **Tableau Build:** Build down **regardless of suit** (by rank only).
- **Group Move:** **Single card** only.
- **Empty Fans:** **Cannot be filled**.
- **Redeals:** None (`0`).

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/fan.eats](../../../games/fan.eats):
- `eval_heuristic`: `sp_eval`
- `can_pick`: `sp_pick`
- `can_drop`: `sp_drop`
- `get_status`: `sp_status`

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information; all 52 cards visible at deal).
- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

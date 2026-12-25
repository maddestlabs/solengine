---
id: "intelligence"
name: "Intelligence"
aka: []
family: "Fan"
ancestor: "la_belle_lucie"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
video: null
---

# Intelligence

> **One-line summary:** Classic two-deck fan patience — 18 fans of 3 built up or down in suit, auto-refilling empty fans with 3 cards from a 50-card stock, plus 2 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `intelligence` |
| **Family** | [Fan](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Intelligence](https://solitaireengine.org/?game=intelligence) |

---

## 1. History & Lineage

*Intelligence* is a classic two-deck fan patience in the *La Belle Lucie* lineage featuring bidirectional same-suit fan building, automatic three-card stock refills into emptied fans, and two full redeals `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 50 cards face-down.
- **Foundations (`2..9`):** 8 empty piles (build up in suit, A → K).
- **Fans (`10..27`):** 18 fans × 3 cards each (54 cards total, all face-up).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Build **up or down in the same suit**.
- **Group Move:** **Single card** only.
- **Empty Fans:** Immediately **auto-refill with 3 cards** from Stock (`0`) whenever Stock has cards remaining.
- **Redeals:** Up to **2 redeals** (3 total deals), gathering remaining fan cards into Stock and redealing in 3-card fans.

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/fan.eats](../../../games/fan.eats):
- `eval_heuristic`: `int_eval`
- `on_deal`: `int_deal`
- `can_pick`: `int_pick`
- `can_drop`: `int_drop`
- `on_stock_click`: `int_stock`
- `on_turn_end`: `int_te`
- `get_status`: `hw_status`

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 35` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

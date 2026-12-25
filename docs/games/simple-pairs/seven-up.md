---
id: "seven_up"
name: "Seven Up"
aka: []
family: "Simple Pairs"
ancestor: "decade"
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/simple_pairs.eats"
video: null
---

# Seven Up

> **One-line summary:** Line-clearing cousin of Decade — deal cards into a row and remove single 7s or 2-to-4-card adjacent spans whose ranks sum to a multiple of 7.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `seven_up` |
| **Family** | [Simple Pairs](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; pure-clearing `supports_solver: false`)* |
| **Eatscript Source** | [games/simple_pairs.eats](../../../games/simple_pairs.eats) |
| **Play Online** | [Play Seven Up](https://solitaireengine.org/?game=seven_up) |

---

## 1. History & Lineage

*Seven Up* is a classic one-deck mathematical row-clearing game closely related to [Decade](./decade.md) (*Ten-Twenty-Thirty*), taking advantage of the fact that a full 52-card deck's ranks (A=1..K=13) total 364 = 52 × 7 `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (A=1, 2–10=face value, J=11, Q=12, K=13).
- **Card Line (`1..52`):** Starts with 3 face-up cards; remaining 49 sit in Stock (`53`).
- **Discard (`0`):** Collects cleared cards.

### Play Mechanics
- **Single 7s:** Click any exposed `7` to discard it immediately.
- **Adjacent Spans (2–4 cards):** Click the first and last card of (or drag across) any contiguous sequence of 2 to 4 cards whose ranks sum to a **multiple of 7** (`7, 14, 21, 28, 35, 42, 49`) to discard them and compact the row.
- **Stock:** Click Stock to deal 1 face-up card to the end of the line (0 redeals).
- **Victory:** All 52 cards are discarded.

---

## 3. Eatscript Implementation Mapping

Defined in [games/simple_pairs.eats](../../../games/simple_pairs.eats): `dec_eval`, `dec_on_deal`, `dec_pick`, `pair_no_drop`, `s7u_can_target`, `s7u_on_target`, `s7u_on_click`, `dec_on_stock`, `pair_status_0`.

---

## 4. Solver Considerations

- **Seed Status:** `not_applicable` (`supports_solver: false` — contiguous multi-card span selection via `on_card_click` / `can_target`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "push_pin"
name: "Push Pin"
aka: []
family: "Accordion"
ancestor: "betrothal"
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/accordion.eats"
video: null
---

# Push Pin

> **One-line summary:** Unanchored sibling of Betrothal (Royal Marriage) — deal cards into a collapsing ribbon and discard 1 or 2 cards sandwiched between matching suit or rank until at most 2 cards remain.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `push_pin` |
| **Family** | [Accordion](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/accordion.eats](../../../games/accordion.eats) |
| **Play Online** | [Play Push Pin](https://solitaireengine.org/?game=push_pin) |

---

## 1. History & Lineage

*Push Pin* is the unanchored counterpart to [Betrothal](./betrothal.md) (*Royal Marriage*), omitting the pre-placed Queen and King of Hearts so any two cards may remain at the end of the ribbon `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck.
- **Ribbon (`1..52`):** Starts with 1 card dealt face-up; remaining 51 cards sit in Stock (`53`).
- **Discard (`0`):** Collects removed cards.

### Play Mechanics
- **Sandwich Discard:** Click any 1 or 2 cards sandwiched between two cards of the **same suit or same rank** (or drag the right match onto the left match) to discard the intervening card(s) and collapse the ribbon left.
- **Stock:** Click Stock to deal 1 face-up card onto the right end of the ribbon (0 redeals).
- **Victory:** Stock is empty and at most 2 cards remain in the ribbon.

### Rule Ambiguities & SolEngine Conventions
- **Deck Count:** `[PySolFC]` implements *Push Pin* with 1 deck (matching *Royal Marriage*); `[SolSuite]` includes a 2-deck variant. SolEngine follows the classic 1-deck ruleset.

---

## 3. Eatscript Implementation Mapping

Defined in [games/accordion.eats](../../../games/accordion.eats): `pp_deal`, `bet_eval`, `bet_layout`, `bet_pick`, `pp_can_drop`, `pp_on_drop`, `pp_click`, `bet_stock`, `pp_status` (`ribbon_rule: "sandwich_1_2"`).

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

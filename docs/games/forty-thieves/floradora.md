---
id: "floradora"
name: "Floradora"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Floradora

> **One-line summary:** Two-deck split-foundation patience — 8 Foundations build up in suit (A–Q), a dedicated 9th Foundation collects all 8 Kings, and 6 open columns of 6 build down regardless of suit.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `floradora` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `21`)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Floradora](https://solitaireengine.org/?game=floradora) |

---

## 1. History & Lineage

*Floradora* separates all eight Kings onto a dedicated ninth foundation while building the eight main foundations up in suit from Ace to Queen `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..10`):** 8 suit foundations (`2..9`, Ace → Queen) plus 1 Kings Foundation (`10`, collects all 8 Kings in any suit order).
- **Tableau (`11..16`):** 6 open columns × 6 cards (36 cards); build down regardless of suit (single cards); any card fills empty spaces.
- **Stock (`0`) & Waste (`1`):** 68 cards; Draw 1 to Waste, 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `fld_deal`, `fld_eval`, `fld_pick`, `fld_drop`, `ft_on_stock`, `fld_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 21`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

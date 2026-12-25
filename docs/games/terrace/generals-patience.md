---
id: "generals_patience"
name: "General's Patience"
aka: []
family: "Terrace"
ancestor: "terrace"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/terrace.eats"
video: null
---

# General's Patience

> **One-line summary:** Suit-foundation sibling of Terrace (Queen of Italy) — wrapping suit-up foundations from a starter card, 9 alternating-color wrapping tableau columns, and an 11-card Foundation-only Reserve.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `generals_patience` |
| **Family** | Terrace |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/terrace.eats](../../../games/terrace.eats) |
| **Play Online** | [Play General's Patience](https://solitaireengine.org/?game=generals_patience) |

---

## 1. History & Lineage

*General's Patience* is a classic two-deck *Terrace* / *Queen of Italy* variant that swaps Terrace's alternating-color foundations for **same-suit** wrapping foundations `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** 1 starter card dealt to Foundation 1 (`2`) sets `BASE_RANK`; all 8 Foundations build **up in suit wrapping K → A**.
- **Tableau (`10..18`):** 9 columns × 1 face-up card each; build down in alternating colors wrapping A → K (single cards; any card fills empty columns).
- **Terrace Reserve (`19`):** 11 face-up cards; top card plays **only to Foundations**.
- **Stock (`0`) & Waste (`1`):** Remaining 83 cards in Stock; Draw 1 to Waste, 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/terrace.eats](../../../games/terrace.eats): `gp_deal`, `gp_eval`, `gp_pick`, `gp_drop`, `t2_stock`, `gp_te`, `t2_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 63` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

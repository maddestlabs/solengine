---
id: "step_up"
name: "Step-Up"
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

# Step-Up

> **One-line summary:** Three-tier two-deck patience — 8 Upper-Step alternating-color wrapping foundations, 13 Middle-Step Reserves, and 9 Lower-Step columns building down in alternating colors.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `step_up` |
| **Family** | Terrace |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `17`)* |
| **Eatscript Source** | [games/terrace.eats](../../../games/terrace.eats) |
| **Play Online** | [Play Step-Up](https://solitaireengine.org/?game=step_up) |

---

## 1. History & Lineage

*Step-Up* arranges its cards into three ascending tiers — a 9-column Lower Step, a 13-slot Middle Step, and 8 Upper-Step foundations — where cards step upward tier by tier `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Upper Step (`2..9`):** 1 starter card sets `BASE_RANK`; build **UP in alternating colors wrapping K → A**.
- **Middle Step (`10..22`):** 13 single-card reserves (no building; play to Upper Step only; empty slots accept cards stepped up from Lower Step).
- **Lower Step (`23..31`):** 9 open columns building **DOWN in alternating colors wrapping A → K** (single cards; any card fills empty columns; may play directly to Upper Step whenever a Middle-Step slot is open).
- **Stock (`0`) & Waste (`1`):** Remaining 81 cards in Stock; Draw 1 to Waste, 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/terrace.eats](../../../games/terrace.eats): `sup_deal`, `sup_has_empty_mid`, `sup_eval`, `sup_pick`, `sup_drop`, `t2_stock`, `t2_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 17`, replay-verified by `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

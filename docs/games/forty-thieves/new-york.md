---
id: "new_york"
name: "New York"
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

# New York

> **One-line summary:** Two-deck patience with 3 choosable Waste piles — dynamic wrapping suit-up foundations, 8 alternating-color wrapping tableau columns, Draw 1 / 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `new_york` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play New York](https://solitaireengine.org/?game=new_york) |

---

## 1. History & Lineage

*New York* gives players three choosable waste piles to manage a 95-card single-pass stock alongside eight alternating-color wrapping tableau columns and a Canfield-style dynamic foundation base rank `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`) & Draw (`1`):** 95 cards in Stock; turn 1 card to Draw slot, then play or park on any of the 3 Waste piles (0 redeals).
- **Foundations (`2..9`):** 1 starter card dealt to Foundation `2` sets `BASE_RANK`; build up in suit wrapping K → A.
- **Tableau (`10..17`):** 8 columns × 1 card each, face-up; build down in alternating colors wrapping A → K (single cards; empty spaces filled from Draw/Waste only).
- **3 Waste Piles (`18..20`):** Start empty; top card of each is playable.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `ny_deal`, `ny_eval`, `ny_pick`, `ny_drop`, `ny_stock`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

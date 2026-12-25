---
id: "canister"
name: "Canister"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Canister

> **One-line summary:** Open single-deck patience — all 52 cards dealt face-up across 8 columns (7,7,7,7,6,6,6,6), any-suit ordered runs, any card on spaces, no stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `canister` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Canister](https://solitaireengine.org/?game=canister) |

---

## 1. History & Lineage

*Canister* is a stockless, perfect-information single-deck patience where all 52 cards are dealt face-up into eight columns and built down regardless of suit with movable descending runs `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (52 cards).
- **Foundations (`2..5`):** 4 empty piles (suit-up A → K).
- **Tableau (`6..13`):** 8 columns dealt `[7, 7, 7, 7, 6, 6, 6, 6]` (52 cards, **all face-up**).

### Play Mechanics
- **Tableau Build:** Down **regardless of suit**; **ordered descending runs** move together; **any card** fills empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/klondike.eats](../../../games/klondike.eats): `can_eval`, `can_pick`, `can_drop`, `som_stock`, `klondike_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 21` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

---
id: "buffalo_bill"
name: "Buffalo Bill"
aka: []
family: "Fan"
ancestor: "la_belle_lucie"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
video: null
---

# Buffalo Bill

> **One-line summary:** David Parlett's open two-deck patience — 26 fans of 4, 8 empty reserve cells, 4 foundations up (A→K) and 4 down (K→A) in suit, no fan building.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `buffalo_bill` |
| **Family** | [Fan](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Buffalo Bill](https://solitaireengine.org/?game=buffalo_bill) |

---

## 1. History & Lineage

*Buffalo Bill* was invented by card-game historian **David Parlett** as an open, strategic, no-redeal adaptation of *Little Billee*, replacing redeals with eight single-card reserve cells `[ParlettSite]`, `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Reserve Cells (`0..7`):** 8 empty free cells (each holds at most 1 card).
- **Foundations (`8..15`):** 8 empty piles — `8..11` build **up** in suit (A → K), `12..15` build **down** in suit (K → A), one of each suit per direction.
- **Fans (`16..41`):** 26 fans × 4 cards each (all 104 cards dealt face-up).

### Play Mechanics
- **Foundations:** 4 suit-up (A → K) and 4 suit-down (K → A).
- **Tableau Build:** **None** — cards may not be built onto fans, and empty fans cannot be filled.
- **Reserve Cells:** Top card of any fan may be parked in an empty reserve cell; cards in reserve cells may play to foundations.
- **Redeals:** None (`0`).

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/fan.eats](../../../games/fan.eats):
- `eval_heuristic`: `bb_eval`
- `can_pick`: `bb_pick`
- `can_drop`: `bb_drop`
- `get_status`: `bb_status`

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information; all 104 cards visible at deal).
- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[ParlettSite]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

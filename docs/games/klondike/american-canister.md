---
id: "american_canister"
name: "American Canister"
aka: []
family: "Klondike"
ancestor: "canister"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# American Canister

> **One-line summary:** Open 8-column Canister variant building down in alternating colors — ordered runs move together, and any card or sequence fills empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `american_canister` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `2`)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play American Canister](https://solitaireengine.org/?game=american_canister) |

---

## 1. History & Lineage

*American Canister* tightens [Canister](./canister.md) from any-suit to alternating-color building while preserving sequence moves and unrestricted empty spaces `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** 4 piles building up in suit A → K.
- **Tableau (`6..13`):** 8 open columns (`[7, 7, 7, 7, 6, 6, 6, 6]`); build down in alternating colors; ordered runs move together; any card fills empty spaces.

---

## 3. Eatscript Implementation Mapping

Defined in [games/klondike.eats](../../../games/klondike.eats): `can8_eval`, `amcan_pick`, `amcan_drop`, `klondike_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

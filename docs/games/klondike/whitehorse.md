---
id: "whitehorse"
name: "Whitehorse"
aka: []
family: "Klondike"
ancestor: "klondike_draw_3"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Whitehorse

> **One-line summary:** Klondike variant dealing 7 single face-up cards with auto-refilling spaces from Waste/Stock (Kings only once both empty), Draw 3, and unlimited redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `whitehorse` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Whitehorse](https://solitaireengine.org/?game=whitehorse) |

---

## 1. History & Lineage

*Whitehorse* trims [Klondike](./klondike.md)'s initial tableau to seven single face-up cards and automatically refills vacant columns from the Waste or Stock `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** 4 piles building up in suit A → K.
- **Tableau (`6..12`):** 7 single face-up cards; build down alternating colors; ordered runs move together; empty spaces auto-refill from Waste (or Stock if Waste is empty), and once both are empty only Kings may fill spaces.
- **Stock (`0`) & Waste (`1`):** 45 cards in Stock; Draw 3 to Waste, unlimited redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/klondike.eats](../../../games/klondike.eats): `wh_te`, `srtg_pick`, `klondike_eval`, `klondike_can_drop`, `k3_stock`, `klondike_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

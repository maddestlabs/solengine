---
id: "scorpion_tail"
name: "Scorpion Tail"
aka: []
family: "Scorpion"
ancestor: "scorpion"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/scorpion.eats"
video: null
---

# Scorpion Tail

> **One-line summary:** Scorpion variant building down in alternating colors instead of same suit — assemble four 13-card alternating-color King-to-Ace runs.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `scorpion_tail` |
| **Family** | [Scorpion](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `5`)* |
| **Eatscript Source** | [games/scorpion.eats](../../../games/scorpion.eats) |
| **Play Online** | [Play Scorpion Tail](https://solitaireengine.org/?game=scorpion_tail) |

---

## 1. History & Lineage

*Scorpion Tail* adapts [Scorpion](./scorpion.md) from same-suit to alternating-color building and completed-run clearing `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Stock (`0`):** 3 reserve cards dealt onto the first 3 tableau columns on click.
- **Foundations (`2..5`):** Completed 13-card alternating-color K → A runs sweep here automatically.
- **Tableau (`6..12`):** Standard Scorpion 7×7 deal (first 4 cols have 3 face-down); build down in alternating colors; any face-up stack moves; Kings only fill empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/scorpion.eats](../../../games/scorpion.eats): `sct_eval`, `scorp_on_deal`, `scorp_can_pick`, `sct_drop`, `scorp_on_stock`, `sct_te`, `scorp_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 5`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

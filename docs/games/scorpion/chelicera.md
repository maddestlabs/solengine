---
id: "chelicera"
name: "Chelicera"
aka: []
family: "Scorpion"
ancestor: "scorpion"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/scorpion.eats"
video: null
---

# Chelicera

> **One-line summary:** Erik den Hollander's open Scorpion variant — all 49 tableau cards face-up, and the first empty column automatically receives all 3 Stock cards.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `chelicera` |
| **Family** | [Scorpion](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/scorpion.eats](../../../games/scorpion.eats) |
| **Play Online** | [Play Chelicera](https://solitaireengine.org/?game=chelicera) |

---

## 1. History & Lineage

Invented by Erik den Hollander, *Chelicera* opens all 49 tableau cards of [Scorpion](./scorpion.md) and automatically deals the 3-card Stock into the first vacant tableau column `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Stock (`0`):** 3 reserve cards automatically dealt face-up into the first empty tableau column.
- **Foundations (`2..5`):** Completed 13-card same-suit K → A runs sweep here automatically.
- **Tableau (`6..12`):** 7×7 open face-up columns; build down in the same suit; any face-up stack moves; once the Stock has been dealt, only Kings fill empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/scorpion.eats](../../../games/scorpion.eats): `chel_te`, `scorp_eval`, `scorp_can_pick`, `scorpion_drop`, `scorp_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).

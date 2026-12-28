---
id: "nationale"
name: "Nationale"
aka: []
family: "Fan"
ancestor: "capricieuse"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
video: null
---

# Nationale

> **One-line summary:** Open French two-deck patience — 4 Aces UP and 4 Kings DOWN in suit, 12 open piles of 8 built up or down in suit, any card on spaces, no stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `nationale` |
| **Family** | [Fan](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Nationale](https://solitaireengine.org/?game=nationale) |

---

## 1. History & Lineage

*Nationale* is a stockless, perfect-information French cousin of *Capricieuse*: all 96 remaining cards are dealt face-up into twelve piles of eight around pre-placed Ace and King foundations `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** `2..5` start with 4 Aces (build **up** in suit to King); `6..9` start with 4 Kings (build **down** in suit to Ace).
- **Tableau (`10..21`):** 12 piles × 8 cards each, all face-up (96 cards).

### Play Mechanics
- **Tableau Build:** **Up or down in the same suit**, **single card** only; **any card** fills empty piles.

---

## 3. Eatscript Implementation Mapping

Defined in [games/fan.eats](../../../games/fan.eats): `nat_deal`, `nat_eval`, `nat_pick`, `nat_drop`, `hw_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).

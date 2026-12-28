---
id: "adela"
name: "Adela"
aka: ["Adela Patience"]
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Adela

> **One-line summary:** Distinctive two-deck patience (Adela Patience) with 8 Jack-down suit foundations unlocking 8 paired Queen–King foundations, 9 up-by-suit auto-refilled columns, and 9-card row deals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `adela` |
| **Also Known As** | Adela Patience |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Adela](https://solitaireengine.org/?game=adela) |

---

## 1. History & Lineage

*Adela* (also titled *Adela Patience*) splits its foundations into Jack-to-Ace descending suit stacks paired with dedicated Queen–King suit slots that unlock once their matching Jack reaches the foundation `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Jack-Down Foundations (`2..9`):** 8 empty piles; start with Jacks and build **down in suit** to Ace (11 cards each).
- **Queen–King Pairs (`10..17`):** 8 slots paired with Foundations `2..9`; once Foundation `f` has its Jack, its paired slot accepts the Queen and then the King of that same suit.
- **Tableau (`18..26`):** 9 columns × 1 open card each; build **up in suit** (single cards only); empty columns auto-refill from Stock (`0`).
- **Stock (`0`):** Remaining 95 cards; deals 1 face-up card onto each of the 9 tableau columns (0 redeals).

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `adl_eval`, `adl_pick`, `adl_drop`, `adl_stock`, `adl_te`, `adl_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 41` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).

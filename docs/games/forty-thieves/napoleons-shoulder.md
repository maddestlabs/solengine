---
id: "napoleons_shoulder"
name: "Napoleon's Shoulder"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
---

# Napoleon's Shoulder

> **One-line summary:** Two-deck Forty Thieves variant with 12 open 4-card columns, any-suit downward single-card building, and empty columns filled strictly from the Waste.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `napoleons_shoulder` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Napoleon's Shoulder](https://solitaireengine.org/?game=napoleons_shoulder) |

---

## 1. History & Lineage

- **Lineage:** Twelve-column any-suit variant of [Forty Thieves](./forty-thieves.md) and [Napoleon's Square](./napoleons-square.md) with Waste-only space filling, documented in `[PySolFC]` and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 12 open columns of 4 cards each (48 cards face-up).
- **Stock:** Remaining 56 cards face-down.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down **regardless of suit**; move **one card at a time**.
- **Empty Columns:** Empty columns may be filled **only from the Waste pile** (never from another tableau column).
- **Stock & Waste:** Draw 1 card at a time to Waste; no redeals.
- **Foundations:** Build up in suit from Ace to King across 8 piles.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 56 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable; sole source for empty columns |
| `2..9` | Foundations | 8 piles, build up in suit A→K |
| `10..21` | Tableau | 12 open columns × 4 cards |

### Callbacks & Shared Helpers
- `napoleons_shoulder` definition with Waste-only empty-column drop guard in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (48 open tableau cards + 56 hidden Stock cards).
- **Search Profile:** Any-suit single-card building keeps mobility high, while the Waste-only space restriction means spaces act as Waste offload slots rather than tableau sorting buffers.

---

## 5. References

- `[PySolFC]` — *Napoleon's Shoulder* rules (`pysolfc.sourceforge.io/doc/rules/napoleonsshoulder.html`).
- `[WolterSolitaire]` — Politaire *Napoleon's Shoulder* listing (`politaire.com/help/napoleonsshoulder`).

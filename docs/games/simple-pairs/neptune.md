---
id: "neptune"
name: "Neptune"
aka: []
family: "Simple Pairs"
ancestor: "simple_pairs"
decks: 1
info_type: "half_open"
mechanic: "pairing"
status: "implemented"
eatscript: "../../../games/simple_pairs.eats"
---

# Neptune

> **One-line summary:** Consecutive-rank pairing patience across 8 auto-refilling slots: remove 24 adjacent-rank pairs (A–2 through Q–K, no K–A wrap) down to the mathematically irreducible 4 cards.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `neptune` |
| **Family** | [Simple Pairs](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/simple_pairs.eats](../../../games/simple_pairs.eats) |
| **Play Online** | [Play Neptune](https://solitaireengine.org/?game=neptune) |

---

## 1. History & Lineage

- **Lineage:** Consecutive-rank pairing patience documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`. Because a 52-card deck has 28 odd-ranked cards (`A, 3, 5, 7, 9, J, K`) and 24 even-ranked cards (`2, 4, 6, 8, 10, Q`), every non-wrapping consecutive pair removes one odd and one even card, leaving an irreducible remainder of 4 cards.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Tableau:** 8 single-card open slots.
- **Stock:** Remaining 44 cards face-down.
- **Discard:** 1 pile for removed pairs.

### Play Mechanics
- **Consecutive Pairing:** Remove any two visible cards of **adjacent rank** (`A–2`, `2–3`, …, `Q–K`) regardless of suit. **No K–A wrap.**
- **Auto-Refill:** Emptied tableau slots automatically refill from the Stock.

### Win & Loss Conditions
- **Victory:** 24 consecutive pairs (48 cards) removed, leaving only the mathematically irreducible 4 cards.
- **Loss / Deadlock:** No consecutive-rank pairs remain across the 8 slots while fewer than 48 cards have been cleared.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Discard | Cleared consecutive pairs (win at 48 cards) |
| `1..8` | Tableau | 8 single-card auto-refilling slots |
| `9` | Stock | 44 cards; auto-refills emptied slots |

### Callbacks & Shared Helpers
- `nep_eval`, `nep_pick`, `nep_can_target`, `nep_on_target`, `nep_te`, `nep_stock`, and `nep_status` in [games/simple_pairs.eats](../../../games/simple_pairs.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (8 visible slots + 44 Stock cards).
- **Search Profile:** Compact 24-move depth; choosing pairs that preserve even-ranked bridge cards avoids early deadlocks.

---

## 5. References

- `[PySolFC]` — *Neptune* rules (`pysolfc.sourceforge.io/doc/rules/neptune.html`).
- `[WolterSolitaire]` — Politaire *Neptune* listing (`politaire.com/help/neptune`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

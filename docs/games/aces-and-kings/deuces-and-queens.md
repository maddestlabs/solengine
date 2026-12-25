---
id: "deuces_and_queens"
name: "Deuces and Queens"
aka: []
family: "Aces and Kings"
ancestor: "aces_and_kings"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/aces_and_kings.eats"
---

# Deuces and Queens

> **One-line summary:** Two-deck Aces and Kings cousin with 4 wrapping Up Foundations (2→A), 4 wrapping Down Foundations (Q→K), two 13-card Reserves, and 4 buildable tableau piles.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `deuces_and_queens` |
| **Family** | Aces and Kings |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/aces_and_kings.eats](../../../games/aces_and_kings.eats) |
| **Play Online** | [Play Deuces and Queens](https://solitaireengine.org/?game=deuces_and_queens) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Wrapping dual-foundation variant of [Aces and Kings](./aces-and-kings.md) with buildable tableau piles, documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Foundations:** 8 empty piles — 4 start on **Deuces (2)** and 4 start on **Queens (Q)**.
- **Reserves:** 2 face-up reserve piles of 13 cards each (26 cards).
- **Tableau:** 4 piles dealt 1 face-up card each.
- **Stock:** Remaining 74 cards face-down.

### Play Mechanics
- **Foundations:** Foundations 1–4 build **up** regardless of suit from `2 → 3 → ... → K → A` (13 cards each); Foundations 5–8 build **down** regardless of suit from `Q → J → ... → A → K` (13 cards each). Top cards may shift between matching foundations.
- **Tableau:** Build **down regardless of suit** (wrapping A→K), moving single cards; any card fills an empty tableau pile.
- **Reserves:** Top card of each 13-card reserve plays to Foundations or Tableau.
- **Stock & Waste:** Draw 1 card at a time to Waste; **no redeals**.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations.
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 74 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..5` | Foundations Up | Start on 2s, wrap K→A (any suit) |
| `6..9` | Foundations Down | Start on Queens, wrap A→K (any suit) |
| `10..11` | Reserves | Two 13-card face-up piles |
| `12..15` | Tableau | 4 piles; build down any suit (wrapping, single card) |

### Callbacks & Shared Helpers
- `dq_drop` and shared `aak_*` callbacks in [games/aces_and_kings.eats](../../../games/aces_and_kings.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (74 hidden Stock cards).
- **Search Profile:** Buildable tableau piles give more tactical flexibility than *Aces and Kings*, while dual wrapping foundations require balancing 2-up and Q-down progression.

---

## 5. References

- `[PySolFC]` — *Deuces and Queens* rules (`pysolfc.sourceforge.io/doc/rules/deucesandqueens.html`).
- `[WolterSolitaire]` — Politaire *Deuces and Queens* listing (`politaire.com/help/deucesandqueens`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).

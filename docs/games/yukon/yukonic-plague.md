---
id: "yukonic_plague"
name: "Yukonic Plague"
aka: []
family: "Yukon"
ancestor: "yukon"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
video: null
---

# Yukonic Plague

> **One-line summary:** A tighter Yukon variant that diverts 13 cards into a single-access Reserve pile, leaving 39 cards across 7 Yukon tableau columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `yukonic_plague` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open *(21 face-down tableau; 18 tableau + 13 reserve face-up)* |
| **Status** | `implemented` |
| **Seed Status** | `verified` *(seed `2026`)* |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Yukonic Plague](https://solitaireengine.org/?game=yukonic_plague) |

---

## 1. History & Lineage

- **Nomenclature & Reference Coverage:** Documented in `[PySolFC]`, `[WolterSolitaire]` (Politaire), and `[GoodsolPGS]`.
- **Lineage:** Direct descendant of [Yukon](./yukon.md), borrowing the 13-card single-card Reserve mechanic from [Canfield](../canfield/README.md).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau (7 columns):** 39 cards dealt across 7 columns (`[1, 4, 5, 6, 7, 8, 8]`, with `0..6` face-down cards per column).
- **Reserve (1 pile):** 13 cards dealt face-up; only the top card is playable `[PySolFC]`, `[GoodsolPGS]`.
- **Foundations (4 piles):** Start empty.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau:** Build down in alternating colors; any face-up card moves together with all cards above it regardless of sequence; **Kings only** fill empty spaces `[GoodsolPGS]`.
- **Reserve:** Top card may move to any valid tableau or foundation pile; cards cannot be placed back into the Reserve `[PySolFC]`.

### Win & Loss Conditions
- **Victory:** All 52 cards moved to the 4 Foundations.
- **Loss / Deadlock:** No productive legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..3` | Foundations | Suit-up A→K |
| `4..10` | Tableau | 7 columns (`[1,4,5,6,7,8,8]`), alt-color down, free-stack, Kings only to empty |
| `11` | Reserve | 13 open cards; top card playable; cannot be refilled |

### Callbacks & Shared Helpers
- `on_deal`: `ypl_deal` — sets `0..6` face-down cards on `6..12`, flips all 13 cards in `13` face-up, updates reserve badge.
- `eval_heuristic`: `ypl_eval` — `yk_col_eval()` minus `-40` per remaining Reserve card.
- `can_pick` / `can_drop`: `ypl_pick` / `ypl_drop` — top of Reserve `13` or any face-up stack on `6..12`; forbids drops onto `13`.
- `on_turn_end`: `ypl_te` — flips exposed tableau tops and refreshes badge.
- `get_status`: `ukr_status` — victory at 52 foundation cards.

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (21 hidden tableau cards; Reserve stack visible).
- **Search Profile:** Native solver recognizes zone `11` via `reserveMask` (`setRange(11, 11)`).

---

## 5. References

- `[PySolFC]` — PySolFC Rules for *Yukonic Plague* (`yukonicplague.html`).
- `[WolterSolitaire]` — Politaire Rules for *Yukonic Plague* (`politaire.com/help/yukonicplague`).
- `[GoodsolPGS]` — Pretty Good Solitaire Rules for *Yukonic Plague* (`goodsol.com/games/yukonicplague.html`).

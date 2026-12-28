---
id: "beetle"
name: "Beetle"
aka: []
family: "Spider"
ancestor: "spider_4_suits"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
video: null
---

# Beetle

> **One-line summary:** Open-tableau 2-deck Spider — all 44 dealt cards start face-up across 10 columns, and you may deal from the 60-card stock even while columns are empty.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `beetle` |
| **Family** | [Spider](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open *(tableau fully face-up; stock face-down)* |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Beetle](https://solitaireengine.org/?game=beetle) |

---

## 1. History & Lineage

- **Nomenclature & Aliases:** Known as *Beetle* (a forgiving, fully-visible-tableau relative of Spider) in modern reference collections `[BVSSolitaire]`, `[GoodsolPGS]`.
- **Lineage:** Derived from classic 4-suit [Spider](./spider.md). Beetle removes buried tableau cards and allows dealing from the stock onto empty columns, shifting the challenge from excavating hidden columns to managing 6 full stock rows.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards, 4 suits).
- **Zones:**
  - **Stock (`0`):** 60 cards face-down (6 deals of 10).
  - **Foundations (`2..9`):** 8 empty discard slots for completed King-to-Ace runs. *(Zone `1` is an unused Waste slot.)*
  - **Tableau (`10..19`):** 10 columns, **all face-up** — the first 4 columns receive 5 cards each, and the remaining 6 columns receive 4 cards each (`[5, 5, 5, 5, 4, 4, 4, 4, 4, 4]` = 44 cards).

### Play Mechanics
- **Foundations:** Completed 13-card King-to-Ace sequences of the **same suit** automatically sweep to an empty Foundation slot (`+100` score). No worrying back.
- **Tableau:**
  - **Build:** Down by rank **regardless of suit** (no wrapping).
  - **Move:** Single cards or face-up **descending same-suit** runs may move together.
  - **Empty spaces:** Any single card or legal same-suit run may fill an empty column.
- **Stock / Redeals:** Clicking the Stock deals 1 face-up card onto each of the 10 Tableau columns. **Unlike standard Spider, empty columns are allowed when dealing** (every column, including empty ones, receives a card). No redeals.

### Win & Loss Conditions
- **Victory:** All 8 complete King-to-Ace same-suit runs moved to Foundations (104 cards).
- **Loss / Deadlock:** No productive legal moves remain after the Stock is exhausted.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Initial deal size | 44 cards (`5×4, 4×6`, 60 in stock `[BVSSolitaire]`) vs. 54 cards (`6×4, 5×6`, 50 in stock) | **44 cards** (`[5, 5, 5, 5, 4, 4, 4, 4, 4, 4]`) |
| Dealing with empty columns | Allowed (standard Beetle) vs. prohibited | **Allowed** (`allow_empty = True`) |
| Initial card visibility | All tableau cards face-up | **All face-up** (`tableau_all_face_up: True`) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 60 cards; `deal_to_all_columns` (`stock_deal_count: 10`), empty columns allowed |
| `1` | Waste *(unused)* | Allocated by generic `columns` layout |
| `2..9` | Foundations | 8 completed-run slots |
| `10..19` | Tableau | 10 columns (`5×4, 4×6`), all face-up |

### Callbacks & Shared Helpers
Defined in [games/spider.eats](../../../games/spider.eats):
- `eval_heuristic`: `bt_eval` → `spider_eval(2, 9, 10, 19, 1500, 80, 0, 45)`
- `can_pick`: `bt_can_pick` → `spider_can_pick(10, 19, z, i)`
- `can_drop`: `bt_can_drop` → `spider_can_drop(10, 19, from_z, i, to_z)`
- `on_stock_click`: `bt_on_stock` → `spider_on_stock(10, 19, True)`
- `on_turn_end`: `bt_on_turn_end` → `spider_on_turn_end(2, 9, 10, 19)`
- `get_status`: `bt_status` → `spider_status(2, 9)`

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (44 open tableau cards + 60 face-down stock cards).
- **Heuristic:** Uses `s4_eval` (high weights on completed runs `+1500`, empty columns `+80`, and same-suit links `+45`). The hidden-card penalty (`-25`) is inactive since all tableau cards begin face-up.
- **Branching & Traps:** Because dealing is legal with empty columns, the solver may be tempted to deal early and waste an empty column; empty-column bonus (`+80`) offsets that, though future tuning could penalize dealing onto empty columns.
- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find beetle --write`.

---

## 5. References

- `[BVSSolitaire]` — Standard 44-card Beetle deal rules. See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — Beetle variant reference. See [REFERENCES.md](../REFERENCES.md).

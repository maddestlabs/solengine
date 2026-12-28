---
id: "mrs_mop"
name: "Mrs. Mop"
aka: []
family: "Spider"
ancestor: "spider_4_suits"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
video: null
---

# Mrs. Mop

> **One-line summary:** Charles Jewell's open two-deck Spider masterpiece — all 104 cards dealt face-up into 13 columns of 8 with no stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `mrs_mop` |
| **Family** | [Spider](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open *(perfect information)* |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Mrs. Mop](https://solitaireengine.org/?game=mrs_mop) |

---

## 1. History & Lineage

- **Origin & Creator:** Invented by British patience designer Charles Jewell `[Parlett1979]`.
- **Nomenclature & Aliases:** Always titled *Mrs. Mop* `[Parlett1979]`, `[GoodsolPGS]`.
- **Lineage:** The open-information, two-deck grandmaster counterpart to classic [Spider](./spider.md) (and two-deck sibling of [Simple Simon](./simple-simon.md)). Because every card is visible at the start, luck is eliminated during play — winning hinges on carving out the first empty column.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards, 4 suits).
- **Zones:**
  - **Foundations (`2..9`):** 8 empty discard slots for completed King-to-Ace runs. *(Zones `0..1` are empty Stock/Waste slots from the generic `columns` layout.)*
  - **Tableau (`10..22`):** 13 columns of 8 cards each, **all face-up** (`[8 × 13]` = 104 cards).

### Play Mechanics
- **Foundations:** Completed 13-card King-to-Ace sequences of the **same suit** automatically sweep to an empty Foundation slot (`+100` score). No worrying back.
- **Tableau:**
  - **Build:** Down by rank **regardless of suit** (no wrapping).
  - **Move:** Single cards or face-up **descending same-suit** runs may move together.
  - **Empty spaces:** Any single card or legal same-suit run may fill an empty column.
- **Stock / Redeals:** None (`stock_deal_mode: "none"`).

### Win & Loss Conditions
- **Victory:** All 8 complete King-to-Ace same-suit runs moved to Foundations (104 cards).
- **Loss / Deadlock:** No productive legal moves remain.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Foundation sweep | Manual vs. automatic upon completing K→A in suit | **Automatic sweep** on `on_turn_end` |
| Empty column fill | Any card or same-suit run | **Any card or legal same-suit run** |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Stock / Waste *(unused)* | Empty; allocated by generic `columns` layout |
| `2..9` | Foundations | 8 completed-run slots |
| `10..22` | Tableau | 13 columns of 8 cards, all face-up |

### Callbacks & Shared Helpers
Defined in [games/spider.eats](../../../games/spider.eats):
- `eval_heuristic`: `mm_eval` → `spider_eval(2, 9, 10, 22, 1500, 90, 0, 45)`
- `can_pick`: `mm_can_pick` → `spider_can_pick(10, 22, z, i)`
- `can_drop`: `mm_can_drop` → `spider_can_drop(10, 22, from_z, i, to_z)`
- `on_turn_end`: `mm_on_turn_end` → `spider_on_turn_end(2, 9, 10, 22)`
- `get_status`: `mm_status` → `spider_status(2, 9)`

---

## 4. Solver Considerations

- **Information Visibility:** Fully open (104 visible cards, zero hidden information).
- **Branching & Traps:** Very wide branching factor (13 columns of 8, duplicate cards from 2 decks) and deep search horizon; opening the first 1–2 empty columns is the decisive bottleneck.
- **Heuristic:** `mm_eval` emphasizes empty columns (`+90`) and same-suit adjacencies (`+45`). May benefit from a column-shortness bonus during future solver tuning.
- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find mrs_mop --write` (likely needs a larger `--max-states` / `--timeout-ms` budget than 1-deck games).

---

## 5. References

- `[Parlett1979]` — Attribution to Charles Jewell and Spider-family classification. See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — Mrs. Mop rules reference. See [REFERENCES.md](../REFERENCES.md).

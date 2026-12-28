---
id: "king_albert"
name: "King Albert"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# King Albert

> **One-line summary:** Open single-deck Klondike puzzle — 45 cards dealt face-up across 9 columns (9 down to 1) plus a 7-card non-refillable Belgian Reserve.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `king_albert` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open *(perfect information)* |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play King Albert](https://solitaireengine.org/?game=king_albert) |

---

## 1. History & Lineage

Named after King Albert I of Belgium; a demanding open-information single-deck patience `[MoreheadMottSmith1949]`, `[Parlett1979]`. *(Occasionally titled "Idiot's Delight" in some sources — see `disambiguations` in `catalog.json`.)*

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Belgian Reserve (`0..6`):** 7 face-up reserve cards (auto-dealt via FreeCell layout).
- **Foundations (`7..10`):** 4 empty piles.
- **Tableau (`11..19`):** 9 columns (`[9, 8, 7, 6, 5, 4, 3, 2, 1]` = 45 cards), **all face-up**.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Down in **alternating colors**.
- **Group Move:** **Single card** at a time (standard rule).
- **Empty Columns:** **Any card**.
- **Belgian Reserve:** All 7 reserve cards are immediately playable; **empty reserve slots cannot be refilled**.
- **Stock:** None (`stock_deal_mode: "none"`).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Multi-card moves | Single card (classic) vs. FreeCell-style supermoves | **Single card** (`ka_can_pick`) |
| Reserve refill | Cannot refill empty reserve slots | **Cannot refill** (`ka_can_drop` rejects `0..6`) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..6` | Belgian Reserve | 7 FreeCell-layout slots, non-refillable |
| `7..10` | Foundations | 4 piles, suit-up A→K |
| `11..19` | Tableau | 9 columns (`9..1`), all face-up |

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `ka_eval`
- `can_pick`: `ka_can_pick`
- `can_drop`: `ka_can_drop`
- `get_status`: `ka_status`

---

## 4. Solver Considerations

Fully open information with single-card moves; creating empty tableau columns acts as the primary workspace since reserve cells cannot be reused.

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find king_albert --write`.

---

## 5. References

- `[MoreheadMottSmith1949]` — King Albert rules. See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — King Albert lineage. See [REFERENCES.md](../REFERENCES.md).

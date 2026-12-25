---
id: "thirteens_infinite"
name: "Thirteens Infinite"
aka: ["Pyramid Infinite", "Sum 13 Infinite", "Giza Infinite"]
family: "Pyramid"
ancestor: "pyramid"
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "documented"
eatscript: "../../../games/pyramid.eats"
video: null
---

# Thirteens Infinite

> **One-line summary:** Seeded generative sum-to-13 clearing — synthesizes unique 3–5 layer cascading topologies (24–32 face-up cards) on every seed, paired via Stock and Waste with 2 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `thirteens_infinite` |
| **Family** | [Pyramid Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/pyramid.eats](../../../games/pyramid.eats#L1035) |
| **Play Online** | [Play Thirteens Infinite](https://solitaireengine.org/?game=thirteens_infinite) |

---

## 1. History & Lineage

- **Origin:** An original SolEngine procedural variant (2026) generalizing [Pyramid](./pyramid.md) across generative multi-layer cascading topologies.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Procedural Cascade:** 24 to 32 face-up cards (`N` chosen per seed) arranged across 3 to 5 overlapping layers using one of 5 layout families: `PEAKS`, `VALLEY`, `DIAMOND`, `TWIN RIDGE`, or `TERRACE`.
- **Stock:** Remaining 20 to 28 cards face-down (`stock_deal_mode: "waste_draw_1"`, `max_redeals: 2`).

### Play Mechanics
- Remove any two exposed cards (from the cascade and/or the Waste top) whose ranks sum to **13**. **Kings** (`13`) clear alone.
- Click Stock to turn 1 card into Waste; up to **2 redeals** are permitted.

### Win & Loss Conditions
- **Victory:** Clear all cards from the procedurally generated cascade.
- **Loss:** No valid pairs remain and all redeals are exhausted.

---

## 3. Eatscript Implementation Mapping

Defined in [games/pyramid.eats](../../../games/pyramid.eats#L1035) (`layout: "grid"`, `supports_solver: True`) using the shared `p13_*` OBB occlusion helpers.

- **Zones:** `0` = Foundation, `1..N` = generated cascade cards (24–32), `N + 1` = Waste, `N + 2` = Stock.
- **Callbacks:** `t13_configure`, `t13_deal`, `t13_layout`, `t13_card_action`, `t13_layout_family`, `t13_pick`, `t13_drop`, `t13_on_drop`, `t13_can_target`, `t13_on_target`, `t13_click`, `t13_stock`, `t13_demo_step`, `t13_status`, `t13_eval`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (seed `25` replay-verified via `solcli.exe`).

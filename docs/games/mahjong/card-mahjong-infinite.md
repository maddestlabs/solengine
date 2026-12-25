---
id: "card_mahjong_infinite"
name: "Card Mahjong Infinite"
aka: ["Card Mahjong", "Card Mahjong Engine", "Shanghai Solitaire", "Mahjong Infinite", "Tile Pairs"]
family: "Mahjong"
ancestor: null
decks: 1
info_type: "open"
mechanic: "pairing"
status: "documented"
eatscript: "../../../games/mahjong.eats"
video: null
---

# Card Mahjong Infinite

> **One-line summary:** Seeded generative Card Mahjong (Shanghai) — synthesizes symmetric 3–4 story 3D pagoda stacks on every seed and matches exposed equal-rank pairs from the top down.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `card_mahjong_infinite` |
| **Family** | Mahjong |
| **Decks** | 1 (44-card subset of 4 suits) |
| **Information Model** | Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/mahjong.eats](../../../games/mahjong.eats#L240) |
| **Play Online** | [Play Card Mahjong Infinite](https://solitaireengine.org/?game=card_mahjong_infinite) |

---

## 1. History & Lineage

- **Origin:** An original SolEngine procedural adaptation (2026) translating classic Mahjong Solitaire (Shanghai) layered tile-matching into a standard playing-card deck with generative 3D pagoda layouts.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 44 cards drawn from 4 suits (11 ranks / 22 pairs), all dealt face-up into a 3–4 story stacked pagoda (`tableaus: 44`, `foundations: 1`, `stock_deal_mode: "none"`).
- **Layout Families:** `QUAD PAGODA`, `WING PAGODA`, `RADIAL PAGODA`, and `TURTLE PAGODA`.

### Play Mechanics
- Match and remove any two **exposed** (unblocked) cards of **equal rank** from the upper layers downward.
- Matched pairs move into the cleared pairs pile (`zone 0`).

### Win & Loss Conditions
- **Victory:** Clear all stacked cards from the pagoda.
- **Loss:** No open matching pairs remain on the board (`allow_undo: True`).

---

## 3. Eatscript Implementation Mapping

Defined in [games/mahjong.eats](../../../games/mahjong.eats#L240) (`layout: "grid"`, `grid_cols: 8`, `tableau_all_face_up: True`).

- **Zones:** `0` = Matched Pairs discard, `1..44` = layered pagoda card slots.
- **Callbacks:** `mj_configure`, `mj_on_deal`, `mj_layout`, `mj_card_action`, `mj_layout_family`, `mj_can_pick`, `mj_can_drop`, `mj_on_drop`, `mj_on_card_click`, `mj_can_target`, `mj_on_target`, `mj_turn_end`, `mj_on_demo_step`, `mj_status`, `mj_eval`.
- **Stats:** `PAIRS` (cleared pairs), `OPEN PAIRS` (currently unblocked legal pairs).

---

## 4. Solver Considerations

- **Seed Status:** `not_applicable` (`supports_solver: False`). Pagodas are constructively generated and reverse-dealt inside Eatscript.

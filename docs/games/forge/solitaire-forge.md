---
id: "solitaire_forge"
name: "Solitaire Forge"
aka: ["Forge", "Procedural Mechanics", "Solitaire Lab"]
family: "Forge"
ancestor: null
decks: 1
info_type: "open"
mechanic: "clearing"
status: "documented"
eatscript: "../../../games/forge.eats"
video: null
---

# Solitaire Forge

> **One-line summary:** SolEngine's procedural solitaire generator — synthesizes both the board geometry and the rule set on every seed, constructively reverse-dealt for 100% solvability.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `solitaire_forge` |
| **Family** | Forge |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/forge.eats](../../../games/forge.eats#L1031) |
| **Play Online** | [Play Solitaire Forge](https://solitaireengine.org/?game=solitaire_forge) |

---

## 1. History & Lineage

- **Origin:** An original SolEngine procedural mode (2026) designed to explore the combinatorial space of clearing and pairing solitaire rules alongside generative layouts.

---

## 2. Formal Rules

<GameLayoutDiagram />
Every seed synthesizes a complete solitaire variant by combining three orthogonal axes:

1. **Layout Topology (3):** Cascade, 3D Pagoda, or Planar Motif.
2. **Core Clearing / Pairing Mechanic (7):**
   - `±1` Wrap (`K ↔ A`)
   - `±1` Strict (no wrap)
   - `±1` Alternating Color
   - Rank or Suit
   - `±2` Leap
   - Sum to 13
   - Equal Pairs
3. **Layout-Coupled Mutator (6):** Hold Slot, Wild Shrine, Key & Vault, Adjacency Surge, Mirror Boon, or Forge Spark.

### Play Mechanics
- All 28 tableau cards start face-up (`tableau_all_face_up: True`), with a starter card on the Foundation and remaining cards in Stock (`stock_deal_mode: "deal_to_foundation"`, `max_redeals: 0`).
- Clear every tableau card using the forged rule displayed on the right-hand Forge card.
- Players can **lock** a favorite forged variant to replay its exact layout and rule combination with fresh deals, or click **FORGE NEW** to roll a new combination.

### Win & Loss Conditions
- **Victory:** Clear all tableau cards.
- **Loss:** No legal moves remain and the Stock is exhausted. *(Every deal is constructively reverse-dealt so at least one winning sequence exists.)*

---

## 3. Eatscript Implementation Mapping

Defined in [games/forge.eats](../../../games/forge.eats#L1031) (`layout: "grid"`, `tableaus: 29`, `foundations: 1`, `wrap_ranks: True`, `allow_undo: True`).

- **Callbacks:** `fg_configure`, `fg_layout`, `fg_deal`, `fg_can_pick`, `fg_can_drop`, `fg_on_drop`, `fg_can_target`, `fg_on_target`, `fg_on_click`, `fg_on_stock`, `fg_turn_end`, `fg_card_action`, `fg_on_demo_step`, `fg_status`, `fg_eval`.
- **Stats:** `VARIANT` (synthesized topology + core rule), `MUTATOR` (active twist).

---

## 4. Solver Considerations

- **Seed Status:** `not_applicable` (`supports_solver: False`). Solvability is guaranteed by **constructive reverse-dealing** inside Eatscript at deal time rather than external search.

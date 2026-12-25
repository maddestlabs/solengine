---
id: "peradventure"
name: "Peradventure"
aka: ["Peradventure Solitaire", "Fairytale Campaign"]
family: "Peradventure"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "documented"
eatscript: "../../../games/peradventure.eats"
video: null
---

# Peradventure

> **One-line summary:** A 3-stage roguelite solitaire adventure — clear exposed cards ±1 rank across Castle Gate, River Crossing, and The Deep Vault using Jokers, Torches, Keys, and relics.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `peradventure` |
| **Family** | Peradventure |
| **Decks** | 1 (52 cards + 2 Jokers) |
| **Information Model** | Half-Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/peradventure.eats](../../../games/peradventure.eats#L604) |
| **Play Online** | [Play Peradventure](https://solitaireengine.org/?game=peradventure) |

---

## 1. History & Lineage

- **Origin:** An original SolEngine roguelite campaign solitaire (2026), registered alongside the `peradventure_campaign` series preset with stage-specific lighting and ambience.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck plus **2 Jokers** (`jokers: 2`, natural wilds).
- **Tableau:** 22 single-card positions configured per stage (`layout: "grid"`), with covered cards hidden until unblocked.
- **Foundation:** 1 starter card dealt face-up; remaining cards form the Stock (`stock_deal_mode: "deal_to_foundation"`, `max_redeals: 0`).

### Play Mechanics
- Journey across **3 sequential stages**: *Castle Gate → River Crossing → The Deep Vault*.
- Clear exposed tableau cards **±1 rank** regardless of suit, wrapping `K ↔ A`.
- **Roguelite Mechanics:** Wield **Jokers** as natural wilds, spend **Torch** (`TORCH`) wild charges to play any exposed card (including Locked cards), clear **Key** (`KEY`) cards to unlock all Sealed/Locked cards in the stage, cleanse adjacent Curses, collect `GOLD`, and choose a **relic** between stages.

### Win & Loss Conditions
- **Victory:** Clear all 3 stages (`pa_stage() >= 3`).
- **Loss:** Run out of legal plays, Torches, and Stock on any stage.

---

## 3. Eatscript Implementation Mapping

Defined in [games/peradventure.eats](../../../games/peradventure.eats#L604) (`series_id: "peradventure_campaign"`, `tableaus: 22`, `foundations: 1`, `supports_solver: True`).

- **Callbacks:** `pa_configure`, `pa_layout`, `pa_deal`, `pa_can_pick`, `pa_can_drop`, `pa_on_drop`, `pa_on_click`, `pa_on_stock`, `pa_on_turn_end`, `pa_card_action`, `pa_status`, `pa_eval`.
- **Stats:** `STAGE` (1–3), `GOLD` (treasure collected), `TORCH` (wild charges).

---

## 4. Solver Considerations

- `pa_status()` returns `"victory"` when the current stage is cleared inside solver simulation (`is_solver_sim()`), enabling live per-stage hints and autoplay.
- **Seed Status:** `not_applicable` for single-pass `solcli.exe` full-campaign replay (seed `42` replays Stage 1 cleanly at `38/38` moves with `Solved: yes`, stopping before inter-stage relic selection).

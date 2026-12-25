---
id: "tri_peaks_infinite"
name: "TriPeaks Infinite"
aka: ["Golf Infinite", "Golf Engine", "Procedural TriPeaks", "Clockwork Dial"]
family: "Golf"
ancestor: "tri_peaks"
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "documented"
eatscript: "../../../games/golf.eats"
video: null
---

# TriPeaks Infinite

> **One-line summary:** Seeded generative TriPeaks clearing — synthesizes unique multi-layer cascading DAGs and variable radial layouts on every seed, playing uncovered cards ±1 rank onto the Foundation.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `tri_peaks_infinite` |
| **Family** | [Golf Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/golf.eats](../../../games/golf.eats#L870) |
| **Play Online** | [Play TriPeaks Infinite](https://solitaireengine.org/?game=tri_peaks_infinite) |

---

## 1. History & Lineage

- **Origin:** An original SolEngine procedural variant (2026) generalizing [TriPeaks](./tri-peaks.md) across 11 generative layout families. Also supersedes the earlier standalone `clockwork_dial` entry in [catalog.json](../catalog.json).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Procedural Tableau:** 28 cards dealt into a seeded multi-layer DAG or radial layout chosen from 11 families: `CLOCKWORK`, `ORBITAL RINGS`, `SPIRAL`, `POLAR ROSE`, `RADIAL CLUSTER`, `CURVED COLUMNS`, `PEAKS`, `VALLEY`, `DIAMOND`, `TWIN RIDGE`, and `TERRACE`. Covered cards start face-down and flip face-up when unblocked.
- **Foundation:** 1 starter card dealt face-up.
- **Stock:** Remaining 23 cards (`stock_deal_mode: "deal_to_foundation"`, `max_redeals: 0`).

### Play Mechanics
- Play any uncovered face-up tableau card whose rank is **±1** from the Foundation's top card regardless of suit, wrapping `K ↔ A` (e.g., `K♥ → A♠ → 2♦`).
- When stuck, click the Stock to deal 1 new card directly onto the Foundation.

### Win & Loss Conditions
- **Victory:** Clear all cards from the procedurally generated layout onto the Foundation.
- **Loss:** No playable cards remain and the Stock is empty.

---

## 3. Eatscript Implementation Mapping

Defined in [games/golf.eats](../../../games/golf.eats#L870) (`layout: "grid"`, `tableaus: 28`, `foundations: 1`, `wrap_ranks: True`).

- **Callbacks:** `ge_configure`, `ge_deal`, `ge_layout`, `ge_card_action`, `ge_layout_family`, `ge_pick`, `ge_drop`, `ge_click`, `ge_stock`, `ge_turn_end`, `ge_status`, `ge_eval`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (seed `25` replay-verified via `solcli.exe`).

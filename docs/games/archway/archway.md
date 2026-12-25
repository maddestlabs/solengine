---
id: "archway"
name: "Archway"
aka: []
family: "Archway"
ancestor: "lady_of_the_manor"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/archway.eats"
video: null
---

# Archway

> **One-line summary:** David Parlett's strict open two-deck patience with 4 fanned columns of 12, 13 rank-sorted Arch reserve packets overhead, and 8 flanking dual foundations with reversing.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `archway` |
| **Family** | [Archway](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Eatscript Source** | [games/archway.eats](../../../games/archway.eats) |
| **Play Online** | [Play Archway](https://solitaireengine.org/?game=archway) |

---

## 1. History & Lineage

- **Origin:** Invented by British games scholar David Parlett as an open-information, high-skill redesign of the 19th-century French patience *La Châtelaine* (*Lady of the Manor*) `[Parlett1979]`.
- **Lineage:** Descends directly from [Lady of the Manor](../lady-of-the-manor/lady-of-the-manor.md); spawned the forgiving variant [Relaxed Archway](./relaxed-archway.md).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Foundations (8):** One Ace and one King of each suit are removed at the start and placed in two 2×2 blocks flanking the bottom-left and bottom-right of the central columns, with each King directly above the Ace of the same suit.
- **Tableau (4 columns):** 48 cards are dealt face-up into 4 fanned vertical columns of 12 cards each in the center.
- **Arch Reserve (13 packets):** The remaining 48 cards are sorted face-up by rank into 13 packets arranged in a semi-circular arch overhead (Aces on the left base, 7s upright at the apex, Kings on the right base).

### Play Mechanics
- **Foundations:** Build the 4 Aces **up in suit** (A→K) and the 4 Kings **down in suit** (K→A). Top cards may be **reversed** (transferred) between the Ace and King foundations of the same suit whenever their ranks meet, provided the base Ace and base King stay intact.
- **Tableau:** No building on tableau columns. Only the top card of each column is playable. When a column is completely cleared, the empty space may hold **at most one** available card (from another tableau column or from any Arch packet) to unblock buried cards.
- **Arch Reserve:** Every card in all 13 Arch packets is available to play onto a matching foundation or an empty tableau space. Cards may not be returned to the Arch in strict Archway.

### Win & Loss Conditions
- **Victory:** All 104 cards are built onto the 8 foundations.
- **Loss / Deadlock:** No legal moves remain.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Foundation reversing | Omitted in some simplified digital ports | **Allowed** between matching Ace and King piles of the same suit, keeping base cards intact `[Parlett1979]` |
| Holding cells / Arch return | Strict Parlett rules (0 holding cells, no return to Arch) vs. Relaxed Archway | Strict rules here; returning tableau tops to matching Arch packets is implemented separately as [Relaxed Archway](./relaxed-archway.md) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..3` | Ace Foundations | Bottom row of the two flanking 2×2 blocks (suits 0–3, build up) |
| `4..7` | King Foundations | Top row of the two flanking 2×2 blocks (directly above matching Ace, build down) |
| `8..11` | Tableau Columns | 4 fanned vertical columns of 12 face-up cards |
| `12..24` | Arch Reserve Packets | 13 radially rotated, outward-fanned rank packets (`12`=A … `18`=7 … `24`=K) |
| `25` | Hidden Scratch Stock | Empty after deal; placed offscreen |

### Callbacks & Shared Helpers
- `on_deal`: `arc_deal` — extracts 4 Aces + 4 Kings to foundations, deals 4×12 tableau, sorts remaining 48 cards by rank into `12..24`.
- `on_layout`: `arc_layout` — positions the semi-circular rotated Arch (`12..24`), 4 fanned central columns (`8..11`), and two flanking 2×2 foundation blocks (`0..7`).
- `can_pick`: `arc_pick` — allows top of foundations (when `size > 1`), top of tableau columns, and any card in Arch packets.
- `can_drop` / `on_drop`: `arc_drop` / `arc_on_drop` — enforces dual suit foundations with reversing, single-card empty tableau spaces, and single-card extraction via `extract_card`.

---

## 4. Solver Considerations
- **Seed Status:** `verified` (seed `1364` replay-verified via `solcli` under strict Parlett rules).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).

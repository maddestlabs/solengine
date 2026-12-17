# Klondike Family

The **Klondike family** is the archetypal single-deck tableau-builder lineage: cards are built downward in alternating colors across 7 tableau columns (partially face-down) while 4 foundations build upward by suit from Ace to King `[Parlett1979]`, `[MoreheadMottSmith1949]`.

- **Eatscript Source:** [games/klondike.eats](../../../games/klondike.eats)
- **Parent Index:** [Game Library](../README.md)

---

## Family Lineage

```mermaid
flowchart LR
    Klondike["Klondike (Classic)"]
    Klondike --> K1["Klondike (Draw 1)"]
    Klondike --> K3["Klondike (Draw 3)"]
    Klondike --> Easthaven["Easthaven (Row-Deal Hybrid)"]
    Klondike --> Vegas["Klondike (Vegas)"]
    Klondike --> Whitehead["Whitehead (Same-Color, Open)"]
    Klondike --> ThumbPouch["Thumb and Pouch (Diff-Suit)"]
    Klondike --> Westcliff["Westcliff (10×3, 1911)"]
    Klondike --> NineAcross["Nine Across (9-Col Wrapping)"]
    Klondike --> KingAlbert["King Albert (Open + 7 Reserve)"]
    Klondike --> Agnes["Agnes Bernauer (Wrapping + 7 Reserve)"]
    Klondike --> Gargantua["Gargantua (2-Deck, 9-Col)"]
    Gargantua --> Harp["Harp (3 Redeals)"]
    Harp --> BigHarp["Big Harp (10-Col, Draw 3)"]
    Klondike --> Batsford["Batsford (2-Deck + 3-King Reserve)"]
    Klondike --> Giant["Giant (2-Deck Row-Deal)"]
    Giant --> Millie["Millie (Kings-Only Empty)"]
```

---

## Variant Comparison

| Variant | ID | Deal Layout | Stock Mode | Redeals | Empty Column | Status | Doc | Play |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :---: |
| **Klondike (Draw 1)** | `klondike_draw_1` | 1–7 triangle (28 cards) | 1 to Waste | Unlimited | Kings only | `documented` · `implemented` | [klondike.md](klondike.md) | [Play](https://solitaireengine.org/?game=klondike_draw_1) |
| **Klondike (Draw 3)** | `klondike_draw_3` | 1–7 triangle (28 cards) | 3 to Waste | Unlimited | Kings only | `documented` · `implemented` | [klondike.md](klondike.md) | [Play](https://solitaireengine.org/?game=klondike_draw_3) |
| **Easthaven** | `easthaven` | 7 columns × 3 (21 cards) | 1 to each column | None (0) | Kings only | `documented` · `implemented` | [easthaven.md](easthaven.md) | [Play](https://solitaireengine.org/?game=easthaven) |
| **Klondike (Vegas)** | `klondike_vegas` | 1–7 triangle (28 cards) | 1 to Waste | None (0) | Kings only | `implemented` | — | [Play](https://solitaireengine.org/?game=klondike_vegas) |
| **Whitehead** | `whitehead` | 1–7 triangle (28, open) | 1 to Waste | None (0) | Any card | `documented` · `implemented` | [whitehead.md](whitehead.md) | [Play](https://solitaireengine.org/?game=whitehead) |
| **Thumb and Pouch** | `thumb_and_pouch` | 1–7 triangle (28 cards) | 1 to Waste | None (0) | Any card | `documented` · `implemented` | [thumb-and-pouch.md](thumb-and-pouch.md) | [Play](https://solitaireengine.org/?game=thumb_and_pouch) |
| **Westcliff** | `westcliff` | 10 columns × 3 (30 cards) | 1 to Waste | None (0) | Any card | `documented` · `implemented` | [westcliff.md](westcliff.md) | [Play](https://solitaireengine.org/?game=westcliff) |
| **Nine Across** | `nine_across` | 1–9 triangle (45 cards) | 1 to Waste | Unlimited | `base - 1` | `documented` · `implemented` | [nine-across.md](nine-across.md) | [Play](https://solitaireengine.org/?game=nine_across) |
| **Gargantua** | `gargantua` | 2d: 1–9 triangle (45) | 1 to Waste | 1 | Kings only | `documented` · `implemented` | [gargantua.md](gargantua.md) | [Play](https://solitaireengine.org/?game=gargantua) |
| **Harp** | `harp` | 2d: 1–9 triangle (45) | 1 to Waste | 3 | Kings only | `documented` · `implemented` | [harp.md](harp.md) | [Play](https://solitaireengine.org/?game=harp) |
| **Big Harp** | `big_harp` | 2d: 1–10 triangle (55) | 3 to Waste | 2 | Kings only | `documented` · `implemented` | [big-harp.md](big-harp.md) | [Play](https://solitaireengine.org/?game=big_harp) |
| **Giant** | `giant` | 2d: 8 × 1 (8, open) | 1 to each col | None (0) | Any card | `documented` · `implemented` | [giant.md](giant.md) | [Play](https://solitaireengine.org/?game=giant) |
| **Millie** | `millie` | 2d: 8 × 1 (8, open) | 1 to each col | None (0) | Kings only | `documented` · `implemented` | [millie.md](millie.md) | [Play](https://solitaireengine.org/?game=millie) |
| **Batsford** | `batsford` | 2d: 1–10 + 3-King res | 1 to Waste | None (0) | Kings only | `documented` · `implemented` | [batsford.md](batsford.md) | [Play](https://solitaireengine.org/?game=batsford) |
| **King Albert** | `king_albert` | 9–1 + 7-card reserve | None *(open)* | None (0) | Any card | `documented` · `implemented` | [king-albert.md](king-albert.md) | [Play](https://solitaireengine.org/?game=king_albert) |
| **Agnes** | `agnes` | 1–7 + 7 reserve (open) | 1 to each res | None (0) | `base - 1` | `documented` · `implemented` | [agnes.md](agnes.md) | [Play](https://solitaireengine.org/?game=agnes) |

---

## Shared Family Architecture

In [games/klondike.eats](../../../games/klondike.eats), all three implemented variants share:
- `klondike_eval()` — baseline foundation + hidden-card heuristic
- `klondike_can_drop(from_z, i, to_z)` — alternating-color tableau drop + suit-up foundation drop
- `klondike_on_turn_end()` — automatic reveal of newly exposed face-down tableau cards
- `klondike_status()` — victory check at 52 foundation cards

Variants override only what diverges: `on_stock_click` (`k1_stock`, `k3_stock`, `easthaven_stock`) and `can_pick` (`klondike_can_pick` vs. `easthaven_can_pick`, which enforces ordered-run verification).

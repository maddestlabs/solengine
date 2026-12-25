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
    Klondike --> Queenie["Queenie (Yukon-Move + Row-Deal)"]
    Klondike --> GoldMine["Gold Mine (Empty Start, D3/0R)"]
    Gargantua --> MovingLeft["Moving Left (2-Deck Auto-Shift)"]
    Klondike --> PasSeul["Pas Seul (6×3, 0 Redeals)"]
    Klondike --> Usk["Usk (10-Col Open, 1 Redeal)"]
    Klondike --> NorthwestTerritory["Northwest Territory (1–8 + 16 Reserve)"]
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
| **Double Klondike** | `double_klondike` | 2d: 1–9 triangle (45) | 3 to Waste | Unlimited | Kings only | `documented` · `implemented` | [double-klondike.md](double-klondike.md) | [Play](https://solitaireengine.org/?game=double_klondike) |
| **Agnes Sorel** | `agnes_sorel` | 1–7 triangle (28, open) | 1 to each col | None (0) | None | `documented` · `implemented` | [agnes-sorel.md](agnes-sorel.md) | [Play](https://solitaireengine.org/?game=agnes_sorel) |
| **Blind Alleys** | `blind_alleys` | 6 columns × 3 (18) | 1 to Waste | 1 | Any card | `documented` · `implemented` | [blind-alleys.md](blind-alleys.md) | [Play](https://solitaireengine.org/?game=blind_alleys) |
| **Carlton** | `carlton` | 2d: 1–8 triangle (36) | 1 to each col | None (0) | Any card | `documented` · `implemented` | [carlton.md](carlton.md) | [Play](https://solitaireengine.org/?game=carlton) |
| **Double Easthaven** | `double_easthaven` | 2d: 8 × 3 (24) | 1 to each col | None (0) | Any card | `documented` · `implemented` | [double-easthaven.md](double-easthaven.md) | [Play](https://solitaireengine.org/?game=double_easthaven) |
| **Somerset** | `somerset` | 10 cols (1–7,8,8,8 open) | None *(open)* | None (0) | Any card | `documented` · `implemented` | [somerset.md](somerset.md) | [Play](https://solitaireengine.org/?game=somerset) |
| **Steps** | `steps` | 2d: 1–7 triangle (28) | 1 to Waste | 1 | Any card | `documented` · `implemented` | [steps.md](steps.md) | [Play](https://solitaireengine.org/?game=steps) |
| **Thieves of Egypt** | `thieves_of_egypt` | 2d: 10-col pyramid (55, open) | 1 to Waste | 1 | Kings only | `documented` · `implemented` | [thieves-of-egypt.md](thieves-of-egypt.md) | [Play](https://solitaireengine.org/?game=thieves_of_egypt) |
| **Aunt Mary** | `aunt_mary` | 1–6 triangle (21, open) | 1 to Waste | None (0) | Kings only | `documented` · `implemented` | [aunt-mary.md](aunt-mary.md) | [Play](https://solitaireengine.org/?game=aunt_mary) |
| **Lanes** | `lanes` | 6 × 3 (18, open; 4 Aces) | 1 to Waste | 1 | Any card | `documented` · `implemented` | [lanes.md](lanes.md) | [Play](https://solitaireengine.org/?game=lanes) |
| **Canister** | `canister` | 8 cols (7×4, 6×4 open) | None *(open)* | None (0) | Any card | `documented` · `implemented` | [canister.md](canister.md) | [Play](https://solitaireengine.org/?game=canister) |
| **Legion** | `legion` | 1 | 8 (1-3-5-7-7-5-3-1) | Alt color (K on empty) | 0 | `documented` · `implemented` | [legion.md](legion.md) | [Play](https://solitaireengine.org/?game=legion) |
| **Cone** | `cone` | 2 | 7 (1-2-3-4-3-2-1) + 4 Res | Alt color (7-card row deal) | 0 | `documented` · `implemented` | [cone.md](cone.md) | [Play](https://solitaireengine.org/?game=cone) |
| **Gold Rush** | `gold_rush` | 1–7 triangle (28 cards) | 3→2→1 to Waste | 2 (3 passes) | Kings only | `documented` · `implemented` | [gold-rush.md](gold-rush.md) | [Play](https://solitaireengine.org/?game=gold_rush) |
| **Saratoga** | `saratoga` | 1–7 triangle (28, open) | 3 to Waste | Unlimited | Kings only | `documented` · `implemented` | [saratoga.md](saratoga.md) | [Play](https://solitaireengine.org/?game=saratoga) |
| **Whitehorse** | `whitehorse` | 7 × 1 (7, open) | 3 to Waste | Unlimited | Auto (then Kings) | `documented` · `implemented` | [whitehorse.md](whitehorse.md) | [Play](https://solitaireengine.org/?game=whitehorse) |
| **Athena** | `athena` | 7 × 4 (D-U-D-U) | 1 to Waste | Unlimited | Kings only | `documented` · `implemented` | [athena.md](athena.md) | [Play](https://solitaireengine.org/?game=athena) |
| **Minerva** | `minerva` | 7 × 4 (D-U-D-U) + 11 Res | 1 to Waste | 1 (2 passes) | Kings only | `documented` · `implemented` | [minerva.md](minerva.md) | [Play](https://solitaireengine.org/?game=minerva) |
| **Queenie** | `queenie` | 1–7 triangle (28, open) | 1 to each col | None (0) | Kings only | `documented` · `implemented` | [queenie.md](queenie.md) | [Play](https://solitaireengine.org/?game=queenie) |
| **Gold Mine** | `gold_mine` | 7 empty cols (0 dealt) | 3 to Waste | None (0) | Any card | `documented` · `implemented` | [gold-mine.md](gold-mine.md) | [Play](https://solitaireengine.org/?game=gold_mine) |
| **Moving Left** | `moving_left` | 2d: 1–10 triangle (55) | 1 to Waste | None (0) | Auto-shift / K | `documented` · `implemented` | [moving-left.md](moving-left.md) | [Play](https://solitaireengine.org/?game=moving_left) |
| **Pas Seul** | `pas_seul` | 6 × 3 (18 cards) | 1 to Waste | None (0) | Any card | `documented` · `implemented` | [pas-seul.md](pas-seul.md) | [Play](https://solitaireengine.org/?game=pas_seul) |
| **Usk** | `usk` | 10 cols (8,8,8,7..1 open) | Gather redeal | 1 | Kings only | `documented` · `implemented` | [usk.md](usk.md) | [Play](https://solitaireengine.org/?game=usk) |
| **Northwest Territory** | `northwest_territory` | 1–8 triangle + 16 Res | None *(no stock)* | None (0) | Kings only | `documented` · `implemented` | [northwest-territory.md](northwest-territory.md) | [Play](https://solitaireengine.org/?game=northwest_territory) |
| **Queen Victoria** | `queen_victoria` | 9–1 open triangle + 7 Res | None *(no stock)* | None (0) | Any card | `documented` · `implemented` | [queen-victoria.md](queen-victoria.md) | [Play](https://solitaireengine.org/?game=queen_victoria) |
| **Inquisitor** | `inquisitor` | 2d: 1–10 open triangle (55) | 3 to Waste | 2 | Kings only | `documented` · `implemented` | [inquisitor.md](inquisitor.md) | [Play](https://solitaireengine.org/?game=inquisitor) |
| **Lady Jane** | `lady_jane` | 2d: 1–10 open triangle (55, Spider build) | 3 to Waste | 1 | Kings only | `documented` · `implemented` | [lady-jane.md](lady-jane.md) | [Play](https://solitaireengine.org/?game=lady_jane) |
| **Smokey** | `smokey` | 1–7 triangle (same-color build, suit runs) | 3 to Waste | 2 | Kings only | `documented` · `implemented` | [smokey.md](smokey.md) | [Play](https://solitaireengine.org/?game=smokey) |
| **Batsford Again** | `batsford_again` | 2d: 1–10 triangle + 3-King Res | 1 to Waste | 1 | Kings only | `documented` · `implemented` | [batsford-again.md](batsford-again.md) | [Play](https://solitaireengine.org/?game=batsford_again) |
| **Chinese Klondike** | `chinese_klondike` | 3d/3-suit: 1–12 triangle (78) | 1 to Waste | Unlimited | Kings only | `documented` · `implemented` | [chinese-klondike.md](chinese-klondike.md) | [Play](https://solitaireengine.org/?game=chinese_klondike) |
| **Elba** | `elba` | 2d: 10 × 5 (50 dealt) | 10 to Tableau | None (0) | Kings only | `documented` · `implemented` | [elba.md](elba.md) | [Play](https://solitaireengine.org/?game=elba) |
| **Munger** | `munger` | 7 × 4 (D-U-D-U) + 7 Res | 1 to Waste | None (0) | Kings only | `documented` · `implemented` | [munger.md](munger.md) | [Play](https://solitaireengine.org/?game=munger) |
| **Chinaman** | `chinaman` | 1–7 triangle (diff-suit build) | 3 to Waste | 2 | Kings only | `documented` · `implemented` | [chinaman.md](chinaman.md) | [Play](https://solitaireengine.org/?game=chinaman) |
| **Eclipse** | `eclipse` | 2d: 13 × 4 open (same-suit) | 13 to Tableau | None (0) | Any card | `documented` · `implemented` | [eclipse.md](eclipse.md) | [Play](https://solitaireengine.org/?game=eclipse) |
| **Klondike Territory** | `klondike_territory` | 1–7 triangle + 24 open Res | None *(no stock)* | None (0) | Kings only | `documented` · `implemented` | [klondike-territory.md](klondike-territory.md) | [Play](https://solitaireengine.org/?game=klondike_territory) |
| **Mystique** | `mystique` | 7 × 4 (D-U-D-U) + 9 Res | 1 to Waste | None (0) | Any card | `documented` · `implemented` | [mystique.md](mystique.md) | [Play](https://solitaireengine.org/?game=mystique) |
| **Pantagruel** | `pantagruel` | 2d: 1–9 triangle (45) | 1 to Waste | None (0) | Any card | `documented` · `implemented` | [pantagruel.md](pantagruel.md) | [Play](https://solitaireengine.org/?game=pantagruel) |
| **Irmgard** | `irmgard` | 2d: 9-col diamond (25) | 9 to Tableau | None (0) | Kings only | `documented` · `implemented` | [irmgard.md](irmgard.md) | [Play](https://solitaireengine.org/?game=irmgard) |
| **Triple Klondike** | `triple_klondike` | 3d: 1–13 triangle (91) | 1 to Waste | Unlimited | Kings only | `documented` · `implemented` | [triple-klondike.md](triple-klondike.md) | [Play](https://solitaireengine.org/?game=triple_klondike) |
| **Arabella** | `arabella` | 3d: 1–13 triangle (91, Spider build) | 1 to Waste | Unlimited | Kings only | `documented` · `implemented` | [arabella.md](arabella.md) | [Play](https://solitaireengine.org/?game=arabella) |
| **Triple Easthaven** | `triple_easthaven` | 3d: 12 × 3 (36) | 12 to Tableau | None (0) | Any card | `documented` · `implemented` | [triple-easthaven.md](triple-easthaven.md) | [Play](https://solitaireengine.org/?game=triple_easthaven) |
| **Kingsley** | `kingsley` | 1–7 triangle (28, reverse) | 1 to Waste | Unlimited | Aces only | `documented` · `implemented` | [kingsley.md](kingsley.md) | [Play](https://solitaireengine.org/?game=kingsley) |
| **Ace of Hearts** | `ace_of_hearts` | 1–7 open (28, 1 wrap Fnd) | 7 to Tableau | None (0) | Kings only | `documented` · `implemented` | [ace-of-hearts.md](ace-of-hearts.md) | [Play](https://solitaireengine.org/?game=ace_of_hearts) |
| **Brazilian** | `brazilian` | 2d: 10–1 triangle (55) | 10 to Tableau | None (0) | Kings only | `documented` · `implemented` | [brazilian.md](brazilian.md) | [Play](https://solitaireengine.org/?game=brazilian) |
| **Big Bertha** | `big_bertha` | 2d: 15×6 open + 14 Res (8 A→Q + 1 K Fnd) | None *(open)* | None (0) | Any card | `documented` · `implemented` | [big-bertha.md](big-bertha.md) | [Play](https://solitaireengine.org/?game=big_bertha) |
| **Spike** | `spike` | 1–7 triangle + 3 Waste piles | 3 to 3 Wastes | None (0) | Kings only | `documented` · `implemented` | [spike.md](spike.md) | [Play](https://solitaireengine.org/?game=spike) |
| **Swiss** | `swiss` | 9-col ridge `[1..5..1]` (Ace-high) | 1 to Waste | None (0) | Aces only | `documented` · `implemented` | [swiss.md](swiss.md) | [Play](https://solitaireengine.org/?game=swiss) |
| **Steve** | `steve` | 2d: 1–8 open (Spider build) | 8 to Tableau | None (0) | Any card | `documented` · `implemented` | [steve.md](steve.md) | [Play](https://solitaireengine.org/?game=steve) |
| **Quadruple Klondike** | `quadruple_klondike` | 4d: 1–16 triangle (136) | 1 to Waste | Unlimited | Kings only | `documented` · `implemented` | [quadruple-klondike.md](quadruple-klondike.md) | [Play](https://solitaireengine.org/?game=quadruple_klondike) |

---

## Shared Family Architecture

In [games/klondike.eats](../../../games/klondike.eats), all three implemented variants share:
- `klondike_eval()` — baseline foundation + hidden-card heuristic
- `klondike_can_drop(from_z, i, to_z)` — alternating-color tableau drop + suit-up foundation drop
- `klondike_on_turn_end()` — automatic reveal of newly exposed face-down tableau cards
- `klondike_status()` — victory check at 52 foundation cards

Variants override only what diverges: `on_stock_click` (`k1_stock`, `k3_stock`, `easthaven_stock`) and `can_pick` (`klondike_can_pick` vs. `easthaven_can_pick`, which enforces ordered-run verification).
- [Agnes Two](./agnes-two.md) — Two-deck Agnes Bernauer with 10 open triangular columns and 10 row-dealt Reserves.
- [Double Kingsley](./double-kingsley.md) — Two-deck Reverse Klondike on 9 triangular columns.
- [Dumfries](./dumfries.md) — Alternating-color building on same rank or −1 rank, moving single cards or whole columns.
- [Eastcliff](./eastcliff.md) — Single-pass Klondike with any card on empty spaces and re-playable Foundations.
- [Galloway](./galloway.md) — Tighter 7-column cousin of Dumfries.
- [Souter](./souter.md) — One-redeal version of Moving Left.

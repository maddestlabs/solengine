# Spider Family

The **Spider family** is the premier **in-tableau pack-building** lineage: instead of building Aces up onto separate Foundations, players assemble complete **King-to-Ace same-suit sequences directly on the tableau**, which then clear off the board as finished runs `[MoreheadMottSmith1949]`, `[Parlett1979]`.

- **Eatscript Source:** [games/spider.eats](../../../games/spider.eats)
- **Parent Index:** [Game Library](../README.md)

---

## Family Lineage

```mermaid
flowchart LR
    Spider4["Spider 4-Suit (Classic, 2 Decks)"]
    Spider4 --> Spider2["Spider 2-Suit (Windows ME/XP, 2000)"]
    Spider4 --> Spider1["Spider 1-Suit (Introductory)"]
    Spider4 --> Spiderette["Spiderette (1 Deck, 7-Col Klondike Deal)"]
    Spiderette --> Spiderette1["Spiderette One Suit (1 Deck, 1 Suit)"]
    Spiderette --> Spiderette2["Spiderette Two Suits (1 Deck, 2 Suits)"]
    Spiderette --> WillOTheWisp["Will o' the Wisp (1 Deck, 7×3 Deal, 1949)"]
    Spider4 --> Beetle["Beetle (2 Decks, Open Tableau)"]
    Spider4 --> FredsSpider["Fred's Spider (2 Decks, Open 10×5, A→K Fnd)"]
    Spider4 --> SimpleSimon["Simple Simon (1 Deck, Open, No Stock)"]
    SimpleSimon --> SimonJester["Simon Jester (2 Decks, 14-Col Open Triangle)"]
    Spider4 --> MrsMop["Mrs. Mop (2 Decks, 13×8 Open, No Stock)"]
    Spider4 --> Spiderwort["Spiderwort (3 Decks, 13 Cols, 12 Runs)"]
    Spider4 --> BigSpider["Big Spider (3 Decks, 13×6 Symmetric, 12 Runs)"]
    Spider4 --> ChineseSpider["Chinese Spider (4 Decks / 3 Suits, 12×6, 12 Runs)"]
```

---

## Variant Comparison

| Variant | ID | Decks | Suits | Columns | Stock Deals | Difficulty | Status | Doc | Play |
| :--- | :--- | :---: | :---: | :---: | :---: | :--- | :--- | :--- | :---: |
| **Spider (1 Suit)** | `spider_1_suit` | 2 | 1 (♠) | 10 | 5 × 10 | Casual | `documented` · `implemented` | [spider.md](spider.md) | [Play](https://solitaireengine.org/?game=spider_1_suit) |
| **Spider (2 Suits)** | `spider_2_suits` | 2 | 2 (♠ ♥) | 10 | 5 × 10 | Strategic | `documented` · `implemented` | [spider.md](spider.md) | [Play](https://solitaireengine.org/?game=spider_2_suits) |
| **Spider (4 Suits)** | `spider_4_suits` | 2 | 4 | 10 | 5 × 10 | Master | `documented` · `implemented` | [spider.md](spider.md) | [Play](https://solitaireengine.org/?game=spider_4_suits) |
| **Spiderette** | `spiderette` | 1 | 4 | 7 | 3 × 7 + 3 | Tactical | `documented` · `implemented` | [spiderette.md](spiderette.md) | [Play](https://solitaireengine.org/?game=spiderette) |
| **Will o' the Wisp** | `will_o_the_wisp` | 1 | 4 | 7 | 4 × 7 + 3 | Tactical | `documented` · `implemented` | [will-o-the-wisp.md](will-o-the-wisp.md) | [Play](https://solitaireengine.org/?game=will_o_the_wisp) |
| **Beetle** | `beetle` | 2 | 4 | 10 | 6 × 10 *(open)* | Strategic | `documented` · `implemented` | [beetle.md](beetle.md) | [Play](https://solitaireengine.org/?game=beetle) |
| **Simple Simon** | `simple_simon` | 1 | 4 | 10 | None *(open)* | Strategic | `documented` · `implemented` | [simple-simon.md](simple-simon.md) | [Play](https://solitaireengine.org/?game=simple_simon) |
| **Mrs. Mop** | `mrs_mop` | 2 | 4 | 13 | None *(open)* | Master | `documented` · `implemented` | [mrs-mop.md](mrs-mop.md) | [Play](https://solitaireengine.org/?game=mrs_mop) |
| **Spiderwort** | `spiderwort` | 3 | 4 | 13 | 6 × 13 + 7 | Master | `documented` · `implemented` | [spiderwort.md](spiderwort.md) | [Play](https://solitaireengine.org/?game=spiderwort) |
| **Black Widow** | `black_widow` | 2 | 10 (4×6 + 6×5) | Any suit (any descending run moves) | 0 | `documented` · `implemented` | [black-widow.md](black-widow.md) | [Play](https://solitaireengine.org/?game=black_widow) |
| **SpiderCells** | `spidercells` | 1 | 4 | 8 + 4 Cells | None *(open)* | Strategic | `documented` · `implemented` | [spidercells.md](spidercells.md) | [Play](https://solitaireengine.org/?game=spidercells) |
| **Spidike** | `spidike` | 1 | 4 | 7 (1–7) | 3 × 7 + 3 | Tactical | `documented` · `implemented` | [spidike.md](spidike.md) | [Play](https://solitaireengine.org/?game=spidike) |
| **Tarantula** | `tarantula` | 2 | 4 | 10 | 5 × 10 *(same-color runs)* | Tactical | `documented` · `implemented` | [tarantula.md](tarantula.md) | [Play](https://solitaireengine.org/?game=tarantula) |
| **Spiderette One Suit** | `spiderette_one_suit` | 1 | 1 (♠) | 7 | 3 × 7 + 3 | Casual | `documented` · `implemented` | [spiderette-one-suit.md](spiderette-one-suit.md) | [Play](https://solitaireengine.org/?game=spiderette_one_suit) |
| **Spiderette Two Suits** | `spiderette_two_suits` | 1 | 2 (♠ ♥) | 7 | 3 × 7 + 3 | Tactical | `documented` · `implemented` | [spiderette-two-suits.md](spiderette-two-suits.md) | [Play](https://solitaireengine.org/?game=spiderette_two_suits) |
| **Fred's Spider** | `freds_spider` | 2 | 4 | 10 | 5 × 10 + 4 *(open, A→K Fnd)* | Tactical | `documented` · `implemented` | [freds-spider.md](freds-spider.md) | [Play](https://solitaireengine.org/?game=freds_spider) |
| **Simon Jester** | `simon_jester` | 2 | 4 | 14 | None *(open triangle)* | Strategic | `documented` · `implemented` | [simon-jester.md](simon-jester.md) | [Play](https://solitaireengine.org/?game=simon_jester) |
| **Big Spider** | `big_spider` | 3 | 4 | 13 | 6 × 13 | Master | `documented` · `implemented` | [big-spider.md](big-spider.md) | [Play](https://solitaireengine.org/?game=big_spider) |
| **Chinese Spider** | `chinese_spider` | 4 *(3 suits)* | 3 (♠ ♥ ♦) | 12 | 7 × 12 | Strategic | `documented` · `implemented` | [chinese-spider.md](chinese-spider.md) | [Play](https://solitaireengine.org/?game=chinese_spider) |
| **Trillium** | `trillium` | 2 | 4 *(alt-color)* | 13 | 4 × 13 *(D-U-D-U)* | Tactical | `documented` · `implemented` | [trillium.md](trillium.md) | [Play](https://solitaireengine.org/?game=trillium) |
| **Lily** | `lily` | 2 | 4 *(alt-color, K empty)* | 13 | 4 × 13 *(D-U-D-U)* | Strategic | `documented` · `implemented` | [lily.md](lily.md) | [Play](https://solitaireengine.org/?game=lily) |
| **Fair Maids** | `fair_maids` | 1 | 4 *(alt-color runs)* | 7 | 3 × 7 + 3 | Tactical | `documented` · `implemented` | [fair-maids.md](fair-maids.md) | [Play](https://solitaireengine.org/?game=fair_maids) |
| **Incompatibility** | `incompatibility` | 2 | 4 *(open 10×5, A→K Fnd, skip empty)* | 10 | Row-deal *(non-empty)* | Tactical | `documented` · `implemented` | [incompatibility.md](incompatibility.md) | [Play](https://solitaireengine.org/?game=incompatibility) |
| **Manx** | `manx` | 1 | 4 *(any-suit wrap K→A + 1 Tail)* | 4 | 12 × 4 | Strategic | `documented` · `implemented` | [manx.md](manx.md) | [Play](https://solitaireengine.org/?game=manx) |

---

## Shared Family Architecture

In [games/spider.eats](../../../games/spider.eats), all nine variants share a single parameterized rule engine:
- `spider_can_pick(t_start, t_end, z, i)` ([L34-L45](../../../games/spider.eats#L34-L45)) — permits picking a single card or any face-up **descending same-suit** sequence.
- `spider_can_drop(t_start, t_end, from_z, i, to_z)` ([L47-L55](../../../games/spider.eats#L47-L55)) — allows dropping onto any card one rank higher (regardless of suit) or onto any empty column.
- `spider_on_stock(t_start, t_end, allow_empty)` ([L57-L72](../../../games/spider.eats#L57-L72)) — deals 1 face-up card to each column; requires all columns non-empty when `allow_empty` is `False` (set `True` for **Beetle**).
- `spider_on_turn_end(f_start, f_end, t_start, t_end)` ([L74-L103](../../../games/spider.eats#L74-L103)) — automatically sweeps completed 13-card K→A same-suit runs to Foundations (`+100` score) and flips newly exposed face-down cards.
- [Long Tail](./long-tail.md) — Single-deck Spider on 5 tableau columns with a shared Reserve pile.
- [Microbe](./microbe.md) — Two-deck alternating-color Spider on 11 columns of 4.
- [Miss Muffet](./miss-muffet.md) — Tighter 10-column variant of Curds and Whey.
- [Spider Web](./spider-web.md) — One-deck open Spider on 7 columns with 1 FreeCell.
- [Trapdoor Spider](./trapdoor-spider.md) — Two-deck Spider with 10 Trapdoor Reserves.

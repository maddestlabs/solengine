# SolEngine Game Library

This directory is the **canonical, research-backed documentation** for every solitaire game in SolEngine — covering verified histories, primary references, formal rules, rule-ambiguity resolutions, Eatscript implementation mappings, and solver considerations.

- **Master Concordance Catalog (JSON):** [catalog.json](catalog.json) *(canonical IDs, aliases, SolEngine status, and cross-engine links to Pretty Good Solitaire, Solitaire Forever II, BVS, PySolFC)*
- **Master Bibliography:** [REFERENCES.md](REFERENCES.md)
- **Game Spec Template:** [_TEMPLATE.md](_TEMPLATE.md)
- **Eatscript Format Spec:** [../eats-v2-revamp.md](../eats-v2-revamp.md)

---

## Status Legend

| Badge | Meaning |
| :---: | :--- |
| `documented` | Full research-backed spec with citations & solver analysis completed in `docs/games/` |
| `implemented` | Playable `.eats` definition exists in [games/](../../games/) (full doc pending) |
| `solver-tuned` | Documented, implemented, and heuristic/solver validated against benchmarks |
| `planned` | Researched or queued for future implementation |
| `superseded` | Retired ID folded into a newer game (see `superseded_by` in `catalog.json`) |

---

## Family Taxonomy & Lineage Overview

SolEngine organizes games into **structural families** modeled after classic patience taxonomies (`[Parlett1979]`, `[MoreheadMottSmith1949]`), matching the consolidated `.eats` family files in [games/](../../games/).

```mermaid
flowchart LR
    Root["SolEngine Game Library"]

    Root --> Builders["Builders (Tableau-to-Foundation)"]
    Root --> PackBuilders["Pack / Sequence Builders"]
    Root --> Pairing["Pairing & Addition"]
    Root --> Sequence["Sequence & Compression"]
    Root --> Modern["Memory & Modern"]

    Builders --> Klondike["Klondike Family"]
    Builders --> FreeCell["FreeCell / Open Cells"]
    Builders --> Canfield["Canfield / Reserve"]
    Builders --> FortyThieves["Forty Thieves (2-Deck)"]
    Builders --> Yukon["Yukon / Free-Pick"]
    Builders --> BakersDozen["Baker's Dozen"]
    Builders --> Fan["Fan / La Belle Lucie"]

    PackBuilders --> Spider["Spider Family"]
    PackBuilders --> Scorpion["Scorpion Family"]

    Pairing --> Pyramid["Pyramid Family"]
    Pairing --> SimpleAdd["Simple Addition"]
    Pairing --> SimplePairs["Simple Pairs"]

    Sequence --> Golf["Golf / Sequential"]
    Sequence --> Accordion["Accordion / Compression"]

    Modern --> Memory["Memory Family"]
    Modern --> Scoundrel["Scoundrel (Roguelike)"]
```

---

## Complete Game Tree (53 Implemented across 22 Families)

### 1. Builders (Tableau-to-Foundation)

- **[Klondike Family](klondike/README.md)** — [games/klondike.eats](../../games/klondike.eats)
  - **[Klondike (Draw 1)](klondike/klondike.md)** (`klondike_draw_1`) — `documented` · `implemented`
  - **[Klondike (Draw 3)](klondike/klondike.md)** (`klondike_draw_3`) — `documented` · `implemented`
  - **[Easthaven](klondike/easthaven.md)** (`easthaven`) — `documented` · `implemented`
- **[FreeCell Family](freecell/README.md)** — [games/freecell.eats](../../games/freecell.eats)
  - **[Baker's Game](freecell/bakers-game.md)** (`bakers_game`) — `documented` · `implemented`
  - **[FreeCell](freecell/freecell.md)** (`freecell`) — `documented` · `implemented`
  - **[Eight Off](freecell/eight-off.md)** (`eight_off`) — `documented` · `implemented`
  - **[Seahaven Towers](freecell/seahaven-towers.md)** (`seahaven_towers`) — `documented` · `implemented`
  - **[Penguin](freecell/penguin.md)** (`penguin`) — `documented` · `implemented`
- **[Yukon Family](yukon/README.md)** — [games/yukon.eats](../../games/yukon.eats)
  - **[Yukon](yukon/yukon.md)** (`yukon`) — `documented` · `implemented`
  - **[Russian Solitaire](yukon/russian-solitaire.md)** (`russian_solitaire`) — `documented` · `implemented`
- **[Canfield Family](canfield/README.md)** — [games/canfield.eats](../../games/canfield.eats)
  - **[Canfield](canfield/canfield.md)** (`canfield`) — `documented` · `implemented`
  - **[Rainbow](canfield/rainbow.md)** (`rainbow`) — `documented` · `implemented`
- **[Forty Thieves Family](forty-thieves/README.md)** — [games/forty_thieves.eats](../../games/forty_thieves.eats)
  - **[Forty Thieves](forty-thieves/forty-thieves.md)** (`forty_thieves`) — `documented` · `implemented`
- **Baker's Dozen Family** — [games/bakers_dozen.eats](../../games/bakers_dozen.eats)
  - **[Baker's Dozen](bakers-dozen/bakers-dozen.md)** (`bakers_dozen`) — `documented` · `implemented`
- **[Fan Family](fan/README.md)** — [games/fan.eats](../../games/fan.eats)
  - **[La Belle Lucie](fan/la-belle-lucie.md)** (`la_belle_lucie`) — `documented` · `implemented`
  - **[The Fan](fan/the-fan.md)** (`the_fan`) — `documented` · `implemented`
  - **[Cruel](fan/cruel.md)** (`cruel`) — `documented` · `implemented`
- **Calculation Family** — [games/calculation.eats](../../games/calculation.eats)
  - **[Calculation](calculation/calculation.md)** (`calculation`) — `documented` · `implemented`
- **Flower Garden Family** — [games/flower_garden.eats](../../games/flower_garden.eats)
  - **[Flower Garden](flower-garden/flower-garden.md)** (`flower_garden`) — `documented` · `implemented`
- **Auld Lang Syne Family** — [games/sir_tommy.eats](../../games/sir_tommy.eats)
  - **[Auld Lang Syne](auld-lang-syne/auld-lang-syne.md)** (`auld_lang_syne`) — `documented` · `implemented`

### 2. Pack / In-Tableau Sequence Builders

- **[Spider Family](spider/README.md)** — [games/spider.eats](../../games/spider.eats)
  - **[Spider (1 Suit)](spider/spider.md)** (`spider_1_suit`) — `documented` · `implemented`
  - **[Spider (2 Suits)](spider/spider.md)** (`spider_2_suits`) — `documented` · `implemented`
  - **[Spider (4 Suits)](spider/spider.md)** (`spider_4_suits`) — `documented` · `implemented`
  - **[Spiderette](spider/spiderette.md)** (`spiderette`) — `documented` · `implemented`
- **[Scorpion Family](scorpion/README.md)** — [games/scorpion.eats](../../games/scorpion.eats)
  - **[Scorpion](scorpion/scorpion.md)** (`scorpion`) — `documented` · `implemented`
  - **[Wasp](scorpion/wasp.md)** (`wasp`) — `documented` · `implemented`

### 3. Pairing & Addition

- **[Pyramid Family](pyramid/README.md)** — [games/pyramid.eats](../../games/pyramid.eats)
  - **[Pyramid](pyramid/pyramid.md)** (`pyramid`) — `documented` · `implemented`
  - **[Giza](pyramid/giza.md)** (`giza`) — `documented` · `implemented`
- **[Simple Addition Family](simple-addition/README.md)** — [games/simple_addition.eats](../../games/simple_addition.eats)
  - **[Block Ten](simple-addition/block-ten.md)** (`block_ten`) — `documented` · `implemented`
  - **[Elevens](simple-addition/elevens.md)** (`elevens`) — `documented` · `implemented`
  - **[Thirteens](simple-addition/thirteens.md)** (`thirteens`) — `documented` · `implemented`
  - **[Fourteens](simple-addition/fourteens.md)** (`fourteens`) — `documented` · `implemented`
- **[Simple Pairs Family](simple-pairs/README.md)** — [games/simple_pairs.eats](../../games/simple_pairs.eats)
  - **[Simple Pairs](simple-pairs/simple-pairs.md)** (`simple_pairs`) — `documented` · `implemented`
  - **[Monte Carlo](simple-pairs/monte-carlo.md)** (`monte_carlo`) — `documented` · `implemented`
  - **[Nestor](simple-pairs/nestor.md)** (`nestor`) — `documented` · `implemented`
  - **[Doublets](simple-pairs/doublets.md)** (`doublets`) — `documented` · `implemented`
- **Aces Up Family** — [games/aces_up.eats](../../games/aces_up.eats)
  - **[Aces Up](aces-up/aces-up.md)** (`aces_up`) — `documented` · `implemented`

### 4. Sequential & Compression

- **[Golf Family](golf/README.md)** — [games/golf.eats](../../games/golf.eats)
  - **[Golf](golf/golf.md)** (`golf`) — `documented` · `implemented`
  - **[TriPeaks](golf/tri-peaks.md)** (`tri_peaks`) — `documented` · `implemented`
  - **[Clockwork Dial](golf/clockwork-dial.md)** (`clockwork_dial`) — `documented`
  - **[Black Hole](golf/black-hole.md)** (`black_hole`) — `documented` · `implemented`
- **[Accordion Family](accordion/README.md)** — [games/accordion.eats](../../games/accordion.eats)
  - **[Accordion](accordion/accordion.md)** (`accordion`) — `documented` · `implemented`
  - **[Accordion (32-Card)](accordion/accordion-32.md)** (`accordion_32`) — `documented` · `implemented`
  - **[Betrothal](accordion/betrothal.md)** (`betrothal`) — `documented` · `implemented`
- **Gaps Family** — [games/gaps.eats](../../games/gaps.eats)
  - **[Gaps](gaps/gaps.md)** (`gaps`) — `documented` · `implemented`

### 5. Memory & Modern Solitaires

- **[Memory Family](memory/README.md)** — [games/memory.eats](../../games/memory.eats)
  - **[Memory](memory/memory.md)** (`memory`) — `documented` · `implemented`
  - **[Memory (4x4)](memory/memory.md)** (`memory_4x4`) — `documented` · `implemented`
  - **[Memory (13x4)](memory/memory.md)** (`memory_13x4`) — `documented` · `implemented`
  - **[Memory (Figure-8)](memory/memory.md)** (`memory_figure8`) — `documented`
  - **[Clockwork Memory](memory/memory.md)** (`clockwork_memory`) — `documented`
- **[Scoundrel Family](scoundrel/README.md)** — [games/scoundrel.eats](../../games/scoundrel.eats)
  - **[Scoundrel](scoundrel/scoundrel.md)** (`scoundrel`) — `documented` · `implemented`
  - **[Scoundrel in Training](scoundrel/scoundrel-in-training.md)** (`scoundrel_in_training`) — `documented` · `implemented`
- **Poker Squares Family** — [games/poker_squares.eats](../../games/poker_squares.eats)
  - **[Poker Squares](poker-squares/poker-squares.md)** (`poker_squares`) — `documented` · `implemented`

---

## Doc-First Workflow for Expanding the Library

When adding a new game (or backfilling an existing one):

1. **Verify & Cite:** Research the game's print history, rule variants, and solver literature; add any new sources to [REFERENCES.md](REFERENCES.md).
2. **Draft the Spec:** Copy [_TEMPLATE.md](_TEMPLATE.md) into `docs/games/<family>/<game>.md` and fill out all sections, explicitly documenting rule conventions and solver considerations.
3. **Implement / Tune in Eatscript:** Build or refine the game in `games/<family>.eats` and align its `eval_heuristic` with the documented solver profile.
4. **Update the Tree:** Add or update the game's entry and status badge in both `docs/games/<family>/README.md` and this index.

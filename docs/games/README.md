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

<!-- AUTO-GENERATED:GAME_TREE:START -->
## Complete Game Tree (200+ Games)

> _Auto-generated from [catalog.json](catalog.json) via `python tools/sync_docs.py`. Do not hand-edit this section._

- **52 Pickup** (2) — [games/fifty_two_pickup.eats](../../games/fifty_two_pickup.eats)
  - **[52 Pickup](52-card-pickup/fifty-two-card-pickup.md)** (`fifty_two_card_pickup`) — `documented` · `implemented`
  - **[52 Sort](52-card-pickup/fifty-two-sort.md)** (`fifty_two_sort`) — `documented` · `implemented`
- **[Accordion](accordion/README.md)** (3) — [games/accordion.eats](../../games/accordion.eats)
  - **[Accordion](accordion/accordion.md)** (`accordion`) — `documented` · `implemented`
  - **[Accordion (32-Card)](accordion/accordion-32.md)** (`accordion_32`) — `documented` · `implemented`
  - **[Betrothal](accordion/betrothal.md)** (`betrothal`) — `documented` · `implemented`
- **Aces and Kings** (1) — [games/aces_and_kings.eats](../../games/aces_and_kings.eats)
  - **[Aces and Kings](aces-and-kings/aces-and-kings.md)** (`aces_and_kings`) — `documented` · `implemented`
- **Aces Up** (2) — [games/aces_up.eats](../../games/aces_up.eats)
  - **[Aces Up](aces-up/aces-up.md)** (`aces_up`) — `documented` · `implemented`
  - **[Perpetual Motion](aces-up/perpetual-motion.md)** (`perpetual_motion`) — `documented` · `implemented`
- **Algerian** (3) — [games/algerian.eats](../../games/algerian.eats)
  - **[Algerian](algerian/algerian.md)** (`algerian`) — `documented` · `implemented`
  - **[British Square](algerian/british-square.md)** (`british_square`) — `documented` · `implemented`
  - **[Carthage](algerian/carthage.md)** (`carthage`) — `documented` · `implemented`
- **Alhambra** (2) — [games/alhambra.eats](../../games/alhambra.eats)
  - **[Alhambra](alhambra/alhambra.md)** (`alhambra`) — `documented` · `implemented`
  - **[Granada](alhambra/granada.md)** (`granada`) — `documented` · `implemented`
- **Amazons** (2) — [games/amazons.eats](../../games/amazons.eats)
  - **[Amazons](amazons/amazons.md)** (`amazons`) — `documented` · `implemented`
  - **[Persian Patience](amazons/persian-patience.md)** (`persian_patience`) — `documented` · `implemented`
- **[Archway](archway/README.md)** (2) — [games/archway.eats](../../games/archway.eats)
  - **[Archway](archway/archway.md)** (`archway`) — `documented` · `implemented`
  - **[Relaxed Archway](archway/relaxed-archway.md)** (`relaxed_archway`) — `documented` · `implemented`
- **Auld Lang Syne** (1) — [games/sir_tommy.eats](../../games/sir_tommy.eats)
  - **[Auld Lang Syne](auld-lang-syne/auld-lang-syne.md)** (`auld_lang_syne`) — `documented` · `implemented`
- **Backbone** (1) — [games/backbone.eats](../../games/backbone.eats)
  - **[Backbone](backbone/backbone.md)** (`backbone`) — `documented` · `implemented`
- **Baker's Dozen** (5) — [games/bakers_dozen.eats](../../games/bakers_dozen.eats)
  - **[Baker's Dozen](bakers-dozen/bakers-dozen.md)** (`bakers_dozen`) — `documented` · `implemented`
  - **[Castles in Spain](bakers-dozen/castles-in-spain.md)** (`castles_in_spain`) — `documented` · `implemented`
  - **[Good Measure](bakers-dozen/good-measure.md)** (`good_measure`) — `documented` · `implemented`
  - **[Portuguese Solitaire](bakers-dozen/portuguese-solitaire.md)** (`portuguese_solitaire`) — `documented` · `implemented`
  - **[Spanish Patience](bakers-dozen/spanish-patience.md)** (`spanish_patience`) — `documented` · `implemented`
- **[Beleaguered Castle](beleaguered-castle/README.md)** (10) — [games/beleaguered_castle.eats](../../games/beleaguered_castle.eats)
  - **[Beleaguered Castle](beleaguered-castle/beleaguered-castle.md)** (`beleaguered_castle`) — `documented` · `implemented`
  - **[British Constitution](beleaguered-castle/british-constitution.md)** (`british_constitution`) — `documented` · `implemented`
  - **[Chessboard](beleaguered-castle/chessboard.md)** (`chessboard`) — `documented` · `implemented`
  - **[Citadel](beleaguered-castle/citadel.md)** (`citadel`) — `documented` · `implemented`
  - **[Fortress](beleaguered-castle/fortress.md)** (`fortress`) — `documented` · `implemented`
  - **[Martha](beleaguered-castle/martha.md)** (`martha`) — `documented` · `implemented`
  - **[Raglan](beleaguered-castle/raglan.md)** (`raglan`) — `documented` · `implemented`
  - **[Stonewall](beleaguered-castle/stonewall.md)** (`stonewall`) — `documented` · `implemented`
  - **[Streets and Alleys](beleaguered-castle/streets-and-alleys.md)** (`streets_and_alleys`) — `documented` · `implemented`
  - **[Tableau](beleaguered-castle/tableau.md)** (`tableau`) — `documented` · `implemented`
- **Bisley** (2) — [games/bisley.eats](../../games/bisley.eats)
  - **[Bisley](bisley/bisley.md)** (`bisley`) — `documented` · `implemented`
  - **[Sixes and Sevens](bisley/sixes-and-sevens.md)** (`sixes_and_sevens`) — `documented` · `implemented`
- **Bowling** (1) — [games/bowling.eats](../../games/bowling.eats)
  - **[Bowling Solitaire](bowling/bowling-solitaire.md)** (`bowling_solitaire`) — `documented` · `implemented`
- **[Braid](braid/README.md)** (2) — [games/braid.eats](../../games/braid.eats)
  - **[Braid](braid/braid.md)** (`braid`) — `documented` · `implemented`
  - **[Long Braid](braid/long-braid.md)** (`long_braid`) — `documented` · `implemented`
- **Calculation** (7) — [games/calculation.eats](../../games/calculation.eats)
  - **[Appreciate](calculation/appreciate.md)** (`appreciate`) — `documented` · `implemented`
  - **[Betsy Ross](calculation/betsy-ross.md)** (`betsy_ross`) — `documented` · `implemented`
  - **[Birthday](calculation/birthday.md)** (`birthday`) — `documented` · `implemented`
  - **[Calculation](calculation/calculation.md)** (`calculation`) — `documented` · `implemented`
  - **[Imaginary Thirteen](calculation/imaginary-thirteen.md)** (`imaginary_thirteen`) — `documented` · `implemented`
  - **[Jubilee](calculation/jubilee.md)** (`jubilee`) — `documented` · `implemented`
  - **[One234](calculation/one234.md)** (`one234`) — `documented` · `implemented`
- **[Canfield](canfield/README.md)** (13) — [games/canfield.eats](../../games/canfield.eats)
  - **[Acme](canfield/acme.md)** (`acme`) — `documented` · `implemented`
  - **[American Toad](canfield/american-toad.md)** (`american_toad`) — `documented` · `implemented`
  - **[Canfield](canfield/canfield.md)** (`canfield`) — `documented` · `implemented`
  - **[Chameleon](canfield/chameleon.md)** (`chameleon`) — `documented` · `implemented`
  - **[Double Canfield](canfield/double-canfield.md)** (`double_canfield`) — `documented` · `implemented`
  - **[Duchess](canfield/duchess.md)** (`duchess`) — `documented` · `implemented`
  - **[Eagle Wing](canfield/eagle-wing.md)** (`eagle_wing`) — `documented` · `implemented`
  - **[Gate](canfield/gate.md)** (`gate`) — `documented` · `implemented`
  - **[Rainbow](canfield/rainbow.md)** (`rainbow`) — `documented` · `implemented`
  - **[Saratoga Canfield](canfield/saratoga-canfield.md)** (`saratoga_canfield`) — `documented` · `implemented`
  - **[Seven Devils](canfield/seven-devils.md)** (`seven_devils`) — `documented` · `implemented`
  - **[Storehouse](canfield/storehouse.md)** (`storehouse`) — `documented` · `implemented`
  - **[Superior Canfield](canfield/superior-canfield.md)** (`superior_canfield`) — `documented` · `implemented`
- **[Carpet](carpet/README.md)** (7) — [games/carpet.eats](../../games/carpet.eats)
  - **[Carpet](carpet/carpet.md)** (`carpet`) — `documented` · `implemented`
  - **[Casket](carpet/casket.md)** (`casket`) — `documented` · `implemented`
  - **[Four Winds](carpet/four-winds.md)** (`four_winds`) — `documented` · `implemented`
  - **[Grand Duchess](carpet/grand-duchess.md)** (`grand_duchess`) — `documented` · `implemented`
  - **[Indian Carpet](carpet/indian-carpet.md)** (`indian_carpet`) — `documented` · `implemented`
  - **[Parisienne](carpet/parisienne.md)** (`parisienne`) — `documented` · `implemented`
  - **[Persian Rug](carpet/persian-rug.md)** (`persian_rug`) — `documented` · `implemented`
- **[Clock](clock/README.md)** (6) — [games/clock.eats](../../games/clock.eats)
  - **[Big Ben](clock/big-ben.md)** (`big_ben`) — `documented` · `implemented`
  - **[Clock Patience](clock/clock-patience.md)** (`clock_patience`) — `documented` · `implemented`
  - **[German Clock](clock/german-clock.md)** (`german_clock`) — `documented` · `implemented`
  - **[Grandfather's Clock](clock/grandfathers-clock.md)** (`grandfathers_clock`) — `documented` · `implemented`
  - **[Hide-and-Seek](clock/hide-and-seek.md)** (`hide_and_seek`) — `documented` · `implemented`
  - **[Watch](clock/watch.md)** (`watch`) — `documented` · `implemented`
- **Crazy Quilt** (1) — [games/carpet.eats](../../games/carpet.eats)
  - **[Crazy Quilt](crazy-quilt/crazy-quilt.md)** (`crazy_quilt`) — `documented` · `implemented`
- **Crescent** (1) — [games/crescent.eats](../../games/crescent.eats)
  - **[Crescent](crescent/crescent.md)** (`crescent`) — `documented` · `implemented`
- **Cribbage Squares** (2) — [games/cribbage_squares.eats](../../games/cribbage_squares.eats)
  - **[Cribbage Solitaire](cribbage-squares/cribbage-solitaire.md)** (`cribbage_solitaire`) — `documented` · `implemented`
  - **[Cribbage Squares](cribbage-squares/cribbage-squares.md)** (`cribbage_squares`) — `documented` · `implemented`
- **[Fan](fan/README.md)** (13) — [games/fan.eats](../../games/fan.eats)
  - **[Belvedere](fan/belvedere.md)** (`belvedere`) — `documented` · `implemented`
  - **[Bristol](fan/bristol.md)** (`bristol`) — `documented` · `implemented`
  - **[Cruel](fan/cruel.md)** (`cruel`) — `documented` · `implemented`
  - **[House in the Woods](fan/house-in-the-woods.md)** (`house_in_the_woods`) — `documented` · `implemented`
  - **[House on the Hill](fan/house-on-the-hill.md)** (`house_on_the_hill`) — `documented` · `implemented`
  - **[La Belle Lucie](fan/la-belle-lucie.md)** (`la_belle_lucie`) — `documented` · `implemented`
  - **[Perseverance](fan/perseverance.md)** (`perseverance`) — `documented` · `implemented`
  - **[Päckchen](fan/paeckchen.md)** (`paeckchen`) — `documented` · `implemented`
  - **[Shamrocks](fan/shamrocks.md)** (`shamrocks`) — `documented` · `implemented`
  - **[Super Flower Garden](fan/super-flower-garden.md)** (`super_flower_garden`) — `documented` · `implemented`
  - **[The Fan](fan/the-fan.md)** (`the_fan`) — `documented` · `implemented`
  - **[Three Shuffles and a Draw](fan/three-shuffles-and-a-draw.md)** (`three_shuffles_and_a_draw`) — `documented` · `implemented`
  - **[Trefoil](fan/trefoil.md)** (`trefoil`) — `documented` · `implemented`
- **Flower Garden** (3) — [games/flower_garden.eats](../../games/flower_garden.eats)
  - **[Brigade](flower-garden/brigade.md)** (`brigade`) — `documented` · `implemented`
  - **[Flower Garden](flower-garden/flower-garden.md)** (`flower_garden`) — `documented` · `implemented`
  - **[Wildflower](flower-garden/wildflower.md)** (`wildflower`) — `documented` · `implemented`
- **Forge** (1) — [games/forge.eats](../../games/forge.eats)
  - **[Solitaire Forge](forge/solitaire-forge.md)** (`solitaire_forge`) — `documented` · `implemented`
- **[Forty Thieves](forty-thieves/README.md)** (26) — [games/forty_thieves.eats](../../games/forty_thieves.eats)
  - **[Big Forty](forty-thieves/big-forty.md)** (`big_forty`) — `documented` · `implemented`
  - **[Blockade](forty-thieves/blockade.md)** (`blockade`) — `documented` · `implemented`
  - **[Busy Aces](forty-thieves/busy-aces.md)** (`busy_aces`) — `documented` · `implemented`
  - **[Congress](forty-thieves/congress.md)** (`congress`) — `documented` · `implemented`
  - **[Corona](forty-thieves/corona.md)** (`corona`) — `documented` · `implemented`
  - **[Deuces](forty-thieves/deuces.md)** (`deuces`) — `documented` · `implemented`
  - **[Diplomat](forty-thieves/diplomat.md)** (`diplomat`) — `documented` · `implemented`
  - **[Downing Street](forty-thieves/downing-street.md)** (`downing_street`) — `documented` · `implemented`
  - **[Dress Parade](forty-thieves/dress-parade.md)** (`dress_parade`) — `documented` · `implemented`
  - **[Emperor](forty-thieves/emperor.md)** (`emperor`) — `documented` · `implemented`
  - **[Fortune's Favor](forty-thieves/fortunes-favor.md)** (`fortunes_favor`) — `documented` · `implemented`
  - **[Forty Thieves](forty-thieves/forty-thieves.md)** (`forty_thieves`) — `documented` · `implemented`
  - **[Indian](forty-thieves/indian.md)** (`indian`) — `documented` · `implemented`
  - **[Josephine](forty-thieves/josephine.md)** (`josephine`) — `documented` · `implemented`
  - **[Limited](forty-thieves/limited.md)** (`limited`) — `documented` · `implemented`
  - **[Lucas](forty-thieves/lucas.md)** (`lucas`) — `documented` · `implemented`
  - **[Maria](forty-thieves/maria.md)** (`maria`) — `documented` · `implemented`
  - **[Napoleon's Square](forty-thieves/napoleons-square.md)** (`napoleons_square`) — `documented` · `implemented`
  - **[Number Ten](forty-thieves/number-ten.md)** (`number_ten`) — `documented` · `implemented`
  - **[Rank and File](forty-thieves/rank-and-file.md)** (`rank_and_file`) — `documented` · `implemented`
  - **[Red and Black](forty-thieves/red-and-black.md)** (`red_and_black`) — `documented` · `implemented`
  - **[Roosevelt at San Juan](forty-thieves/roosevelt-at-san-juan.md)** (`roosevelt_at_san_juan`) — `documented` · `implemented`
  - **[Rouge et Noir](forty-thieves/rouge-et-noir.md)** (`rouge_et_noir`) — `documented` · `implemented`
  - **[Six By Six](forty-thieves/six-by-six.md)** (`six_by_six`) — `documented` · `implemented`
  - **[Sixty Thieves](forty-thieves/sixty-thieves.md)** (`sixty_thieves`) — `documented` · `implemented`
  - **[Streets](forty-thieves/streets.md)** (`streets`) — `documented` · `implemented`
- **[Four Seasons](four-seasons/README.md)** (7) — [games/four_seasons.eats](../../games/four_seasons.eats)
  - **[Czarina](four-seasons/czarina.md)** (`czarina`) — `documented` · `implemented`
  - **[Florentine Patience](four-seasons/florentine-patience.md)** (`florentine_patience`) — `documented` · `implemented`
  - **[Four Corners](four-seasons/four-corners.md)** (`four_corners`) — `documented` · `implemented`
  - **[Four Seasons](four-seasons/four-seasons.md)** (`four_seasons`) — `documented` · `implemented`
  - **[Kings in the Corners](four-seasons/kings-in-the-corners.md)** (`kings_in_the_corners`) — `documented` · `implemented`
  - **[Simplicity](four-seasons/simplicity.md)** (`simplicity`) — `documented` · `implemented`
  - **[The Plot](four-seasons/the-plot.md)** (`the_plot`) — `documented` · `implemented`
- **[FreeCell](freecell/README.md)** (7) — [games/freecell.eats](../../games/freecell.eats), [games/miss_milligan.eats](../../games/miss_milligan.eats)
  - **[Baker's Game](freecell/bakers-game.md)** (`bakers_game`) — `documented` · `implemented`
  - **[Eight Off](freecell/eight-off.md)** (`eight_off`) — `documented` · `implemented`
  - **[FreeCell](freecell/freecell.md)** (`freecell`) — `documented` · `implemented`
  - **[Milligan Cell](freecell/milligan-cell.md)** (`milligan_cell`) — `documented` · `implemented`
  - **[Penguin](freecell/penguin.md)** (`penguin`) — `documented` · `implemented`
  - **[Seahaven Towers](freecell/seahaven-towers.md)** (`seahaven_towers`) — `documented` · `implemented`
  - **[Stalactites](freecell/stalactites.md)** (`stalactites`) — `documented` · `implemented`
- **[Gaps](gaps/README.md)** (4) — [games/gaps.eats](../../games/gaps.eats)
  - **[Addiction](gaps/addiction.md)** (`addiction`) — `documented` · `implemented`
  - **[Gaps](gaps/gaps.md)** (`gaps`) — `documented` · `implemented`
  - **[Maze](gaps/maze.md)** (`maze`) — `documented` · `implemented`
  - **[Pas de Deux](gaps/pas-de-deux.md)** (`pas_de_deux`) — `documented` · `implemented`
- **[Golf](golf/README.md)** (7) — [games/golf.eats](../../games/golf.eats)
  - **[Black Hole](golf/black-hole.md)** (`black_hole`) — `documented` · `implemented`
  - **[Black Hole Infinite](golf/black-hole-infinite.md)** (`black_hole_infinite`) — `documented` · `implemented`
  - **[Golf](golf/golf.md)** (`golf`) — `documented` · `implemented`
  - **[Putt Putt](golf/putt-putt.md)** (`putt_putt`) — `documented` · `implemented`
  - **[Pyramid Golf](golf/pyramid-golf.md)** (`pyramid_golf`) — `documented` · `implemented`
  - **[TriPeaks](golf/tri-peaks.md)** (`tri_peaks`) — `documented` · `implemented`
  - **[TriPeaks Infinite](golf/tri-peaks-infinite.md)** (`tri_peaks_infinite`) — `documented` · `implemented`
- **[Hit or Miss](hit-or-miss/README.md)** (6) — [games/hit_or_miss.eats](../../games/hit_or_miss.eats)
  - **[Frustration](hit-or-miss/frustration.md)** (`frustration`) — `documented` · `implemented`
  - **[Heads and Tails](hit-or-miss/heads-and-tails.md)** (`heads_and_tails`) — `documented` · `implemented`
  - **[Herz zu Herz](hit-or-miss/herz-zu-herz.md)** (`herz_zu_herz`) — `documented` · `implemented`
  - **[Hit or Miss](hit-or-miss/hit-or-miss.md)** (`hit_or_miss`) — `documented` · `implemented`
  - **[Knockout](hit-or-miss/knockout.md)** (`knockout`) — `documented` · `implemented`
  - **[Royal Flush](hit-or-miss/royal-flush.md)** (`royal_flush`) — `documented` · `implemented`
- **King's Audience** (2) — [games/kings_audience.eats](../../games/kings_audience.eats)
  - **[King's Audience](kings-audience/kings-audience.md)** (`kings_audience`) — `documented` · `implemented`
  - **[Rosamund's Bower](kings-audience/rosamunds-bower.md)** (`rosamunds_bower`) — `documented` · `implemented`
- **[Klondike](klondike/README.md)** (16) — [games/klondike.eats](../../games/klondike.eats)
  - **[Agnes](klondike/agnes.md)** (`agnes`) — `documented` · `implemented`
  - **[Batsford](klondike/batsford.md)** (`batsford`) — `documented` · `implemented`
  - **[Big Harp](klondike/big-harp.md)** (`big_harp`) — `documented` · `implemented`
  - **[Easthaven](klondike/easthaven.md)** (`easthaven`) — `documented` · `implemented`
  - **[Gargantua](klondike/gargantua.md)** (`gargantua`) — `documented` · `implemented`
  - **[Giant](klondike/giant.md)** (`giant`) — `documented` · `implemented`
  - **[Harp](klondike/harp.md)** (`harp`) — `documented` · `implemented`
  - **[King Albert](klondike/king-albert.md)** (`king_albert`) — `documented` · `implemented`
  - **[Klondike (Draw 1)](klondike/klondike.md)** (`klondike_draw_1`) — `documented` · `implemented`
  - **[Klondike (Draw 3)](klondike/klondike.md)** (`klondike_draw_3`) — `documented` · `implemented`
  - **[Klondike (Vegas)](klondike/klondike-vegas.md)** (`klondike_vegas`) — `documented` · `implemented`
  - **[Millie](klondike/millie.md)** (`millie`) — `documented` · `implemented`
  - **[Nine Across](klondike/nine-across.md)** (`nine_across`) — `documented` · `implemented`
  - **[Thumb and Pouch](klondike/thumb-and-pouch.md)** (`thumb_and_pouch`) — `documented` · `implemented`
  - **[Westcliff](klondike/westcliff.md)** (`westcliff`) — `documented` · `implemented`
  - **[Whitehead](klondike/whitehead.md)** (`whitehead`) — `documented` · `implemented`
- **Labyrinth** (3) — [games/labyrinth.eats](../../games/labyrinth.eats)
  - **[Babette](labyrinth/babette.md)** (`babette`) — `documented` · `implemented`
  - **[Labyrinth](labyrinth/labyrinth.md)** (`labyrinth`) — `documented` · `implemented`
  - **[Parallels](labyrinth/parallels.md)** (`parallels`) — `documented` · `implemented`
- **Lady of the Manor** (1) — [games/archway.eats](../../games/archway.eats)
  - **[Lady of the Manor](lady-of-the-manor/lady-of-the-manor.md)** (`lady_of_the_manor`) — `documented` · `implemented`
- **Leoni's Own** (1) — [games/leonis_own.eats](../../games/leonis_own.eats)
  - **[Leoni's Own](leonis-own/leonis-own.md)** (`leonis_own`) — `documented` · `implemented`
- **Little Spider** (1) — [games/little_spider.eats](../../games/little_spider.eats)
  - **[Little Spider](little-spider/little-spider.md)** (`little_spider`) — `documented` · `implemented`
- **London Express** (1) — [games/london_express.eats](../../games/london_express.eats)
  - **[London Express](london-express/london-express.md)** (`london_express`) — `documented` · `implemented`
- **Mahjong** (1) — [games/mahjong.eats](../../games/mahjong.eats)
  - **[Card Mahjong Infinite](mahjong/card-mahjong-infinite.md)** (`card_mahjong_infinite`) — `documented` · `implemented`
- **[Memory](memory/README.md)** (7) — [games/memory.eats](../../games/memory.eats)
  - **[Buried Memory](memory/buried-memory.md)** (`buried_memory`) — `documented` · `implemented`
  - **[Buried Memory Infinite](memory/buried-memory-infinite.md)** (`buried_memory_infinite`) — `documented` · `implemented`
  - **[Heap Memory](memory/heap-memory.md)** (`heap_memory`) — `documented` · `implemented`
  - **[Memory](memory/memory.md)** (`memory`) — `documented` · `implemented`
  - **[Memory (4x4)](memory/memory.md)** (`memory_4x4`) — `documented` · `implemented`
  - **[Memory (13x4)](memory/memory.md)** (`memory_13x4`) — `documented` · `implemented`
  - **[Memory Infinite](memory/memory-infinite.md)** (`memory_infinite`) — `documented` · `implemented`
- **[Miss Milligan](miss-milligan/README.md)** (4) — [games/miss_milligan.eats](../../games/miss_milligan.eats)
  - **[Imperial Guards](miss-milligan/imperial-guards.md)** (`imperial_guards`) — `documented` · `implemented`
  - **[Little Milligan](miss-milligan/little-milligan.md)** (`little_milligan`) — `documented` · `implemented`
  - **[Milligan Harp](miss-milligan/milligan-harp.md)** (`milligan_harp`) — `documented` · `implemented`
  - **[Miss Milligan](miss-milligan/miss-milligan.md)** (`miss_milligan`) — `documented` · `implemented`
- **Mount Olympus** (10) — [games/mount_olympus.eats](../../games/mount_olympus.eats)
  - **[Contradance](mount-olympus/contradance.md)** (`contradance`) — `documented` · `implemented`
  - **[Gavotte](mount-olympus/gavotte.md)** (`gavotte`) — `documented` · `implemented`
  - **[Interregnum](mount-olympus/interregnum.md)** (`interregnum`) — `documented` · `implemented`
  - **[Matrimony](mount-olympus/matrimony.md)** (`matrimony`) — `documented` · `implemented`
  - **[Mount Olympus](mount-olympus/mount-olympus.md)** (`mount_olympus`) — `documented` · `implemented`
  - **[Patriarchs](mount-olympus/patriarchs.md)** (`patriarchs`) — `documented` · `implemented`
  - **[Picture Patience](mount-olympus/picture-patience.md)** (`picture_patience`) — `documented` · `implemented`
  - **[Precedence](mount-olympus/precedence.md)** (`precedence`) — `documented` · `implemented`
  - **[Quadrille](mount-olympus/quadrille.md)** (`quadrille`) — `documented` · `implemented`
  - **[Royal Rendezvous](mount-olympus/royal-rendezvous.md)** (`royal_rendezvous`) — `documented` · `implemented`
- **Ninety-One** (1) — [games/ninety_one.eats](../../games/ninety_one.eats)
  - **[Ninety-One](ninety-one/ninety-one.md)** (`ninety_one`) — `documented` · `implemented`
- **Nivernaise** (4) — [games/nivernaise.eats](../../games/nivernaise.eats)
  - **[Cicely](nivernaise/cicely.md)** (`cicely`) — `documented` · `implemented`
  - **[Kingsdown Eights](nivernaise/kingsdown-eights.md)** (`kingsdown_eights`) — `documented` · `implemented`
  - **[Nivernaise](nivernaise/nivernaise.md)** (`nivernaise`) — `documented` · `implemented`
  - **[Tournament](nivernaise/tournament.md)** (`tournament`) — `documented` · `implemented`
- **Odd and Even** (1) — [games/mount_olympus.eats](../../games/mount_olympus.eats)
  - **[Odd and Even](odd-and-even/odd-and-even.md)** (`odd_and_even`) — `documented` · `implemented`
- **Osmosis** (1) — [games/osmosis.eats](../../games/osmosis.eats)
  - **[Osmosis](osmosis/osmosis.md)** (`osmosis`) — `documented` · `implemented`
- **Peradventure** (1) — [games/peradventure.eats](../../games/peradventure.eats)
  - **[Peradventure](peradventure/peradventure.md)** (`peradventure`) — `documented` · `implemented`
- **Picture Gallery** (3) — [games/picture_gallery.eats](../../games/picture_gallery.eats)
  - **[Devil's Grip](picture-gallery/devils-grip.md)** (`devils_grip`) — `documented` · `implemented`
  - **[Picture Gallery](picture-gallery/picture-gallery.md)** (`picture_gallery`) — `documented` · `implemented`
  - **[Virginia Reel](picture-gallery/virginia-reel.md)** (`virginia_reel`) — `documented` · `implemented`
- **Poker Squares** (1) — [games/poker_squares.eats](../../games/poker_squares.eats)
  - **[Poker Squares](poker-squares/poker-squares.md)** (`poker_squares`) — `documented` · `implemented`
- **[Pyramid](pyramid/README.md)** (8) — [games/pyramid.eats](../../games/pyramid.eats)
  - **[Apophis](pyramid/apophis.md)** (`apophis`) — `documented` · `implemented`
  - **[Giza](pyramid/giza.md)** (`giza`) — `documented` · `implemented`
  - **[Pharaoh′s Grave](pyramid/pharaohs-grave.md)** (`pharaohs_grave`) — `documented` · `implemented`
  - **[Pyramid](pyramid/pyramid.md)** (`pyramid`) — `documented` · `implemented`
  - **[Relaxed Pyramid](pyramid/relaxed-pyramid.md)** (`relaxed_pyramid`) — `documented` · `implemented`
  - **[Thirteens Infinite](pyramid/thirteens-infinite.md)** (`thirteens_infinite`) — `documented` · `implemented`
  - **[Triangle](pyramid/triangle.md)** (`triangle`) — `documented` · `implemented`
  - **[Tut's Tomb](pyramid/tuts-tomb.md)** (`tuts_tomb`) — `documented` · `implemented`
- **Royal Cotillion** (1) — [games/mount_olympus.eats](../../games/mount_olympus.eats)
  - **[Royal Cotillion](royal-cotillion/royal-cotillion.md)** (`royal_cotillion`) — `documented` · `implemented`
- **Salic Law** (5) — [games/salic_law.eats](../../games/salic_law.eats)
  - **[Faerie Queen](salic-law/faerie-queen.md)** (`faerie_queen`) — `documented` · `implemented`
  - **[Glencoe](salic-law/glencoe.md)** (`glencoe`) — `documented` · `implemented`
  - **[Intrigue](salic-law/intrigue.md)** (`intrigue`) — `documented` · `implemented`
  - **[Laggard Lady](salic-law/laggard-lady.md)** (`laggard_lady`) — `documented` · `implemented`
  - **[Salic Law](salic-law/salic-law.md)** (`salic_law`) — `documented` · `implemented`
- **Sandbox** (1) — [games/free_table.eats](../../games/free_table.eats)
  - **[Free Table](sandbox/free-table.md)** (`free_table`) — `documented` · `implemented`
- **[Scorpion](scorpion/README.md)** (3) — [games/scorpion.eats](../../games/scorpion.eats)
  - **[Scorpion](scorpion/scorpion.md)** (`scorpion`) — `documented` · `implemented`
  - **[Three Blind Mice](scorpion/three-blind-mice.md)** (`three_blind_mice`) — `documented` · `implemented`
  - **[Wasp](scorpion/wasp.md)** (`wasp`) — `documented` · `implemented`
- **[Scoundrel](scoundrel/README.md)** (2) — [games/scoundrel.eats](../../games/scoundrel.eats)
  - **[Scoundrel](scoundrel/scoundrel.md)** (`scoundrel`) — `documented` · `implemented`
  - **[Scoundrel in Training](scoundrel/scoundrel-in-training.md)** (`scoundrel_in_training`) — `documented` · `implemented`
- **[Simple Addition](simple-addition/README.md)** (10) — [games/simple_addition.eats](../../games/simple_addition.eats)
  - **[Baroness](simple-addition/baroness.md)** (`baroness`) — `documented` · `implemented`
  - **[Block Ten](simple-addition/block-ten.md)** (`block_ten`) — `documented` · `implemented`
  - **[Eight Cards](simple-addition/eight-cards.md)** (`eight_cards`) — `documented` · `implemented`
  - **[Eighteens](simple-addition/eighteens.md)** (`eighteens`) — `documented` · `implemented`
  - **[Elevens](simple-addition/elevens.md)** (`elevens`) — `documented` · `implemented`
  - **[Exit](simple-addition/exit.md)** (`exit`) — `documented` · `implemented`
  - **[Fifteens](simple-addition/fifteens.md)** (`fifteens`) — `documented` · `implemented`
  - **[Fourteens](simple-addition/fourteens.md)** (`fourteens`) — `documented` · `implemented`
  - **[Tens](simple-addition/tens.md)** (`tens`) — `documented` · `implemented`
  - **[Thirteens](simple-addition/thirteens.md)** (`thirteens`) — `documented` · `implemented`
- **[Simple Pairs](simple-pairs/README.md)** (9) — [games/simple_pairs.eats](../../games/simple_pairs.eats)
  - **[Aces Square](simple-pairs/aces-square.md)** (`aces_square`) — `documented` · `implemented`
  - **[Decade](simple-pairs/decade.md)** (`decade`) — `documented` · `implemented`
  - **[Doublets](simple-pairs/doublets.md)** (`doublets`) — `documented` · `implemented`
  - **[La Croix d'Honneur](simple-pairs/la-croix-dhonneur.md)** (`la_croix_dhonneur`) — `documented` · `implemented`
  - **[Monte Carlo](simple-pairs/monte-carlo.md)** (`monte_carlo`) — `documented` · `implemented`
  - **[Nestor](simple-pairs/nestor.md)** (`nestor`) — `documented` · `implemented`
  - **[Simple Pairs](simple-pairs/simple-pairs.md)** (`simple_pairs`) — `documented` · `implemented`
  - **[Twenty](simple-pairs/twenty.md)** (`twenty`) — `documented` · `implemented`
  - **[Vertical](simple-pairs/vertical.md)** (`vertical`) — `documented` · `implemented`
- **Sir Tommy** (17) — [games/sir_tommy.eats](../../games/sir_tommy.eats)
  - **[Acquaintance](sir-tommy/acquaintance.md)** (`acquaintance`) — `documented` · `implemented`
  - **[Colorado](sir-tommy/colorado.md)** (`colorado`) — `documented` · `implemented`
  - **[Colours](sir-tommy/colours.md)** (`colours`) — `documented` · `implemented`
  - **[Fly](sir-tommy/fly.md)** (`fly`) — `documented` · `implemented`
  - **[Following](sir-tommy/following.md)** (`following`) — `documented` · `implemented`
  - **[Frog](sir-tommy/frog.md)** (`frog`) — `documented` · `implemented`
  - **[Grandfather's Patience](sir-tommy/grandfathers-patience.md)** (`grandfathers_patience`) — `documented` · `implemented`
  - **[Grandmother's Patience](sir-tommy/grandmothers-patience.md)** (`grandmothers_patience`) — `documented` · `implemented`
  - **[Lady Betty](sir-tommy/lady-betty.md)** (`lady_betty`) — `documented` · `implemented`
  - **[Last Chance](sir-tommy/last-chance.md)** (`last_chance`) — `documented` · `implemented`
  - **[Moojub](sir-tommy/moojub.md)** (`moojub`) — `documented` · `implemented`
  - **[Old Fashioned](sir-tommy/old-fashioned.md)** (`old_fashioned`) — `documented` · `implemented`
  - **[Puss in the Corner](sir-tommy/puss-in-the-corner.md)** (`puss_in_the_corner`) — `documented` · `implemented`
  - **[Sir Tommy](sir-tommy/sir-tommy.md)** (`sir_tommy`) — `documented` · `implemented`
  - **[Sly Fox](sir-tommy/sly-fox.md)** (`sly_fox`) — `documented` · `implemented`
  - **[Strategy](sir-tommy/strategy.md)** (`strategy`) — `documented` · `implemented`
  - **[Tam O'Shanter](sir-tommy/tam-o-shanter.md)** (`tam_o_shanter`) — `documented` · `implemented`
- **[Spider](spider/README.md)** (10) — [games/spider.eats](../../games/spider.eats)
  - **[Beetle](spider/beetle.md)** (`beetle`) — `documented` · `implemented`
  - **[Curds and Whey](spider/curds-and-whey.md)** (`curds_and_whey`) — `documented` · `implemented`
  - **[Mrs. Mop](spider/mrs-mop.md)** (`mrs_mop`) — `documented` · `implemented`
  - **[Simple Simon](spider/simple-simon.md)** (`simple_simon`) — `documented` · `implemented`
  - **[Spider (1 Suit)](spider/spider.md)** (`spider_1_suit`) — `documented` · `implemented`
  - **[Spider (2 Suits)](spider/spider.md)** (`spider_2_suits`) — `documented` · `implemented`
  - **[Spider (4 Suits)](spider/spider.md)** (`spider_4_suits`) — `documented` · `implemented`
  - **[Spiderette](spider/spiderette.md)** (`spiderette`) — `documented` · `implemented`
  - **[Spiderwort](spider/spiderwort.md)** (`spiderwort`) — `documented` · `implemented`
  - **[Will o' the Wisp](spider/will-o-the-wisp.md)** (`will_o_the_wisp`) — `documented` · `implemented`
- **St. Helena** (5) — [games/st_helena.eats](../../games/st_helena.eats)
  - **[Box Kite](st-helena/box-kite.md)** (`box_kite`) — `documented` · `implemented`
  - **[Capricieuse](st-helena/capricieuse.md)** (`capricieuse`) — `documented` · `implemented`
  - **[German Patience](st-helena/german-patience.md)** (`german_patience`) — `documented` · `implemented`
  - **[Louis](st-helena/louis.md)** (`louis`) — `documented` · `implemented`
  - **[St. Helena](st-helena/st-helena.md)** (`st_helena`) — `documented` · `implemented`
- **Sultan** (1) — [games/sultan.eats](../../games/sultan.eats)
  - **[Sultan](sultan/sultan.md)** (`sultan`) — `documented` · `implemented`
- **Terrace** (1) — [games/terrace.eats](../../games/terrace.eats)
  - **[Terrace](terrace/terrace.md)** (`terrace`) — `documented` · `implemented`
- **Tower of Hanoy** (1) — [games/tower_of_hanoy.eats](../../games/tower_of_hanoy.eats)
  - **[Tower of Hanoy](tower-of-hanoy/tower-of-hanoy.md)** (`tower_of_hanoy`) — `documented` · `implemented`
- **Windmill** (3) — [games/windmill.eats](../../games/windmill.eats)
  - **[Little Windmill](windmill/little-windmill.md)** (`little_windmill`) — `documented` · `implemented`
  - **[Napoleon's Tomb](windmill/napoleons-tomb.md)** (`napoleons_tomb`) — `documented` · `implemented`
  - **[Windmill](windmill/windmill.md)** (`windmill`) — `documented` · `implemented`
- **[Yukon](yukon/README.md)** (5) — [games/yukon.eats](../../games/yukon.eats)
  - **[Alaska](yukon/alaska.md)** (`alaska`) — `documented` · `implemented`
  - **[Australian Patience](yukon/australian-patience.md)** (`australian_patience`) — `documented` · `implemented`
  - **[Milligan Yukon](yukon/milligan-yukon.md)** (`milligan_yukon`) — `documented` · `implemented`
  - **[Russian Solitaire](yukon/russian-solitaire.md)** (`russian_solitaire`) — `documented` · `implemented`
  - **[Yukon](yukon/yukon.md)** (`yukon`) — `documented` · `implemented`
- **Zodiac** (1) — [games/zodiac.eats](../../games/zodiac.eats)
  - **[Zodiac](zodiac/zodiac.md)** (`zodiac`) — `documented` · `implemented`
<!-- AUTO-GENERATED:GAME_TREE:END -->

---

## Doc-First Workflow for Expanding the Library

When adding a new game (or backfilling an existing one):

1. **Verify & Cite:** Research the game's print history, rule variants, and solver literature; add any new sources to [REFERENCES.md](REFERENCES.md).
2. **Draft the Spec:** Copy [_TEMPLATE.md](_TEMPLATE.md) into `docs/games/<family>/<game>.md` and fill out all sections, explicitly documenting rule conventions and solver considerations.
3. **Implement / Tune in Eatscript:** Build or refine the game in `games/<family>.eats` and align its `eval_heuristic` with the documented solver profile.
4. **Sync Docs & Catalog:** Register the game in [catalog.json](catalog.json), run `python tools/generate_games_manifest.py`, and run `python tools/sync_docs.py` (also runs automatically during `.\build-docs.ps1`).

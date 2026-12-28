---
title: Features & Customization
---

# Features & Customization

SolEngine is built to feel relaxing and playable out of the box, with ease of use and accessibility as a focus. Great care has been taken to make games easy to learn and play, with elegant and diverse environments being just a click away as bundled Presets. Meanwhile, for the truly adventurous, customization capabilities allow extending the game beyond imagination.

---

## Learning & Solving Tools

### Guaranteed Solvable Mode (`Shift + N`)
Toggle **Solvable Mode** (or press `Shift + N` for a one-off solvable deal) to have SolEngine's built-in solver verify that your deal has a winning path before you play the first card.

### Smart Hints (`H` or Swipe Down)
Stuck on a tough position? Press `H` (or swipe down on empty felt) to highlight the strongest recommended next move right on the cards instead of just picking a random legal move.

### Interactive Help & Zone Highlighting (`F1`)
Every game includes an in-app **Help & Rules Sidebar** with clear goals, visual card examples, and live board highlighting so you can learn unfamiliar families like *Yukon*, *Seahaven Towers*, or *Scoundrel* without leaving the table.

![Spider with Interactive Help & Odds Sidebar](../screenshots/spider-help-sidebar.jpg)

### Auto-Play Transport & Screensaver (`A` / `Space`)
- **Learn by watching:** Start Auto-Play and use `[` and `]` to step backward or forward through moves, or press `F` to adjust playback speed.
- **Finish won boards effortlessly:** Let Auto-Play sweep up the endgame once the hard decisions are solved.
- **Screensaver Mode:** Turn on continuous Auto-Play to let SolEngine deal and solve relaxing solitaire scenes in the background.

![TriPeaks Infinite with Auto-Play Transport](../screenshots/tripeaks-infinite-showme.jpg)

### Statistics, Streaks & Progression Graphs (`F2` or Swipe Up)
Press **`F2`** (or tap the `%` toolbar button) to open the **Statistics & Graphs** dialog:
- **All-Time & Session Rollups:** Track games played, wins, losses, abandons, win %, current & best win streaks, best/average time, fewest/average moves, and scores across every game.
- **Purist vs. Assisted Filtering:** Filter stats to **Unassisted Only** deals (excluding deals that used Undo, Hint, or Auto-Play) or view everything together.
- **Interactive Charts & Seed Replay:** Inspect win-rate gauges, moving-average progression charts, duration/move histograms, and Top-10 records — click any historical match or record to immediately replay its exact deal seed.
- **Portable Backup:** Stats persist locally (IndexedDB on Web, `stats_history.json` on Desktop) with 1-click JSON export and import.

### Game Browser: Classic Showcase vs. Full Library (`G`)
Press **`G`** to open the Game Browser and switch between two views using the header toggle (or via `Ctrl + K` → *Toggle Library Classic Showcase View*):
- **Classic Mode:** A focused visual showcase of the **5 core classics** (*Klondike*, *Pyramid*, *Golf*, *Spider*, and *FreeCell*) with quick variant pickers, a live gameplay preview, and a **Solvable** toggle.
- **Library Mode:** The full searchable catalog of all {{GAMES_PLUS}} games with filters and sorting by **Family**, **Mechanic**, **Visibility**, **Deck Count**, **Skill Level**, or **Inventor / Creator** — or explore the **[Inventors & Creators Directory](/games/inventors/)** right here in the docs.

### Free Table & Open Card Layouts (`card-layout/1`)
In **Free Table** sandbox mode, you can save and load tabletop layouts as portable `.sollayout.json` files (`card-layout/1` format) or copy/paste layout JSON directly via the clipboard (`Shift + Click` saves/copies a reusable blueprint template without concrete cards).

---

## Customizing Your Table & Atmosphere

Press **`O`** (or Right Click empty felt) to open **Settings**, press **`Ctrl + K` / `Ctrl + P`** to search and visually edit **any engine setting** right from the Command Palette (with inline toggles, searchable option pickers, live draggable sliders, and *Reset to Default*), or cycle looks on the fly with hotkeys:

- **Tabletop Themes (`T`):** Classic baize felts, dark walnut, aged parchment, marble, sands, Clockwork horological tabletops, and procedural shaders with dynamic lighting (`L`) and gobos.
- **Decks & Card Backs (`D`):** Switch between crisp classic decks, Retro Pixel art, low-poly vector art, Baroque sculpted foil, and seeded procedural backs.
- **Card Conditioning:** Tune **Wear (`W`)**, **Card Stock (`S`)**, **Corner Radius (`C`)**, and **Organic Placement Jitter (`J`)** so cards look crisp out of the box or lovingly broken in.
- **Foley, Per-Sound Overrides, Ambience & Music:** Choose tactile card/table sound packs (felt, heavy oak, crisp linen), mute/adjust/remap individual UI, card, gameplay, and game-specific SFX in Settings, layer environmental soundscapes (campfire, rain, parlor, clockwork cyberpunk), or play classic tracker music.
- **Presets:** Save or load complete visual + audio moods in a single click.

---

## Trying Community Creations (No Coding Needed)

Friends and creators can share custom games, decks, card backs, tabletops, and sound packs as `.eats` files or GitHub Gists:

- **On the Web:** Just open a link like `https://solitaireengine.org/?gist=fb45d94be327ddcfe4111c77c05b2b84` and SolEngine loads it automatically.
- **On Desktop or Web:** Drag and drop any `.eats` file directly onto the tabletop window.

::: tip Want to create your own?
Once you're ready to customize rules, draw your own deck, or write a tabletop shader, head over to **[Create & API](/engine/)** or the **[One-Page API Cheatsheet](/engine/cheatsheet)**.
:::

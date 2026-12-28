---
title: Controls & Gestures
---

# Controls & Gestures

SolEngine is designed to feel equally natural with a **mouse**, **touchscreen**, or **keyboard**.

---

## Mouse & Touch Interactions

| Action | Mouse | Touch (Phone / Tablet) |
| :--- | :--- | :--- |
| **Pick & Drag** | Left Click + Drag a card or face-up stack | Touch + Drag a card or face-up stack |
| **Smart Move** | Single Click (≤ 6 px drag) or Right Click on a card | Single Tap on a card to auto-route it |
| **Deal Stock / Recycle** | Left Click on the stock pile | Tap the stock pile |
| **Open Settings** | Right Click on empty felt | Tap the Settings orb (`S`) |
| **Play Options Menu** | Right Click or Hold the New Game (`▶`) button | Press & Hold the New Game (`▶`) button |
| **Move Clockwork Toolbar** | Drag the Settings orb (`S`) to any corner | Drag the Settings orb (`S`) to snap horizontally or vertically |
| **Resize / Customize Toolbar** | Click Resize (`⤢`) to cycle `Compact` / `Regular` / `Large`; Right Click to toggle buttons | Tap Resize (`⤢`) to cycle size; Press & Hold to toggle buttons |
| **Scroll Lists & Help** | Mouse Wheel or Click-Drag | Touch Drag inside Game Browser, Settings, and Help |
| **Load a Custom `.eats` File** | Drag & drop any `.eats` file onto the window | Open a `?gist=` link directly in your browser |

---

## Felt Swipe Gestures (Touch & Mouse)

Swipe on any empty area of the tabletop felt for instant one-handed control — especially handy on phones and tablets:

| Swipe Direction | Action |
| :---: | :--- |
| **← Swipe Left** | **Undo** last move |
| **→ Swipe Right** | **Redo** move |
| **↑ Swipe Up** | **Statistics & Graphs** — open win rates, streaks & match history |
| **↓ Swipe Down** | **Hint** — highlights the recommended next move |

---

## Keyboard Shortcuts

### Gameplay & Auto-Play

| Action | Shortcut |
| :--- | :--- |
| **New Deal** | `N` |
| **Guaranteed Solvable Deal** | `Shift + N` |
| **Restart Current Deal** | `R` |
| **Undo / Redo** | `Z` / `Y` *(also `Ctrl + Z` / `Ctrl + Y`)* |
| **Hint** | `H` |
| **Toggle Auto-Play** | `A`, `Space`, or `P` |
| **Auto-Play Step Back / Forward** | `[` / `]` |
| **Cycle Auto-Play Speed** | `F` |
| **Help & Rules Sidebar** | `F1` |
| **Statistics & Graphs** | `F2` |
| **Toggle HUD / Info Card** | `I` |
| **Close Overlay / Stop Auto-Play / Open Settings** | `Esc` *(closes active overlay or stops Auto-Play; opens Settings on a clean board)* |

### Menus, Move Palette & Quick-Switch

| Action | Shortcut |
| :--- | :--- |
| **Command & Move Palette** | `Ctrl + K` or `Ctrl + P` *(fuzzy-search actions, games, themes, decks, live board moves, and **every engine setting** with inline visual sliders & option pickers; `Tab` filters category, `Shift + Enter` keeps open)* |
| **Quick Move Palette** | `M` *(opens the translucent Command Palette pre-filled with `m` for immediate keyboard or voice-style moves)* |
| **Game Browser** | `G` *(`Up`/`Down` select, `Enter` launch, `Esc` close; toggle between **Classic** 5-game live showcase and **Library** full {{GAMES_PLUS}} searchable catalog with Inventor & Skill filters)* |
| **Settings Dialog** | `O` or `Esc` *(`Tab` switches tabs, `Enter` applies, `Esc` cancels)* |
| **Deal Seed Dialog** | `Shift + 3` (`#`) *(`Ctrl+C` / `Ctrl+V` copy or paste a deal seed)* |
| **Quick-Switch Classics** | `1` Klondike (Draw 1) · `2` Klondike (Draw 3) · `3` FreeCell · `4`–`6` Spider (1/2/4 Suits) · `7` Golf |
| **Toggle Fullscreen** | `F11` or `Alt + Enter` |

### Command Palette Move Syntax (GUI & Terminal)

Press **`M`** (or `Ctrl + K` / `Ctrl + P`) to play cards by keyboard or speech-to-text without touching the mouse. The palette stays slightly translucent so you can read the board while live legal moves appear at the top:

| Style | Examples | Behavior |
| :--- | :--- | :--- |
| **Card Shorthand** | `mjc`, `m10d`, `mtd` | Lists and executes legal moves for Jack of Clubs / 10 of Diamonds |
| **Card → Target** | `mjc qh`, `mjc f`, `mjc c`, `mjc t4`, `mjc e` | Routes to Queen of Hearts, Foundation, FreeCell, Column 4, or Empty slot |
| **Pile → Pile** | `m3 7`, `mw 4`, `ms` | Moves from Column 3 → 7, Waste → Column 4, or draws from Stock |
| **Natural Language** | `move jack of clubs to queen of hearts`, `draw stock`, `where is 7 of hearts` | Spoken-friendly move execution and card location lookup |

### Visual Settings Editor inside Command Palette (`Ctrl + K` / `Ctrl + P`)

Every engine setting is searchable and editable visually without opening the full Settings dialog:

- **Boolean toggles** flip immediately when you press `Enter` or click.
- **Choice / Enum settings** (themes, decks, card backs, lighting presets, sound packs, PostFX) open a searchable two-step **Option Picker** right inside the palette.
- **Numeric / Slider settings** (volumes, card wear, jitter, lighting sliders, PostFX intensity) open a live **Visual Slider Editor** — drag the slider bar, click `[-]` / `[+]`, nudge live with `←` / `→` or `-` / `+` (hold `Shift` for fine steps), type an exact number directly, pick a preset stop, or choose **Reset to Default**.
- Press **`Esc`** (or **`Backspace`** on an empty search box) to step back to the main palette list.

### Instant Table & Card Atmosphere Hotkeys

Experiment with the look of your table in real time without even opening Settings:

| Action | Shortcut |
| :--- | :--- |
| **Cycle Table Theme** | `T` |
| **Cycle Card Deck** | `D` |
| **Cycle Lighting Preset** | `L` |
| **Cycle Card Wear** | `W` |
| **Cycle Card Stock** | `S` |
| **Cycle Card Corners** | `C` |
| **Cycle Organic Placement Jitter** | `J` |

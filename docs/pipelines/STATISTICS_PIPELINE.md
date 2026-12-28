# SolEngine Per-Game Statistics & Analytics Pipeline

This document specifies SolEngine's lifetime and per-session statistics engine (`StatsManager`), its native and Web/IndexedDB persistence layers, and its GPU-rendered visual analytics dialog (`StatsDialog`).

---

## 1. Design Goals

- **PySolFC Feature Parity (and beyond):** Per-game and global tracking of games played, wins, losses, abandons, win %, streaks (current / best win / worst loss), best & average time, fewest & average moves, best & average score, Top-10 records, and progression graphs over time.
- **Clean Purist vs. Assisted Separation:** Every match record carries bitflags (`StatsFlag_UsedUndo`, `StatsFlag_UsedHint`, `StatsFlag_UsedAutoPlay`, `StatsFlag_SolvableDeal`, `StatsFlag_CustomSeed`) so players can inspect both overall stats and pure unassisted win rates.
- **Web-First Storage Resilience:** Avoids `localStorage`'s 5 MB ceiling and synchronous main-thread serialization by using **IndexedDB** (`solengine_stats_db`) on Emscripten/Web with `navigator.storage.persist()` and 1-click JSON export/import.
- **Zero Extra Charting Dependencies:** Charts (line/area progression with moving average, bar/histogram distributions, radial win-rate gauges, hover tooltips) render directly via `BatchRenderer2D` in the ClockworkEngine theme at 60 fps on Desktop and Web.
- **Clickable Seed Replay:** Every record in Top-10 leaderboards and Match History stores its `seed`, `layoutSeed`, and `gameId`, allowing one-click replay of any historical deal.

---

## 2. Two-Tier Data Model

### 2.1 Match Record (`MatchRecord`)

One record is emitted whenever an active deal concludes (win, explicit loss, or abandoned after at least 1 move):

| Field | Type | Description |
| :--- | :--- | :--- |
| `timestamp` | `int64_t` | Unix epoch seconds when the deal ended |
| `gameId` | `std::string` | Canonical game identifier (e.g. `"klondike"`, `"freecell"`, `"spider"`) |
| `gameName` | `std::string` | Human-readable display name at time of play |
| `variant` | `uint8_t` | `GameVariant` enum value |
| `seed` | `uint32_t` | Deal seed |
| `layoutSeed` | `uint32_t` | Optional locked layout seed (`0` if unlocked) |
| `outcome` | `MatchOutcome` | `Won = 1`, `Lost = 2`, `Abandoned = 3` |
| `moves` | `uint32_t` | Total moves made |
| `undos` | `uint32_t` | Total undo actions used |
| `hints` | `uint32_t` | Total hint requests used |
| `durationSec` | `float` | Active play duration in seconds |
| `score` | `int32_t` | Final board score |
| `flags` | `uint32_t` | Bitmask: `SolvableDeal`, `UsedUndo`, `UsedHint`, `UsedAutoPlay`, `CustomSeed` |

### 2.2 Per-Game & Global Summary (`GameStatsSummary`)

Aggregated rollups computed over either **All-Time** or **Current Session** records, optionally filtered to **Unassisted Only**:

- Counts: `played`, `won`, `lost`, `abandoned`, `winRate()`, `pureWon`, `purePlayed`, `solvablePlayed`, `solvableWon`
- Streaks: `currentStreak` (positive = win streak, negative = loss streak), `bestWinStreak`, `worstLossStreak`
- Time: `bestWinTimeSec`, `avgWinTimeSec`, `totalTimeSec`
- Moves: `fewestWinMoves`, `avgWinMoves`, `totalMoves`
- Score: `bestScore`, `avgScore`
- Recency: `lastPlayedTimestamp`
- Sparkline: recent rolling win-rate samples (last 20 points) for compact display in browsers/cards

---

## 3. Persistence Architecture

### 3.1 Native (Windows / macOS / Linux)

Stored in the platform user-config directory alongside `settings.json` and `campaign_progress.json`:

- Windows: `%APPDATA%\SolEngine\stats_history.json`
- Linux/macOS: `~/.config/solengine/stats_history.json`

Writes are atomic-friendly (full JSON snapshot with schema `"version": 1`). Export/Import uses the exact same portable JSON format so desktop and web stats are 100% interchangeable.

### 3.2 Web / Emscripten (IndexedDB + `localStorage` Fallback)

- Primary store: IndexedDB database `solengine_stats_db` (object store `kv`, key `"history_json"`).
- On startup, `StatsManager::load()` triggers an async IndexedDB read via `MAIN_THREAD_EM_ASM`; when resolved, JS invokes `_solengine_on_web_stats_loaded(const char* json)` to hydrate `StatsManager` without blocking startup.
- On save, `StatsManager::save()` writes asynchronously to IndexedDB (and calls `navigator.storage.persist()` once to mitigate eviction in PWA/browser contexts).
- If IndexedDB is unavailable (e.g. restricted private browsing), gracefully falls back to `localStorage` under `"solengine_stats_v1"` when payload size permits.
- **Export / Import on Web:**
  - Export triggers a browser Blob download (`solengine_stats_YYYY-MM-DD.json`).
  - Import opens a hidden `<input type="file" accept=".json">` and feeds the file text into `_solengine_import_stats_json(const char* json)`.

---

## 4. Lifecycle Recording Hooks

`TableRenderer` tracks active deal metadata (`activeDealUndos`, `activeDealHints`, `activeDealUsedAutoPlay`, `activeDealIsSolvable`, `activeDealIsCustomSeed`, `activeDealRecorded`):

1. **Victory:** As soon as `board.isVictory()` transitions to `true` (and `!screensaverActive` and `!activeDealRecorded`), record `MatchOutcome::Won`.
2. **Defeat / Deadlock:** When `board.gameStatus() == GameStatus::Lost` (if applicable) and `!activeDealRecorded`, record `MatchOutcome::Lost`.
3. **Abandon / New Deal / Restart / Game Switch:** Before starting a new deal, restarting, or switching games, if `!activeDealRecorded && !screensaverActive && board.moveCount() > 0 && !board.isSandbox()`, record `MatchOutcome::Abandoned`.
4. **Reset:** Whenever a new deal or restart begins, reset all per-deal tracking counters and flags.

---

## 5. Visual Analytics UI (`StatsDialog` & `ChartWidgets`)

### 5.1 Reusable GPU Chart Primitives (`include/solengine/ui/chart_widgets.hpp`)

Built directly on `eatsbits::ui::BatchRenderer2D`:

- `drawDonutGauge(...)`: Radial arc gauge for win rate with center readout and smooth ring segments.
- `drawLineAreaChart(...)`: Multi-series line + translucent gradient area fill + optional moving-average overlay, auto-scaled Y-axis ticks, gridlines, and interactive mouse-hover crosshair & tooltip.
- `drawHistogram(...)`: Binned vertical bar chart (e.g. win duration or move count distribution) with hover highlight and value tooltip.
- `drawSparkline(...)`: Compact trend line for overview cards and game browser badges.

### 5.2 `StatsDialog` Layout

Modal ClockworkEngine dialog with:

- **Top Scope Bar:** Game selector (`Current Game` / `All Games` / cycle or pick any played game), Timeframe toggle (`All Time` / `Session`), Filter toggle (`All Deals` / `Purist`), and Export/Import buttons.
- **Tabs:**
  1. **Overview:** Win-rate donut gauge, KPI stat cards (Played/Won/Lost, Streaks, Best/Avg Time, Best/Avg Moves, Best Score, Solvable vs. Random split), and a mini recent trend sparkline.
  2. **Graphs:** Metric selector (`Win Rate %`, `Moves`, `Time`, `Score`) with interactive Line + Moving Average progression chart and a Distribution Histogram below.
  3. **Top Records:** Top-10 Fastest Wins, Fewest Moves, and Highest Scores — each row shows date, metrics, and a clickable **Play Seed** button.
  4. **History:** Scrollable chronological match log (`KineticScroller`) with outcome badges, assist indicators (`U`/`H`/`A`), and clickable **Play Seed** button.

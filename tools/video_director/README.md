# SolEngine Video Director (`tools/video_director`)

Automated ElevenLabs narration, YouTube `.srt` captions, deterministic `--director` playback, and non-realtime 4K/60fps WebGPU-to-`ffmpeg` MP4 export.

---

## 1. One-Time Setup
1. **ElevenLabs API Key:** Add `ELEVENLABS_API_KEY=sk_...` to `tools/video_director/.env` (gitignored).
   * Required key permissions: **Text to Speech → Access** (and optionally **Voices → Read**).
2. **FFmpeg (for MP4 export):**
   ```powershell
   winget install Gyan.FFmpeg
   ```
   (`export_mp4.py` auto-detects `ffmpeg.exe` on `PATH` or in WinGet's `Links`/`Packages` folders.)

---

## 2. Creating a Walkthrough Storyboard

### Option A: Inspect `demo_seeds` with `--dump-moves`
Find a seed with a clean, organic human opening (writes `tools/video_director/out/<game>_seed<N>_moves.txt` directly, with first-occurrence Auto-Play rule hints tagged `[HINT: ...]`):
```powershell
build\Release\solengine.exe --game freecell --seed 2 --dump-moves
```
*(Or pass a custom path: `--dump-moves path\to\moves.txt`.)*
Or scaffold a starter storyboard from any `.eats` file (pass `--variant` for consolidated family files):
```powershell
python tools/video_director/generate_walkthrough.py --scaffold games/freecell.eats --variant freecell
```

### Option B: Record Your Own Teaching Moves (`--record-moves`)
Play 10–15 organic teaching moves yourself with live solvability checking on every move:
```powershell
build\Release\solengine.exe --game klondike_draw_1 --seed 26 --record-moves tools\video_director\storyboards\klondike_guided.json
```
Press `[Z]` to Undo if any move warns `UNSOLVABLE`.

---

## 3. Storyboard Best Practices (Avoiding Spoiler / Timing Desyncs)
* **Never name a newly drawn or flipped card in the same beat that reveals it.**
  Split the reveal and the commentary into two beats:
  1. Beat N (`"move_count": 3`): *"Let's turn a few more cards from the Stock until we spot another play."* (reveals the card before Beat N ends).
  2. Beat N+1 (`"move_count": 1`): *"Ah, the Four of Spades! That drops nicely onto the Five of Hearts."* (the card is already visible when the line starts).
* **Synced Auto-Play Hint Stalls (`hint_move` / `hint_text`):**
  * Use `"action": "hint_move"` (with optional explicit `"from"`/`"card_index"`/`"to"`, or omit them to use the next solver move) — or add `"hint_text": "..."` to any recorded `"move"` beat.
  * The floating midpoint hint card renders cleanly even under `--hide-hud` / `--export-video`, locks its reading progress bar to the exact ElevenLabs narration duration (`speech_sec`), and fires the move right as the voiceover finishes (playing out during `pad_sec`, default `0.85s`).
  * Omit `"hint_text"` to automatically display SolEngine's built-in `buildAutoRuleNote()` text for that move, or supply a concise custom string for the on-screen card while ElevenLabs speaks the full explanation.
* **YouTube Chapters (`chapter`):** Add `"chapter": "Board Layout"` to any beat to auto-generate `out/<slug>/chapters.txt` with formatted timestamps.
* **Use `highlight_zone` for board tours:** Targets full zone groups (e.g., FreeCell: `0` = FreeCells, `4` = Foundations, `8` = Tableau) with spotlighting and magic bursts.
* **End with `finish_game` + `reset_camera`:** `finish_game` solves from the current board state at 4× (`Hyper`) speed with auto-rule stalls suppressed for a smooth cascade, and `reset_camera` (`pad_sec: 3.0`) plays the outro over the 3D victory card cascade.

---

## 4. Generate Narration, Timeline & Subtitles
```powershell
python tools/video_director/generate_walkthrough.py tools/video_director/storyboards/klondike_draw_1.json
```
* Audio clips are cached in `.cache/` by `(voice_id, model_id, text)` hash—editing one beat only re-synthesizes that beat (`$0` for unchanged beats).
* Outputs in `tools/video_director/out/<slug>/`:
  * `timeline.dir` — Beat timeline for `solengine.exe --director`
  * `captions.srt` — Ready-to-upload YouTube closed captions

*(Pass `--dry-run` to test timing with silent placeholder WAVs without spending ElevenLabs credits.)*

---

## 5. Preview Live or Export 1080p60 / 4K60 MP4
* **Live preview:**
  ```powershell
  build\Release\solengine.exe --game klondike_draw_1 --seed 26 --director "C:\git\solengine\tools\video_director\out\klondike_draw_1\timeline.dir" --hide-hud --width 1920 --height 1080
  ```
* **Non-realtime MP4 export** (locked 60 fps, 4× MSAA, hardware GPU encoding `nvenc`/`amf`/`qsv` auto-detected, async frame writer, sample-accurate offline audio):
  ```powershell
  python tools/video_director/export_mp4.py freecell --seed 2 --width 3840 --height 2160 --fps 60
  ```
  * Outputs SEO-friendly YouTube upload files in `tools/video_director/out/<slug>/`:
    * `how-to-play-<slug>-solitaire-4k60fps.mp4`
    * `how-to-play-<slug>-solitaire-thumbnail.jpg` *(1280×720 un-darkened board frame captured post-intro, composited with a centered 85%-opacity brass-trimmed bottom plaque showing the SolEngine gear logo + game name)*
    * `captions.srt` & `chapters.txt`
  *(Use `--width 1920 --height 1080` for a faster 1080p60 render, or `--encoder x264` to force CPU encoding.)*
* **Generate/regenerate thumbnail only** (renders 1 clean un-darkened 1280×720 offscreen frame via `solengine.exe --export-thumb` using the `"Minimal Elegant"` preset, then composites the bottom plaque — no full video export needed):
  ```powershell
  python tools/video_director/export_mp4.py freecell --thumb-only
  python tools/video_director/export_mp4.py klondike_draw_1 --thumb-only
  ```
  *(Pass `--preset "<Name>"` to use another preset, `--thumb-input <mp4_or_png>` to composite from an existing video/screenshot instead of rendering, `--game-name "Custom Title"` to override the plaque title, or `--no-thumb-overlay` for a raw frame.)*

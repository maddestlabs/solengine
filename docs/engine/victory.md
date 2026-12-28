---
title: Victory Animations & Choreography
---

# Victory Animations & Choreography

SolEngine treats winning celebrations as first-class `.eats` v2 assets. You can pick from 6 built-in 3D animations, compose multi-stage sequences with classic card trails, or script completely custom 3D physics and interactive choreography in Eatscript — and share any animation as a standalone `.eats` file or GitHub Gist (`?gist=`).

👉 Full single-page reference: [Victory Animations Cheatsheet](/engine/cheatsheet#victory) · [Package Constructors](/engine/cheatsheet#packages)

---

## Quick Start

### 1. Choose a Built-in Style for a Game
Inside a game's `on_deal` or top-level setup, set the banner text and default celebration style:

```python
doc_victory("ROYAL TRIUMPH", "All four foundations completed!")
doc_victory_anim("deck_drop", source="all_piles", count=52)
```

You can also reference any registered custom victory animation by ID:

```python
doc_victory_anim("grand_finale")
```

### 2. Override in a Preset or Settings
Presets (`sol.define_preset`) and Settings (`game.victory_anim`) reference any built-in or user-registered victory animation by its string ID (or `"game_default"` to defer to the active game):

```python
sol.define_preset({
    id: "retro_arcade",
    name: "Retro Arcade",
    victory_anim: "cascade_trails"
})
```

> **Live Preview:** Open **Settings → Game → Victory Animation** and click **PREVIEW** to test any built-in or custom animation live over the tabletop without finishing a hand or affecting statistics. Click anywhere or press `Esc` to return to Settings.

---

## Built-in Victory Styles

All 6 built-in styles are pre-registered in `VictoryAnimRegistry` and available everywhere (Settings, Command Palette, Presets, and Game Scripts):

| ID | Aliases | Default `source` | Description |
| :--- | :--- | :--- | :--- |
| `cascade_bounce` | `cascade` | `foundation` | Classic solitaire bouncing card cascade launching from foundation piles. |
| `figure_eight` | `figure8`, `figure_8` | `all_piles` | Ribbon of cards sweeping through a 3D Lissajous figure-8 loop. |
| `spiral_vortex` | `spiral` | `all_piles` | Cards orbiting and pulsing into a swirling 3D vortex. |
| `orbit_ring` | `orbit` | `all_piles` | Cards rising into a tilted 3D planetary halo around the table. |
| `fireworks` | `firework`, `firework_burst` | `synthetic_deck` | Card rockets launching upward and bursting into spinning showers. |
| `deck_drop` | `deckdrop`, `scatter_vacuum` | `all_piles` | All remaining card stacks lift, drop onto the felt, scatter across the table, and vacuum back. |

---

## Defining Custom Victory Packs (`sol.define_victory_anim`)

Any `.eats` file can register one or more named victory animations with `sol.define_victory_anim({...})`. Registered animations automatically appear in **Settings → Victory Animation**, `sol.set_setting("game.victory_anim", "<id>")`, the Command Palette, and Presets.

### Declarative Multi-Stage Choreography

Combine multiple built-in stages (or compose other registered animations via `anim:` / `preset:`) on a shared timeline:

```python
sol.define_victory_anim({
    id: "grand_finale",
    name: "Grand Finale",
    author: "SolEngine",
    description: "Deck drop into a classic trailing cascade and firework bursts.",
    stages: [
        { type: "deck_drop", source: "all_piles", duration: 4.5, loop: False },
        {
            type: "cascade_bounce",
            source: "all_piles",
            delay: 4.5,
            speed: 1.15,
            trail: True,
            trail_length: 8,
            trail_spacing: 0.04,
            trail_alpha: 0.48
        },
        { anim: "fireworks", delay: 5.2 }
    ]
})
```

For single-stage variants, you can omit `stages` and place the stage fields directly on the top-level dict:

```python
sol.define_victory_anim({
    id: "cascade_trails",
    name: "Retro Trails",
    description: "Classic bouncing cascade with fading ghost trails.",
    type: "cascade_bounce",
    source: "foundation",
    speed: 1.1,
    trail: True,
    trail_length: 10,
    trail_spacing: 0.038,
    trail_alpha: 0.52
})
```

### Stage Parameter Reference

These fields work in `sol.define_victory_anim({ stages: [{ ... }] })`, `victory_add_stage({...})`, and positional/keyword calls to `victory_add_stage(...)` or `doc_victory_anim(...)`:

| Parameter | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `type` | `string` | `"cascade_bounce"` | Built-in motion primitive (`cascade_bounce`, `figure_eight`, `spiral_vortex`, `orbit_ring`, `fireworks`, `deck_drop`). |
| `anim` / `preset` | `string` | — | Compose another registered victory animation's stages into this timeline (offset by `delay`). |
| `source` | `string` | Per-type default | Card source: `"foundation"`, `"all_piles"` (`"all"`), or `"synthetic_deck"` (`"deck"`). |
| `delay` | `float` | `0.0` | Seconds after victory before this stage begins. |
| `duration` | `float` | `0.0` | Active duration in seconds (`0.0` = run indefinitely). |
| `stagger` | `float` | `0.08` | Launch delay between consecutive cards (or rockets). |
| `speed` | `float` | `1.0` | Motion speed multiplier (min `0.05`). |
| `amp_x` | `float` | `0.34` | Horizontal amplitude (fraction of table width when `<= 1.0`, or pixels when `> 1.0`). |
| `amp_y` | `float` | `0.26` | Vertical amplitude (fraction of table height when `<= 1.0`, or pixels when `> 1.0`). |
| `gravity` | `float` | `680.0` | Downward acceleration in px/s² (used by `fireworks`). |
| `spin` | `float` | `1.0` | Rotational spin multiplier. |
| `count` | `int` | `0` | Card/rocket count override (`0` = all source cards, or 4 rockets for `fireworks`). |
| `burst_count` | `int` | `13` | Cards per firework burst (`1..52`). |
| `loop` | `bool` | `True` | Repeat cyclic stages (`deck_drop`, `fireworks`). |
| `trail` | `bool` | `False` | Enable fading ghost card trails behind airborne cards. |
| `trail_length` | `int` | `6` | Number of trail ghost snapshots (`1..16`). |
| `trail_spacing` | `float` | `0.045` | Time spacing in seconds between trail snapshots (`0.015..0.25`). |
| `trail_alpha` | `float` | `0.42` | Peak opacity of the newest trail ghost (`0.05..1.0`). |

### Inline Game Choreography Helpers

Games can also build a multi-stage sequence directly without registering a global pack:

```python
victory_clear_stages()
victory_add_stage({ type: "spiral_vortex", source: "all_piles", duration: 3.5 })
victory_add_stage({ type: "fireworks", source: "synthetic_deck", delay: 3.0, count: 5 })
```

---

## Scripted Victory Animations (`on_init` / `on_frame`)

For completely custom 3D motion, stateful physics, suit-sorted formations, or pointer-interactive celebrations, pass `on_frame` (and optionally `on_init`) to `sol.define_victory_anim`:

```python
def helix_init():
    # Optional one-time setup when victory begins
    vic.set_trail(True, 6, 0.04, 0.36)

def helix_frame(t, dt):
    n = vic.card_count()
    cx = vic.width() * 0.5
    cy = vic.height() * 0.5
    mx = vic.mouse_x()
    my = vic.mouse_y()
    down = vic.mouse_down()
    blend = vic.smoothstep(0.0, 0.75, t)

    for i in range(n):
        strand = (i % 2) * 3.1415926
        phase = t * 2.3 + i * 0.26 + strand
        tx = cx + math.cos(phase) * (vic.width() * 0.28)
        ty = cy + ((i / max(1, n - 1)) - 0.5) * (vic.height() * 0.65)
        tz = 95.0 + math.sin(phase) * 72.0

        x = vic.lerp(vic.start_x(i), tx, blend)
        y = vic.lerp(vic.start_y(i), ty, blend)
        if down:
            x = vic.lerp(x, mx, 0.28)
            y = vic.lerp(y, my, 0.28)

        vic.set_card(
            i, x, y, tz,
            phase,
            0.25 * math.sin(phase),
            0.20 * math.cos(phase),
            scale=1.0 + 0.08 * math.sin(phase)
        )

sol.define_victory_anim({
    id: "dna_helix",
    name: "DNA Helix",
    description: "Interactive twin-strand 3D card helix with fading trails.",
    source: "all_piles",
    on_init: helix_init,
    on_frame: helix_frame
})
```

### Runtime Architecture & Safety

- Each scripted victory runs in an **isolated Eatscript evaluator** — module globals (`vx = []`, `vy = []`, etc.) persist across frames for stateful physics and reset cleanly on every new victory or deal.
- `on_frame(t, dt)` is invoked **once per frame** (not once per card), keeping interpreter overhead minimal on desktop and WebAssembly.
- All transform values are sanitized against `NaN`/`Inf`, `z` is clamped to `[0, 650]`, `scale` to `[0.05, 4.0]`, `alpha` to `[0, 1]`, and spawned cards are capped at **256**.
- If a script encounters a runtime error, SolEngine logs the message once and automatically falls back to built-in stages without stalling the renderer.
- Every visible scripted card automatically participates in 3D shadow casting, Z-sorting, and the smooth `VictoryGather` sweep when dealing the next hand.

### `vic.*` API Reference

#### Table, Time & Pointer

| Function | Returns | Description |
| :--- | :--- | :--- |
| `vic.width()` / `vic.height()` | `float` | Current tabletop viewport width and height in pixels. |
| `vic.card_w()` / `vic.card_h()` | `float` | Current board card width and height in pixels. |
| `vic.time()` / `vic.dt()` | `float` | Elapsed victory time and clamped frame delta (`<= 0.10s`). |
| `vic.mouse_x()` / `vic.mouse_y()` | `float` | Current pointer coordinates in tabletop space. |
| `vic.mouse_down()` | `bool` | `True` while the primary mouse button is held. |

#### Card Queries

| Function | Returns | Description |
| :--- | :--- | :--- |
| `vic.card_count()` | `int` | Total number of active victory cards. |
| `vic.card_rank(i)` / `vic.card_suit(i)` | `int` | Card rank (`1..13`, Ace=1, King=13) and suit (`0..3`). |
| `vic.card_pile(i)` / `vic.card_index_in_pile(i)` | `int` | Source pile index and card index within that pile. |
| `vic.start_x(i)` / `vic.start_y(i)` | `float` | Card center position on the board when victory started. |
| `vic.get_x(i)` / `vic.get_y(i)` / `vic.get_z(i)` | `float` | Current 3D card center coordinates. |
| `vic.get_yaw(i)` / `vic.get_pitch(i)` / `vic.get_roll(i)` | `float` | Current 3D Euler rotations in radians. |
| `vic.get_alpha(i)` | `float` | Current card opacity (`0..1`). |

#### Card Transforms, Lifecycle & Trails

| Function | Description |
| :--- | :--- |
| `vic.set_card(i, x, y, z, yaw, pitch, roll, scale=..., alpha=..., visible=...)` | Update position, 3D orientation, and optional `scale`, `alpha`, `visible` kwargs in one call. |
| `vic.set_pos(i, x, y, z)` | Set 3D card center position. |
| `vic.set_rot(i, yaw, pitch, roll)` | Set 3D Euler rotations in radians. |
| `vic.set_scale(i, s)` | Set per-card scale multiplier (`0.05..4.0`). |
| `vic.set_alpha(i, a)` | Set per-card opacity (`0.0..1.0`, scales card body and shadow). |
| `vic.set_visible(i, b)` | Show or hide card `i`. |
| `vic.set_face_up(i, b)` | Convenience setter orienting card `i` face-up (`yaw = 0`) or face-down (`yaw = π`). |
| `vic.spawn_card(suit, rank, x, y, z)` | Spawn a synthetic card and return its index (or `-1` at the 256-card cap). |
| `vic.clear_cards()` | Remove all current victory cards (useful in `on_init` for purely generative bursts). |
| `vic.set_trail(enabled, length=6, spacing=0.045, alpha=0.42)` | Enable or tune fading ghost card trails for scripted animations. |

#### Rate-Limited Audio & Math Helpers

| Function | Description |
| :--- | :--- |
| `vic.play_sfx(sound="snap", intensity=0.55, pan=0.0, pitch=1.0)` | Trigger a foley cue routed through `VictoryAudioDriver`'s token-bucket rate limiter. Supported sounds: `"snap"`, `"flip"`, `"deal"`, `"place"`, `"slide"`, `"shuffle"`, `"magic"`, `"chime"`. |
| `vic.hash(seed)` | Deterministic pseudo-random float in `[0.0, 1.0)`. |
| `vic.clamp(v, lo, hi)` | Clamp `v` into `[lo, hi]`. |
| `vic.lerp(a, b, t)` | Linear interpolation `a + (b - a) * t`. |
| `vic.smoothstep(edge0, edge1, x)` | Hermite smooth interpolation in `[0.0, 1.0]`. |

---

## Override Precedence

When a hand is won, SolEngine resolves which victory animation to play in the following order:

1. **Per-Game Profile override** (`gameProfiles[gameId].victoryAnimId`, if set and not `"game_default"`).
2. **Global Settings override** (`game.victory_anim`, if not `"game_default"`).
3. **Active Game choreography** (`doc_victory_anim` / `victory_add_stage` declared by the game script).
4. **Engine fallback** (`cascade_bounce`).

---

## Sharing via GitHub Gist

Standalone victory animation `.eats` files — or themed bundles combining a game, deck, theme, sound pack, preset, and custom victory animation — can be dragged directly onto the tabletop or shared via URL:

```text
https://solitaireengine.org/?gist=<GIST_ID>
```

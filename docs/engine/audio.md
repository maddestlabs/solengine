---
title: Audio, Foley, Ambience & Music
---

# Audio, Foley, Ambience & Tracker Music

SolEngine synthesizes card snaps, felt slides, shuffles, and 3D spatialized environmental soundscapes procedurally in real time via `miniaudio`, while also supporting embedded WAV/OGG samples, EatSfxr arcade presets, and tracker music modules (`.mod`, `.xm`, `.it`, `.s3m`).

👉 Quick signature index: [Audio & Ambience Cheatsheet](/engine/cheatsheet#audio_ambience)

---

## 1. Foley Sound Packs (`sol.define_sound_pack` & `audio.*`)

Sound pack scripts live in `sounds/*.eats` and register themselves with `sol.define_sound_pack({...})`. Inside `configure()`, you can tune the physical card-stock model, layer custom DSP oscillators and filtered noise bursts, define 4-mode thin-plate modal resonators, compose riffle sequences, or bind EatSfxr/sample overrides.

```python
def configure():
    audio.set_master_volume(0.95)
    audio.set_master_variance(1.1)

    audio.define_sound("deal", {
        duration: { base: 0.068, dev: 0.12 },
        gain:     { base: 1.15,  dev: 0.06 },
        layers: [
            {
                generator: "noise",
                filter: { type: "bandpass", cutoff: { base: 1450.0, dev: 0.08 }, q: 1.10 },
                env: { attack: 0.005, decay: 1.6, curve: "sine" },
                weight: { base: 0.75, dev: 0.12 }
            },
            {
                generator: "sine",
                freq_start: { base: 110.0, dev: 0.05 },
                freq_end:   { base: 65.0,  dev: 0.06 },
                env: { attack: 0.002, decay: 12.0, curve: "punch" },
                weight: { base: 0.35, dev: 0.15 }
            }
        ]
    })

sol.define_sound_pack({
    id: "heavy_oak",
    name: "Heavy Oak Table",
    author: "Maddest Labs",
    description: "Deep sub-bass resonance and authoritative card landings.",
    configure: configure
})
```

### Organic Variance (`{ base, dev }`)

Most numeric fields in `audio.define_sound` accept either a plain number (`1450.0`) or a variance dict (`{ base: 1450.0, dev: 0.08 }`).
- `base`: nominal center value.
- `dev`: fractional random deviation applied per trigger, scaled by `audio.set_master_variance(v)` (`0.0` = deterministic, `1.0` = natural human play, up to `3.0`).

---

### `audio.define_sound(event_id, spec)` Backends

A sound definition selects one of four synthesis backends depending on which keys you provide:

| Priority | Trigger Key(s) | Backend | Use Case |
| :--- | :--- | :--- | :--- |
| 1 | `remap: "target_id"` | **Alias** | Route one sound ID to another canonical sound |
| 2 | `sfxr: "..."` or `{ ... }` | **EatSfxr** | Retro arcade / UI / RPG sound effects |
| 3 | `modes: [...]` | **Modal Resonators** | Physical thin-plate cardstock, wood, glass, or chip impacts |
| 4 | `layers: [...]` | **Layered DSP** | Custom multi-oscillator & filtered noise synthesis |
| 5 | *(none of the above)* | **Parameter Override** | Adjust `gain`, `pan`, or `duration` while keeping the built-in physical routine |

Top-level fields supported on every `define_sound` dict: `duration` (seconds), `gain` / `volume`, and `pan` (`-1.0` left to `+1.0` right).

#### Layered DSP (`layers[]`)

Each sound supports up to **4 parallel layers** (`layers: [ ... ]`):

| Field | Values / Format | Description |
| :--- | :--- | :--- |
| `generator` *(or `type`)* | `"noise"`, `"sine"`, `"triangle"` (`"tri"`), `"square"` (`"pulse"`), `"saw"` (`"sawtooth"`) | Oscillator or noise source (default `"noise"`). |
| `duty` | `0.05` – `0.95` | Pulse duty cycle for `"square"` / `"pulse"` (default `0.5`). |
| `freq` | Hz or `{ base, dev }` | Constant oscillator pitch (sets both `freq_start` and `freq_end`). |
| `freq_start`, `freq_end` | Hz or `{ base, dev }` | Pitch sweep start and end frequencies (great for sub-bass thumps and UI chirps). |
| `filter` | `{ type, cutoff, q }` | Biquad filter: `type` is `"lowpass"` (`"lp"`), `"highpass"` (`"hp"`), `"bandpass"` (`"bp"`), or `"none"`. `cutoff` *(or `freq`)* and `q` *(or `resonance`)* accept `{ base, dev }`. |
| `env` | String or `{ attack, decay, curve }` | Envelope shape: `"sine"` (`"halfsine"`), `"punch"` (`"sub"`), `"linear"`, `"attack_release"` (`"ar"`), or `"exponential"`. `attack` is in seconds; `decay` is exponential decay rate. |
| `weight` *(or `gain`, `layer_weight`)* | Float or `{ base, dev }` | Relative mix weight for this layer. |

#### Modal Resonators (`modes[]`, `peel_friction`, `landing`)

For physical cardstock, wood, ceramic, or glass impacts (see [FOLEY_RESYNTHESIS_PIPELINE.md](../pipelines/FOLEY_RESYNTHESIS_PIPELINE.md)):

- **`modes`** *(up to 4 entries)*: each dict accepts `freq` *(or `freq_base`/`freq_dev`)*, `decay` *(or `decay_base`/`decay_dev`, in seconds)*, `gain` *(or `weight`)*, and `q` *(or `resonance`)*.
- **`peel_friction`**: pre-snap thumb/card friction — `{ duration, filter_cutoff, gain }` (also accepts `duration_base`/`duration_dev`, `cutoff`, `gain_base`).
- **`landing`**: delayed surface impact — `{ delay, thud_frequency, gain, double_tap_chance, double_tap_split }` (also accepts `delay_base`/`delay_dev`, `freq`, `gain_base`).

---

### Timed Sequences (`audio.define_sequence`)

Compose multi-event patterns such as riffle shuffles:

```python
audio.define_sequence("shuffle", {
    intro_sound: "sweep",
    intro_gain:  0.95,
    flips: {
        count: { min: 7, max: 9 },
        base_gap: 0.062,
        gap_jitter: 0.14,
        deal_to_place_delay: { base: 0.038, dev: 0.10 },
        double_drop_chance: 0.30,
        double_drop_delay: { min: 0.009, max: 0.015 },
        stereo_alternation: 0.15
    },
    interspersed_sweeps: {
        chance: 0.45,
        max_sweeps: 3
    }
})
```

---

### Physical Card-Stock Parameters & Presets

Tune the built-in physical foley engine directly with `audio.set_physical_params({...})` or initialize it from a preset with `audio.apply_preset(name)`:

| Parameter | Typical Range | Effect |
| :--- | :--- | :--- |
| `velvet_density` | `2000` – `6500` | Micro-fiber Velvet Noise collision impulses per second |
| `edge_snap` | `0.0` – `1.5` | Sub-millisecond Dirac edge transient crispness |
| `air_boost` | `-3.0` – `+10.0` dB | High-shelf acoustic air presence (`8–14 kHz`) |
| `comb_delay` | `0.00008` – `0.0004` s | Card-edge aperture comb dispersion delay |
| `felt_damping` | `4000` – `14000` Hz | Lowpass absorption ceiling of the table surface |
| `card_rigidity` | `2000` – `5000` Hz | Card flexion resonant frequency |
| `flanger_depth` | `0.0` – `0.001` s | Optional metallic/sci-fi flanger modulation depth (`0.0` = off) |
| `flanger_rate` | `0.2` – `5.0` Hz | Flanger LFO speed |
| `flanger_feedback` | `0.0` – `0.8` | Flanger feedback resonance |

**Built-in `audio.apply_preset(name)` values:**
- `"casino"` *(aliases: `"casino_baize"`, `"default"`)* — balanced casino baize & linen stock
- `"plastic"` *(aliases: `"copag"`, `"copag_plastic"`)* — crisp, bright 100% PVC plastic cards
- `"bicycle"` *(aliases: `"vintage_bicycle"`, `"paper"`)* — warm, softer vintage paper stock
- `"glass"` *(alias: `"crystal"`)* — loads `sounds/glass_crystal.eats` crystalline modal pack
- `"futuristic"` *(aliases: `"cyberdeck"`, `"scifi"`)* — bright stock with subtle flanger sheen

---

### Unified Sound Registry & Per-Sound Overrides

All engine, UI, gameplay, and custom game sounds route through a unified **SoundRegistry** organized into canonical namespaces:
- **`card.*`** — Core card foley (`card.snap`, `card.deal`, `card.place`, `card.shuffle`, `card.flip`, `card.slide`, `card.drag`, `card.texas_pitch`)
- **`ui.*`** — Dedicated interface cues (`ui.click`, `ui.confirm`, `ui.cancel`, `ui.tab`, `ui.slider`, `ui.open`, `ui.close`, `ui.keypad`)
- **`game.*`** — Gameplay milestones (`game.foundation`, `game.streak`, `game.magic_tine`, `game.spectre_whisper`)
- **`sfx.*`** — Built-in arcade/EatSfxr presets (`sfx.slash`, `sfx.hurt`, `sfx.heal`, `sfx.equip`, `sfx.flee`, `sfx.defeat`) and game-scoped sounds registered via `audio.register_sound(id, params)`

Sound packs can override any canonical ID, alias sounds with `audio.map_sound(id, target_id, gain?)`, embed custom WAV/OGG samples with `audio.embed_sound(event_id, base64_or_path)`, inspect registered IDs with `audio.list_sounds(category?)`, and trigger sounds via `audio.play(id, intensity?, pan?, pitch?)`. Players can also mute, scale volume, or remap any sound individually in **Settings → Audio**.

---

## 2. Procedural Ambience (`sol.define_ambience`)

Ambience scripts live in `ambience/*.eats` and declare layered continuous beds, stochastic grains, ocean waves, and mechanical soundscapes routed through a configurable **room acoustics** engine, **3D binaural spatializer**, and optional **`music_fx`** scene filter.

### Top-Level Schema

| Key | Type | Description |
| :--- | :--- | :--- |
| `id` | `string` | Unique identifier (e.g. `"campfire"`, `"ocean_surf"`). |
| `name` | `string` | Display name shown in the Ambience picker. |
| `master_gain` | `float` (`0.0` – `2.0`) | Overall output trim for the ambience (default `1.0`). |
| `acoustics` | `dict` *(optional)* | Room early-reflection & open-air model. If omitted, inferred from `id`. |
| `music_fx` | `dict` *(optional)* | Filters and spatializes background tracker music into the physical scene. |
| `layers` | `list<dict>` | Up to **12** simultaneous synthesis layers (each exposed in the Ambience Mixer). |

---

### Room Acoustics (`acoustics`)

Controls the direct-path air absorption, proximity low-mid shelf, and sparse velvet-noise early-reflection FIR applied to both ambience and card foley:

| Preset (`preset`) | Aliases | `open_air` | `reflection_gain` | `room_size_ms` | `wall_damping_hz` | `air_cutoff_hz` | `low_mid_cut_db` |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| `"open_air"` | `"beach"`, `"outdoor"` | `1.0` | `0.0` | `0.0` | `4000` | `11200` | `-2.6` |
| `"woodland"` | `"forest"` | `0.78` | `0.035` | `28.0` | `2600` | `12600` | `-1.8` |
| `"warm_room"` | `"parlor"`, `"room"` | `0.0` | `0.095` | `17.0` | `3400` | `15800` | `0.0` |
| `"stone_hall"` | `"vault"`, `"dungeon"` | `0.0` | `0.22` | `64.0` | `6400` | `16500` | `0.0` |
| `"neutral_room"` | *(default)* | `0.0` | `0.0` | `0.0` | `4000` | `20000` | `0.0` |

Any field can be overridden individually on top of `preset`:
- `open_air` (`0.0` – `1.0`): strips indoor warmth and scales open-air card foley cues.
- `reflection_gain` (`0.0` – `0.55`): wet gain of the early-reflection tap bank.
- `room_size_ms` (`0.0` – `82.0`): maximum early-reflection delay span in milliseconds.
- `wall_damping_hz` (`800` – `16000`): lowpass absorption of reflected wall energy.
- `air_cutoff_hz` (`3000` – `20000`): direct-path high-frequency air roll-off.
- `low_mid_cut_db` (`-12.0` – `+3.0`): 320 Hz low-shelf proximity cut/boost.

---

### Music Scene FX (`music_fx`)

Integrates tracker music into the environment (for example, making music sound like it is playing from a distant radio, gramophone, or neighboring room):

| Key | Range | Default | Description |
| :--- | :---: | :---: | :--- |
| `enabled` | `bool` | `true` | Enable/disable scene processing when `music_fx` is present. |
| `lowpass_hz` *(or `cutoff`)* | `180` – `20000` Hz | `20000` | Lowpass muffling cutoff (e.g. `1800` for through-a-wall warmth). |
| `highpass_hz` | `20` – `6000` Hz | `20` | Highpass roll-off (e.g. `520` for small speaker / distant transit radio). |
| `q` | `0.35` – `4.0` | `0.707` | Filter resonance. |
| `azimuth` | `-180` – `+180`° | `0.0` | Horizontal source angle (`-` left, `+` right). |
| `elevation` | `-90` – `+90`° | `0.0` | Vertical source angle (`-` below, `+` above). |
| `distance` | `0.8` – `40.0` m | `2.5` | Perceived distance attenuation. |
| `stereo_width` | `0.0` – `1.0` | `1.0` | `0.0` collapses music to mono point source; `1.0` preserves full stereo. |
| `reverb_send` | `0.0` – `1.0` | `0.0` | Amount of music routed into the room's early reflections. |
| `gain` | `0.1` – `2.0` | `1.0` | Makeup gain scale. |

---

### Ambience Layer Types (`layers[].type`)

| `type` | Aliases | What It Synthesizes |
| :--- | :--- | :--- |
| `"noise_bed"` | *(default)* | Continuous filtered noise (`white`, `pink`, `brown`/`red`) with optional filter & amplitude LFOs. |
| `"stochastic_grains"` | `"grains"` | Poisson-distributed micro-events (raindrops, fire crackles, steam vents, footsteps, foam fizz). |
| `"chirp_spawner"` | `"chirps"` | Pitched sweeping calls and whistles (seabirds, owls, crickets, distant chimes). |
| `"ocean_wave"` | `"ocean_waves"`, `"wave"`, `"waves"` | 3-sub-layer rolling surf engine (granular deep rumble + swept pink surf wash + foam fizz). |
| `"clock_tick"` | `"clock"`, `"escapement"` | Mechanical pendulum / watch escapement ticks. |
| `"music_box"` | `"tines"`, `"celesta"` | Delicate plucked metallic tines / celesta arpeggio notes. |
| `"gear_train"` | `"train_chug"`, `"running_gear"` | Rhythmic heavy mechanical drive / locomotive chug bed. |
| `"gear_mesh"` | `"gear_grit"`, `"ratchet"` | High-frequency metallic gear teeth, ratchets, and pneumatic relay chatter. |
| `"transit_pass"` | `"monorail_pass"`, `"transit"`, `"air_tram"` | Overhead Doppler transit whoosh; automatically sets `spatial: true` and `sync: "transit"` to lock to Transit Gantry lighting gobos. |
| `"clockwork_bird"` | `"automaton_bird"`, `"tech_bird"` | Mechanical automaton songbirds with metallic tonal chirps. |

---

### Common Layer Parameters

| Key | Range / Values | Default | Applies To |
| :--- | :--- | :---: | :--- |
| `name`, `id` | `string` | Auto-generated | All layers (`name` shows in the mixer; `id` is auto-slugified if omitted). |
| `gain` | `0.0` – `2.0` | `0.35` | All layers — base mix gain. |
| `default_level` *(or `default_gain`)* | `0.0` – `2.0` | `1.0` | All layers — initial user slider position in the Ambience Mixer. |
| `color` | `"white"`, `"pink"`, `"brown"` (`"red"`) | `"pink"` | `noise_bed` and noise-backed layers. |
| `filter` | `"none"`, `"lowpass"`, `"highpass"`, `"bandpass"` | `"lowpass"` | `noise_bed`, `gear_train`, `transit_pass`. |
| `cutoff` | `20` – `20000` Hz | `1000` | Filtered layers (`music_box` defaults to `20000`). |
| `q` | `0.1` – `20.0` | `0.707` | Filter / grain resonance. |
| `lfo_rate` | `0.0` – `20.0` Hz | `0.0` | Slow modulation LFO frequency. |
| `lfo_depth` | `>= 0.0` Hz | `0.0` | Filter cutoff modulation depth in Hz. |
| `amp_mod` | `0.0` – `0.95` | `0.0` | Amplitude modulation depth driven by `lfo_rate`. |
| `detune` *(or `detune_cents`)* | `0.0` – `60.0` cents | `22.0` | Pitch detune / shimmer for tonal layers (`music_box`, etc.). |
| `rate` | `0.05` – `200.0` /s | `8.0` | Event rate (events/sec for grains/chirps/birds; cadence for clocks/gears). |
| `freq_min`, `freq_max` | `40` – `19000` Hz | `800` – `4000` | Frequency range for grains, chirps, and mechanical layers. |
| `freq_sweep` | `0.1` – `4.0` | `1.0` | Pitch multiplier over a grain/chirp lifetime (`< 1.0` falls, `> 1.0` rises). |
| `attack` | `0.0` – `1.0` s | `0.0` | Grain/chirp attack time (`ocean_wave` uses `0.3` – `12.0` s). |
| `decay` | `0.002` – `1.5` s | `0.02` | Grain/chirp decay time (`ocean_wave` uses `1.0` – `18.0` s). |
| `stereo_spread` | `0.0` – `1.0` | `0.5` | Stereo decorrelation / random pan width. |
| `tonal` | `bool` | `false` | Switches grain/chirp excitation from noise bursts to pitched sine/tonal oscillators. |
| `sync` | `"transit"`, `"transit_gantry"`, `"monorail"` | *(none)* | Synchronizes audio pass timing with the theme's animated Transit Gantry shadow gobo. |

---

### `ocean_wave` Dedicated Parameters

When `type: "ocean_wave"`, each wave cycle blends three synchronized sub-layers (**rumble**, **surf**, and **fizz**):

| Key | Range | Default | Description |
| :--- | :---: | :---: | :--- |
| `period_min`, `period_max` | `1.5` – `45.0` s | `6.0` – `11.0` | Random interval between incoming wave crests. |
| `attack`, `crest`, `decay` *(or `wave_decay`)* | s | `2.8`, `0.65`, `5.5` | Wave build-up, breaking crest hold, and recede tail. |
| `amp_min`, `amp_max`, `floor` | gain | `0.48` – `1.0`, `0.09` | Per-wave peak amplitude range and constant wash floor. |
| `stereo_delay_ms` *(or `stereo_delay`)* | `0` – `800` ms | `260` ms | Inter-channel shoreline propagation delay (creates rolling left↔right wave motion). |
| `rumble_gain`, `rumble_cutoff_min`, `rumble_cutoff_max`, `rumble_density` | — | `0.72`, `80`–`360` Hz, `115` | Deep granular undertow body. |
| `surf_gain`, `surf_cutoff_min`, `surf_cutoff_max` | — | `0.58`, `260`–`2100` Hz | Swept pink-noise surf wash. |
| `fizz_gain`, `fizz_cutoff`, `fizz_density` | — | `0.26`, `3600` Hz, `2200` | High-frequency retreating foam sizzle. |

---

### 3D Binaural Spatialization

Any layer becomes 3D-spatialized as soon as you set `pos`, `azimuth`, `elevation`, `distance`, `drift_rate`, `drift_arc`, or `spatial: true`:

| Key | Range | Default | Description |
| :--- | :---: | :---: | :--- |
| `pos` | `[x, y, z]` meters | — | Cartesian shortcut (auto-computes `azimuth`, `elevation`, `distance`). |
| `azimuth`, `azimuth_spread` | `-180..180`°, `0..180`° | `0.0`, `0.0` | Horizontal angle (`0` = front, `-90` = left, `+90` = right) and per-grain random scatter. |
| `elevation`, `elevation_spread` | `-90..90`°, `0..90`° | `0.0`, `0.0` | Vertical angle (`+` overhead, `-` below table) and per-grain scatter. |
| `distance`, `distance_spread` | `0.5..50` m, `0..30` m | `2.5`, `0.0` | Distance attenuation & air absorption, plus per-grain depth variation. |
| `drift_rate`, `drift_arc` | `0..2` Hz, `0..180`° | `0.0`, `0.0` | Slow orbital pan drift (great for coastal breeze, overhead traffic, or circling birds). |
| `reverb_send` | `0.0` – `1.0` | `0.0` | Wet send into the room's early-reflection network. |
| `spatial` | `bool` | auto | Explicitly force binaural spatializer on or off. |

---

### Annotated Ambience Examples

#### Open-Air Shoreline (`ambience/ocean_surf.eats`)

```python
sol.define_ambience({
    id: "ocean_surf",
    name: "Ocean Surf",
    master_gain: 1.0,
    acoustics: {
        preset: "open_air",
        air_cutoff_hz: 11200.0,
        low_mid_cut_db: -2.6
    },
    layers: [
        {
            name: "Rolling Waves",
            type: "ocean_wave",
            gain: 0.72,
            period_min: 10.5, period_max: 17.5,
            attack: 3.1, crest: 0.72, decay: 6.2,
            stereo_delay_ms: 300.0,
            rumble_gain: 0.78, surf_gain: 0.54, fizz_gain: 0.30
        },
        {
            name: "Distant Seabirds",
            type: "chirp_spawner",
            tonal: true,
            rate: 0.07,
            freq_min: 1550.0, freq_max: 2450.0, freq_sweep: 0.84,
            decay: 0.24, gain: 0.14,
            azimuth: 0.0, azimuth_spread: 115.0,
            elevation: 46.0, distance: 15.0
        }
    ]
})
```

#### Mechanical Metropolis with `music_fx` & Transit Sync (`ambience/clockwork_cyberpunk.eats`)

```python
sol.define_ambience({
    id: "clockwork_cyberpunk",
    name: "Clockwork Cyberpunk",
    master_gain: 1.0,
    acoustics: {
        preset: "stone_hall",
        open_air: 0.28,
        reflection_gain: 0.24,
        room_size_ms: 46.0,
        wall_damping_hz: 3200.0
    },
    music_fx: {
        highpass_hz: 520.0, q: 0.78,
        azimuth: -36.0, elevation: 16.0, distance: 11.5,
        stereo_width: 0.32, reverb_send: 0.52, gain: 1.05
    },
    layers: [
        {
            name: "Civic Clockwork Drive",
            type: "gear_train",
            rate: 3.6, freq_min: 210.0,
            filter: "lowpass", cutoff: 340.0, q: 1.75,
            gain: 0.20, azimuth: 42.0, distance: 6.8, reverb_send: 0.34
        },
        {
            name: "Elevated Monorail (Transit Sync)",
            type: "transit_pass",
            sync: "transit",
            rate: 6.8, freq_min: 155.0, cutoff: 820.0, q: 1.25,
            gain: 0.62, distance: 3.8, reverb_send: 0.48
        }
    ]
})
```

---

## 3. Tracker Music & Playlists (`sol.define_music` & `sol.define_playlist`)

Register tracker modules (`.mod`, `.xm`, `.it`, `.s3m`) from local paths, remote URLs, or inline base64, and group them into playlists:

```python
sol.define_music({
    id: "parlor_waltz",
    name: "Parlor Waltz",
    url: "./music/parlor_waltz.xm"
})

sol.define_playlist({
    id: "evening_study",
    name: "Evening Study",
    tracks: ["parlor_waltz"]
})
```

For offline WAV-to-modal foley analysis and DSP internals, see [FOLEY_RESYNTHESIS_PIPELINE.md](../pipelines/FOLEY_RESYNTHESIS_PIPELINE.md).

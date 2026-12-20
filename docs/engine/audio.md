---
title: Audio, Foley, Ambience & Music
---

# Audio, Foley, Ambience & Tracker Music

SolEngine synthesizes card snaps, felt slides, shuffles, and environmental atmospheres procedurally in real time via `miniaudio`, while also supporting embedded WAV/OGG samples and tracker music modules (`.mod`, `.xm`, `.it`, `.s3m`).

👉 Full single-page reference: [Audio & Ambience Cheatsheet](/engine/cheatsheet#audio_ambience)

---

## Foley Sound Packs (`sol.define_sound_pack` & `audio.*`)

Sound packs define layered DSP sounds (filtered noise bursts, modal resonators, sine thumps, and envelopes with organic per-trigger `dev` variance) or multi-step timed sequences:

```python
sol.define_sound_pack({
    id: "heavy_oak",
    name: "Heavy Oak Table",
    author: "Maddest Labs",
    description: "Deep sub-bass resonance and authoritative card landings."
})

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
            }
        ]
    })
```

You can also bind custom samples via `audio.embed_sound(event_id, base64_or_path)`, compose riffles/fanfares with `audio.define_sequence(event_id, steps)`, or tune card stiffness & table damping with `audio.set_physical_params(...)`.

### Unified Sound Registry & Per-Sound Overrides

All engine, UI, gameplay, and custom game sounds route through a unified **SoundRegistry** organized into canonical namespaces:
- **`card.*`** — Core card foley (`card.snap`, `card.deal`, `card.place`, `card.shuffle`, `card.flip`, `card.slide`, `card.drag`, `card.texas_pitch`)
- **`ui.*`** — Dedicated interface cues (`ui.click`, `ui.confirm`, `ui.cancel`, `ui.tab`, `ui.slider`, `ui.open`, `ui.close`, `ui.keypad`)
- **`game.*`** — Gameplay milestones (`game.foundation`, `game.streak`, `game.magic_tine`, `game.spectre_whisper`)
- **`sfx.*`** — Built-in arcade/EatSfxr presets (`sfx.slash`, `sfx.hurt`, `sfx.heal`, `sfx.equip`, `sfx.flee`, `sfx.defeat`) and game-scoped sounds registered via `audio.register_sound(id, params)` or `define_sfx(id, params)`

Sound packs can override any canonical ID (including game-specific SFX), alias sounds with `audio.map_sound(id, target_id)`, inspect available IDs with `audio.list_sounds()`, and trigger sounds via `audio.play(id, ...)`. Players can also mute, scale volume, or remap any sound individually in **Settings → Audio**.

---

## Procedural Ambience (`sol.define_ambience`)

Ambience scripts layer continuous filtered noise beds and stochastic spatial events (raindrops, ember crackles, distant owls, clock ticks) through a configurable room acoustics model:

```python
sol.define_ambience({
    id: "campfire",
    name: "Campfire",
    master_gain: 1.0,
    acoustics: {
        preset: "woodland",
        open_air: 0.80,
        reflection_gain: 0.03,
        room_size_ms: 28.0,
        wall_damping_hz: 2600.0
    },
    layers: [
        {
            name: "Fire Rumble",
            type: "noise_bed",
            color: "brown",
            filter: "lowpass",
            cutoff: 280.0,
            q: 0.707,
            gain: 0.36
        }
    ]
})
```

---

## Tracker Music & Playlists (`sol.define_music` & `sol.define_playlist`)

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

For DSP synthesis internals, see [FOLEY_RESYNTHESIS_PIPELINE.md](../pipelines/FOLEY_RESYNTHESIS_PIPELINE.md).

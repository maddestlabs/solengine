// SolLite Procedural Web Audio Engine
// - Minimal tactile card foley (stereo-panned)
// - "Clockwork Aviary" procedural ambience:
//     * Warm conservatory air bed
//     * Brass escapement tick & micro gear-train
//     * Subtle automaton / tech-bird crystalline chirps
//     * Distant miniature clockwork train pass-bys & soft brass whistle

const STORAGE_KEY = 'sollite_audio_v1';

const DEFAULT_CONFIG = {
  muted: false,
  foleyVol: 0.55,
  ambienceVol: 0.45,
  gearsVol: 0.55,
  birdsVol: 0.60,
  trainVol: 0.50,
};

export class SolLiteAudio {
  constructor() {
    this.ctx = null;
    this.masterGain = null;
    this.foleyGain = null;
    this.ambienceGain = null;
    this.gearsGain = null;
    this.birdsGain = null;
    this.trainGain = null;
    this.reverbSend = null;

    this.noiseBuf = null;
    this.pinkBuf = null;
    this.running = false;
    this.timers = [];
    this.tickPhase = 0;

    this.config = this._loadConfig();
  }

  _loadConfig() {
    try {
      const raw = localStorage.getItem(STORAGE_KEY);
      if (raw) return { ...DEFAULT_CONFIG, ...JSON.parse(raw) };
    } catch {}
    return { ...DEFAULT_CONFIG };
  }

  _saveConfig() {
    try {
      localStorage.setItem(STORAGE_KEY, JSON.stringify(this.config));
    } catch {}
  }

  getConfig() {
    return { ...this.config };
  }

  setConfig(patch) {
    Object.assign(this.config, patch);
    this._saveConfig();
    this._applyGains();
  }

  unlock() {
    if (!this.ctx) {
      const AC = window.AudioContext || window.webkitAudioContext;
      if (!AC) return;
      this.ctx = new AC();
      this._buildGraph();
      this._startAmbience();
    }
    if (this.ctx && this.ctx.state === 'suspended') {
      this.ctx.resume().catch(() => {});
    }
  }

  _buildGraph() {
    const ctx = this.ctx;
    this.masterGain = ctx.createGain();
    this.masterGain.connect(ctx.destination);

    this.foleyGain = ctx.createGain();
    this.foleyGain.connect(this.masterGain);

    this.ambienceGain = ctx.createGain();
    this.ambienceGain.connect(this.masterGain);

    // Gentle conservatory stereo delay-reverb for birds, gears & miniature train
    const delayL = ctx.createDelay(0.5);
    const delayR = ctx.createDelay(0.5);
    delayL.delayTime.value = 0.083;
    delayR.delayTime.value = 0.127;

    const fbL = ctx.createGain();
    const fbR = ctx.createGain();
    fbL.gain.value = 0.34;
    fbR.gain.value = 0.32;

    const damp = ctx.createBiquadFilter();
    damp.type = 'lowpass';
    damp.frequency.value = 3400;

    const merger = ctx.createChannelMerger(2);
    const wetGain = ctx.createGain();
    wetGain.gain.value = 0.32;

    this.reverbSend = ctx.createGain();
    this.reverbSend.gain.value = 1.0;

    this.reverbSend.connect(damp);
    damp.connect(delayL);
    damp.connect(delayR);
    delayL.connect(fbR);
    fbR.connect(delayR);
    delayR.connect(fbL);
    fbL.connect(delayL);

    delayL.connect(merger, 0, 0);
    delayR.connect(merger, 0, 1);
    merger.connect(wetGain);
    wetGain.connect(this.ambienceGain);

    // Layer sub-mixers
    this.gearsGain = ctx.createGain();
    this.gearsGain.connect(this.ambienceGain);

    this.birdsGain = ctx.createGain();
    this.birdsGain.connect(this.ambienceGain);

    this.trainGain = ctx.createGain();
    this.trainGain.connect(this.ambienceGain);

    // Pre-generate shared noise buffers (2 seconds)
    const len = ctx.sampleRate * 2;
    this.noiseBuf = ctx.createBuffer(1, len, ctx.sampleRate);
    const w = this.noiseBuf.getChannelData(0);
    for (let i = 0; i < len; i++) w[i] = Math.random() * 2 - 1;

    this.pinkBuf = ctx.createBuffer(1, len, ctx.sampleRate);
    const p = this.pinkBuf.getChannelData(0);
    let b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (let i = 0; i < len; i++) {
      const white = Math.random() * 2 - 1;
      b0 = 0.99886 * b0 + white * 0.0555179;
      b1 = 0.99332 * b1 + white * 0.0750759;
      b2 = 0.96900 * b2 + white * 0.1538520;
      b3 = 0.86650 * b3 + white * 0.3104856;
      b4 = 0.55000 * b4 + white * 0.5329522;
      b5 = -0.7616 * b5 - white * 0.0168980;
      p[i] = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + white * 0.5362) * 0.04;
      b6 = white * 0.115926;
    }

    this._applyGains();
  }

  _applyGains() {
    if (!this.ctx) return;
    const now = this.ctx.currentTime;
    const m = this.config.muted ? 0 : 1;
    this.masterGain.gain.setTargetAtTime(m, now, 0.04);
    this.foleyGain.gain.setTargetAtTime(this.config.foleyVol, now, 0.04);
    this.ambienceGain.gain.setTargetAtTime(this.config.ambienceVol, now, 0.08);
    this.gearsGain.gain.setTargetAtTime(this.config.gearsVol, now, 0.08);
    this.birdsGain.gain.setTargetAtTime(this.config.birdsVol, now, 0.08);
    this.trainGain.gain.setTargetAtTime(this.config.trainVol, now, 0.08);
  }

  _createPanner(panVal) {
    if (this.ctx.createStereoPanner) {
      const p = this.ctx.createStereoPanner();
      p.pan.value = Math.max(-1, Math.min(1, panVal || 0));
      return p;
    }
    const g = this.ctx.createGain();
    return g;
  }

  // ---------------------------------------------------------------------------
  // Clockwork Aviary Ambience
  // ---------------------------------------------------------------------------

  _startAmbience() {
    if (this.running || !this.ctx) return;
    this.running = true;
    const ctx = this.ctx;

    // 1. Warm conservatory room air bed (subtle, soothing low-mid warmth)
    const airSrc = ctx.createBufferSource();
    airSrc.buffer = this.pinkBuf;
    airSrc.loop = true;

    const airLp = ctx.createBiquadFilter();
    airLp.type = 'lowpass';
    airLp.frequency.value = 320;
    airLp.Q.value = 0.7;

    const airGain = ctx.createGain();
    airGain.gain.value = 0.16;

    const airLfo = ctx.createOscillator();
    airLfo.frequency.value = 0.07;
    const airLfoGain = ctx.createGain();
    airLfoGain.gain.value = 45;
    airLfo.connect(airLfoGain);
    airLfoGain.connect(airLp.frequency);

    airSrc.connect(airLp);
    airLp.connect(airGain);
    airGain.connect(this.ambienceGain);
    airSrc.start();
    airLfo.start();

    // 2. Subtle brass gear-train micro-whir (continuous gentle mechanical hum)
    const gearNoise = ctx.createBufferSource();
    gearNoise.buffer = this.pinkBuf;
    gearNoise.loop = true;

    const gearBp = ctx.createBiquadFilter();
    gearBp.type = 'bandpass';
    gearBp.frequency.value = 620;
    gearBp.Q.value = 4.5;

    const gearAmp = ctx.createGain();
    gearAmp.gain.value = 0.025;

    const gearLfo = ctx.createOscillator();
    gearLfo.frequency.value = 4.8; // gentle tooth-mesh flutter
    const gearLfoDepth = ctx.createGain();
    gearLfoDepth.gain.value = 0.009;
    gearLfo.connect(gearLfoDepth);
    gearLfoDepth.connect(gearAmp.gain);

    const gearPan = this._createPanner(0.32);
    gearNoise.connect(gearBp);
    gearBp.connect(gearAmp);
    gearAmp.connect(gearPan);
    gearPan.connect(this.gearsGain);
    gearNoise.start();
    gearLfo.start();

    // 3. Regulator escapement tick-tock (1 Hz gentle horological pulse)
    const tickTimer = setInterval(() => {
      if (!this.ctx || this.ctx.state !== 'running' || this.config.muted) return;
      if (this.config.ambienceVol < 0.01 || this.config.gearsVol < 0.01) return;
      this._triggerEscapementTick();
    }, 1000);
    this.timers.push(tickTimer);

    // 4. Automaton / Tech-Bird chirps (sparse, crystalline mechanical birdsong)
    const scheduleBird = () => {
      const delay = 3200 + Math.random() * 6800;
      const t = setTimeout(() => {
        if (this.ctx && this.ctx.state === 'running' && !this.config.muted &&
            this.config.ambienceVol > 0.01 && this.config.birdsVol > 0.01) {
          this._triggerTechBird();
        }
        scheduleBird();
      }, delay);
      this.timers.push(t);
    };
    scheduleBird();

    // 5. Distant miniature clockwork train pass-bys (every 18-32s)
    const scheduleTrain = () => {
      const delay = 14000 + Math.random() * 18000;
      const t = setTimeout(() => {
        if (this.ctx && this.ctx.state === 'running' && !this.config.muted &&
            this.config.ambienceVol > 0.01 && this.config.trainVol > 0.01) {
          this._triggerMiniatureTrain();
        }
        scheduleTrain();
      }, delay);
      this.timers.push(t);
    };
    // First train arrives pleasantly ~9s after start
    this.timers.push(setTimeout(() => {
      if (this.ctx && this.ctx.state === 'running' && !this.config.muted &&
          this.config.ambienceVol > 0.01 && this.config.trainVol > 0.01) {
        this._triggerMiniatureTrain();
      }
      scheduleTrain();
    }, 9000));
  }

  _triggerEscapementTick() {
    const ctx = this.ctx;
    const now = ctx.currentTime;
    const isTick = (this.tickPhase++ % 2) === 0;

    // Tiny resonant brass impulse
    const osc = ctx.createOscillator();
    osc.type = 'triangle';
    const baseFreq = isTick ? 2320 : 1960;
    osc.frequency.setValueAtTime(baseFreq, now);
    osc.frequency.exponentialRampToValueAtTime(baseFreq * 0.55, now + 0.014);

    const env = ctx.createGain();
    env.gain.setValueAtTime(0.0001, now);
    env.gain.linearRampToValueAtTime(isTick ? 0.048 : 0.036, now + 0.0012);
    env.gain.exponentialRampToValueAtTime(0.0001, now + 0.022);

    const pan = this._createPanner(0.36);
    osc.connect(env);
    env.connect(pan);
    pan.connect(this.gearsGain);
    pan.connect(this.reverbSend);

    osc.start(now);
    osc.stop(now + 0.028);

    // Occasional micro pinion ratchet (20% chance)
    if (Math.random() < 0.22) {
      const clicks = 3 + Math.floor(Math.random() * 4);
      for (let i = 0; i < clicks; i++) {
        const ct = now + 0.18 + i * 0.034;
        const ro = ctx.createOscillator();
        ro.type = 'sine';
        ro.frequency.setValueAtTime(3400 + i * 180, ct);
        const re = ctx.createGain();
        re.gain.setValueAtTime(0.0001, ct);
        re.gain.linearRampToValueAtTime(0.016, ct + 0.001);
        re.gain.exponentialRampToValueAtTime(0.0001, ct + 0.012);
        ro.connect(re);
        re.connect(pan);
        ro.start(ct);
        ro.stop(ct + 0.015);
      }
    }
  }

  _triggerTechBird() {
    const ctx = this.ctx;
    const now = ctx.currentTime;
    const panVal = (Math.random() * 1.3) - 0.65;
    const pan = this._createPanner(panVal);
    pan.connect(this.birdsGain);
    pan.connect(this.reverbSend);

    // Tiny wind-up / valve click before the mechanical songbird sings
    const click = ctx.createOscillator();
    click.type = 'sine';
    click.frequency.setValueAtTime(4200, now);
    const clickEnv = ctx.createGain();
    clickEnv.gain.setValueAtTime(0.0001, now);
    clickEnv.gain.linearRampToValueAtTime(0.012, now + 0.001);
    clickEnv.gain.exponentialRampToValueAtTime(0.0001, now + 0.01);
    click.connect(clickEnv);
    clickEnv.connect(pan);
    click.start(now);
    click.stop(now + 0.012);

    // Pick a delicate musical motif (pentatonic / clockwork flute frequencies)
    const motifs = [
      [2349, 2793, 3136],        // D7-F7-G7 gentle rise
      [2637, 2349, 2093, 2637],  // E7-D7-C7-E7 tiny trill
      [3136, 3520],              // G7-A7 quick two-note chirp
      [2093, 2637, 3136, 2793],  // C7-E7-G7-F7 music-box warble
    ];
    const notes = motifs[Math.floor(Math.random() * motifs.length)];
    let t = now + 0.035;

    for (let i = 0; i < notes.length; i++) {
      const f0 = notes[i] * (0.97 + Math.random() * 0.06);
      const dur = 0.055 + Math.random() * 0.055;

      // Carrier + subtle FM modulator gives a delicate glassy/tech-bird timbre
      const carrier = ctx.createOscillator();
      carrier.type = 'sine';
      carrier.frequency.setValueAtTime(f0 * 0.94, t);
      carrier.frequency.exponentialRampToValueAtTime(f0 * 1.05, t + dur * 0.65);
      carrier.frequency.exponentialRampToValueAtTime(f0 * 0.98, t + dur);

      const mod = ctx.createOscillator();
      mod.type = 'triangle';
      mod.frequency.setValueAtTime(f0 * 2.01, t);
      const modGain = ctx.createGain();
      modGain.gain.setValueAtTime(f0 * 0.08, t);
      modGain.gain.exponentialRampToValueAtTime(4.0, t + dur);

      mod.connect(modGain);
      modGain.connect(carrier.frequency);

      const env = ctx.createGain();
      env.gain.setValueAtTime(0.0001, t);
      env.gain.linearRampToValueAtTime(0.024, t + 0.008);
      env.gain.exponentialRampToValueAtTime(0.0001, t + dur);

      carrier.connect(env);
      env.connect(pan);

      carrier.start(t);
      mod.start(t);
      carrier.stop(t + dur + 0.01);
      mod.stop(t + dur + 0.01);

      t += dur + 0.028 + Math.random() * 0.035;
    }
  }

  _triggerMiniatureTrain() {
    const ctx = this.ctx;
    const now = ctx.currentTime;
    const duration = 6.5 + Math.random() * 3.0;
    const dir = Math.random() < 0.5 ? 1 : -1;

    const pan = this._createPanner(-0.75 * dir);
    if (pan.pan) {
      pan.pan.setValueAtTime(-0.75 * dir, now);
      pan.pan.linearRampToValueAtTime(0.75 * dir, now + duration);
    }

    const bus = ctx.createGain();
    bus.gain.setValueAtTime(0.0001, now);
    bus.gain.linearRampToValueAtTime(1.0, now + duration * 0.35);
    bus.gain.linearRampToValueAtTime(0.9, now + duration * 0.68);
    bus.gain.exponentialRampToValueAtTime(0.0001, now + duration);

    bus.connect(pan);
    pan.connect(this.trainGain);
    pan.connect(this.reverbSend);

    // 1. Rhythmic miniature chug-chug-chug cadence (~6.5 chugs/sec)
    const step = 0.155;
    const chugs = Math.floor(duration / step);
    for (let i = 0; i < chugs; i++) {
      const ct = now + i * step;
      const accent = (i % 4 === 0) ? 1.35 : (i % 2 === 0 ? 1.0 : 0.72);

      const src = ctx.createBufferSource();
      src.buffer = this.noiseBuf;

      const bp = ctx.createBiquadFilter();
      bp.type = 'bandpass';
      bp.frequency.value = (i % 4 === 0) ? 980 : 1280;
      bp.Q.value = 2.4;

      const env = ctx.createGain();
      env.gain.setValueAtTime(0.0001, ct);
      env.gain.linearRampToValueAtTime(0.032 * accent, ct + 0.012);
      env.gain.exponentialRampToValueAtTime(0.0001, ct + 0.095);

      src.connect(bp);
      bp.connect(env);
      env.connect(bus);
      src.start(ct, Math.random() * 1.2, 0.11);

      // Tiny brass rail-joint clack every 8 chugs (da-dum)
      if (i % 8 === 2 || i % 8 === 3) {
        const clack = ctx.createOscillator();
        clack.type = 'triangle';
        clack.frequency.setValueAtTime(i % 8 === 2 ? 1480 : 1620, ct);
        const ce = ctx.createGain();
        ce.gain.setValueAtTime(0.0001, ct);
        ce.gain.linearRampToValueAtTime(0.016, ct + 0.002);
        ce.gain.exponentialRampToValueAtTime(0.0001, ct + 0.018);
        clack.connect(ce);
        ce.connect(bus);
        clack.start(ct);
        clack.stop(ct + 0.022);
      }
    }

    // 2. Occasional ultra-soft distant miniature brass whistle (55% chance)
    if (Math.random() < 0.55) {
      const wt = now + duration * 0.36;
      const wDur = 0.65;
      // Soft major-sixth miniature chime whistle (A5 + F#6)
      [880, 1480].forEach((freq, idx) => {
        const osc = ctx.createOscillator();
        osc.type = 'sine';
        osc.frequency.setValueAtTime(freq * 0.99, wt);
        osc.frequency.linearRampToValueAtTime(freq, wt + 0.08);
        osc.frequency.linearRampToValueAtTime(freq * 0.985, wt + wDur);

        const env = ctx.createGain();
        env.gain.setValueAtTime(0.0001, wt);
        env.gain.linearRampToValueAtTime(idx === 0 ? 0.018 : 0.011, wt + 0.12);
        env.gain.linearRampToValueAtTime(idx === 0 ? 0.014 : 0.008, wt + wDur * 0.72);
        env.gain.exponentialRampToValueAtTime(0.0001, wt + wDur);

        osc.connect(env);
        env.connect(bus);
        osc.start(wt);
        osc.stop(wt + wDur + 0.04);
      });
    }
  }

  // ---------------------------------------------------------------------------
  // Tactile Card Foley
  // ---------------------------------------------------------------------------

  playDeal(panVal = 0) {
    if (!this.ctx || this.config.muted || this.config.foleyVol < 0.01) return;
    const ctx = this.ctx;
    const now = ctx.currentTime;
    const pan = this._createPanner(panVal);
    pan.connect(this.foleyGain);

    // Crisp cardstock brush
    const src = ctx.createBufferSource();
    src.buffer = this.noiseBuf;
    const bp = ctx.createBiquadFilter();
    bp.type = 'bandpass';
    bp.frequency.setValueAtTime(2200 + Math.random() * 500, now);
    bp.frequency.exponentialRampToValueAtTime(1100, now + 0.055);
    bp.Q.value = 1.6;

    const env = ctx.createGain();
    env.gain.setValueAtTime(0.0001, now);
    env.gain.linearRampToValueAtTime(0.18, now + 0.006);
    env.gain.exponentialRampToValueAtTime(0.0001, now + 0.062);

    src.connect(bp);
    bp.connect(env);
    env.connect(pan);
    src.start(now, Math.random() * 1.5, 0.07);
  }

  playPlace(panVal = 0) {
    if (!this.ctx || this.config.muted || this.config.foleyVol < 0.01) return;
    const ctx = this.ctx;
    const now = ctx.currentTime;
    const pan = this._createPanner(panVal);
    pan.connect(this.foleyGain);

    // Soft table thud
    const thud = ctx.createOscillator();
    thud.type = 'sine';
    thud.frequency.setValueAtTime(165 + Math.random() * 25, now);
    thud.frequency.exponentialRampToValueAtTime(58, now + 0.045);

    const te = ctx.createGain();
    te.gain.setValueAtTime(0.0001, now);
    te.gain.linearRampToValueAtTime(0.16, now + 0.003);
    te.gain.exponentialRampToValueAtTime(0.0001, now + 0.05);

    thud.connect(te);
    te.connect(pan);
    thud.start(now);
    thud.stop(now + 0.055);

    // Card edge snap
    const src = ctx.createBufferSource();
    src.buffer = this.noiseBuf;
    const hp = ctx.createBiquadFilter();
    hp.type = 'bandpass';
    hp.frequency.value = 1750 + Math.random() * 350;
    hp.Q.value = 1.3;

    const se = ctx.createGain();
    se.gain.setValueAtTime(0.0001, now);
    se.gain.linearRampToValueAtTime(0.14, now + 0.003);
    se.gain.exponentialRampToValueAtTime(0.0001, now + 0.04);

    src.connect(hp);
    hp.connect(se);
    se.connect(pan);
    src.start(now, Math.random() * 1.5, 0.045);
  }

  playFlip(panVal = 0) {
    if (!this.ctx || this.config.muted || this.config.foleyVol < 0.01) return;
    const ctx = this.ctx;
    const now = ctx.currentTime;
    const pan = this._createPanner(panVal);
    pan.connect(this.foleyGain);

    const src = ctx.createBufferSource();
    src.buffer = this.noiseBuf;
    const bp = ctx.createBiquadFilter();
    bp.type = 'bandpass';
    bp.frequency.setValueAtTime(1400, now);
    bp.frequency.exponentialRampToValueAtTime(3200, now + 0.038);
    bp.Q.value = 2.0;

    const env = ctx.createGain();
    env.gain.setValueAtTime(0.0001, now);
    env.gain.linearRampToValueAtTime(0.13, now + 0.008);
    env.gain.exponentialRampToValueAtTime(0.0001, now + 0.045);

    src.connect(bp);
    bp.connect(env);
    env.connect(pan);
    src.start(now, Math.random() * 1.5, 0.05);
  }

  playCollect(panVal = 0) {
    if (!this.ctx || this.config.muted || this.config.foleyVol < 0.01) return;
    this.playPlace(panVal);
    const ctx = this.ctx;
    const now = ctx.currentTime;
    const pan = this._createPanner(panVal);
    pan.connect(this.foleyGain);

    // Subtle warm brass music-box tine ping
    const osc = ctx.createOscillator();
    osc.type = 'sine';
    osc.frequency.setValueAtTime(1174.66, now); // D6
    const env = ctx.createGain();
    env.gain.setValueAtTime(0.0001, now);
    env.gain.linearRampToValueAtTime(0.065, now + 0.005);
    env.gain.exponentialRampToValueAtTime(0.0001, now + 0.24);
    osc.connect(env);
    env.connect(pan);
    osc.start(now);
    osc.stop(now + 0.26);
  }

  playUndo() {
    if (!this.ctx || this.config.muted || this.config.foleyVol < 0.01) return;
    const ctx = this.ctx;
    const now = ctx.currentTime;
    const src = ctx.createBufferSource();
    src.buffer = this.noiseBuf;
    const bp = ctx.createBiquadFilter();
    bp.type = 'bandpass';
    bp.frequency.setValueAtTime(2400, now);
    bp.frequency.exponentialRampToValueAtTime(900, now + 0.06);
    bp.Q.value = 1.5;

    const env = ctx.createGain();
    env.gain.setValueAtTime(0.0001, now);
    env.gain.linearRampToValueAtTime(0.11, now + 0.012);
    env.gain.exponentialRampToValueAtTime(0.0001, now + 0.065);

    src.connect(bp);
    bp.connect(env);
    env.connect(this.foleyGain);
    src.start(now, Math.random() * 1.5, 0.075);
  }

  playVictory() {
    if (!this.ctx || this.config.muted || this.config.foleyVol < 0.01) return;
    const ctx = this.ctx;
    const now = ctx.currentTime;
    const notes = [523.25, 659.25, 783.99, 1046.5, 1318.5, 1567.98];
    notes.forEach((freq, i) => {
      const t = now + i * 0.095;
      const osc = ctx.createOscillator();
      osc.type = 'triangle';
      osc.frequency.setValueAtTime(freq, t);
      const env = ctx.createGain();
      env.gain.setValueAtTime(0.0001, t);
      env.gain.linearRampToValueAtTime(0.09, t + 0.008);
      env.gain.exponentialRampToValueAtTime(0.0001, t + 0.65);
      osc.connect(env);
      env.connect(this.foleyGain);
      if (this.reverbSend) env.connect(this.reverbSend);
      osc.start(t);
      osc.stop(t + 0.7);
    });
  }
}

import { SolLiteAudio } from './audio.js';
import { MinimalElegantRenderer } from './renderer.js';

const $ = (id) => document.getElementById(id);

class SolLiteApp {
  constructor() {
    this.mod = null;
    this.audio = new SolLiteAudio();
    this.renderer = new MinimalElegantRenderer($('board-canvas'));

    this.manifest = [];
    this.loadedFiles = new Set();
    this.currentGameId = 'klondike_draw_1';
    this.currentFile = '';
    this.currentSeed = 2026;
    this.activeFamily = 'Popular';
    this.embedMode = false;
    this.instantInitial = false;
    this.demoActive = false;
    this.demoTimer = 0;
    this.demoSeedIdx = 0;
    this.demoStepCount = 0;
    this.demoRestartPending = false;

    this.rafId = 0;
    this.lastTs = 0;
    this.autoFinishing = false;
    this.autoFinishAccum = 0;
    this.endShown = false;
    this.hudData = null;
    this.localeCode = 'en';
    this.localeStrings = {};
    this.gameOverlays = {};

    // Pointer / drag state
    this.pointerDown = false;
    this.pointerId = -1;
    this.downX = 0;
    this.downY = 0;
    this.drag = null; // { fromPile, startCardIdx, dx, dy, hoverPile, moved }
    this.tapPile = -1;
    this.tapCard = -1;

    this._bindUI();
    this._bindPointer();
    this._bindKeyboard();
  }

  t(key, fallback) {
    return (this.localeStrings && this.localeStrings[key]) || fallback;
  }

  trGameName(gameId, fallback) {
    const ov = this.gameOverlays && this.gameOverlays[gameId];
    return (ov && ov.name) || fallback;
  }

  trGameDesc(gameId, fallback) {
    const ov = this.gameOverlays && this.gameOverlays[gameId];
    return (ov && ov.description) || fallback;
  }

  _announce(msg) {
    const el = $('sr-announcer');
    if (!el || !msg) return;
    el.textContent = '';
    requestAnimationFrame(() => { el.textContent = String(msg); });
  }

  async _initLocale(urlLang) {
    const supported = new Set(['en', 'es', 'fr', 'de', 'pt', 'it', 'pl', 'ru']);
    const raw = (urlLang || (navigator.languages && navigator.languages[0]) || navigator.language || 'en')
      .toLowerCase().split(/[-_]/)[0];
    const code = supported.has(raw) ? raw : 'en';
    this.localeCode = code;
    document.documentElement.lang = code;
    if (code === 'en') return;

    const tryFetch = async (paths) => {
      for (const p of paths) {
        try {
          const res = await fetch(p);
          if (res.ok) return await res.json();
        } catch (_) {}
      }
      return null;
    };

    const uiData = await tryFetch([`./locales/${code}.json`, `../locales/${code}.json`]);
    if (uiData && typeof uiData === 'object') {
      this.localeStrings = uiData;
      document.querySelectorAll('[data-i18n]').forEach((el) => {
        const key = el.getAttribute('data-i18n');
        if (key && uiData[key]) el.textContent = uiData[key];
      });
      document.querySelectorAll('[data-i18n-placeholder]').forEach((el) => {
        const key = el.getAttribute('data-i18n-placeholder');
        if (key && uiData[key]) el.setAttribute('placeholder', uiData[key]);
      });
      this._syncAudioButtons();
    }
    const gameData = await tryFetch([`./locales/games.${code}.json`, `../locales/games.${code}.json`]);
    if (gameData && typeof gameData === 'object') {
      this.gameOverlays = gameData;
      if (this.currentGameId) {
        const cur = this.manifest.find((g) => g.id === this.currentGameId);
        $('game-title').textContent = this.trGameName(this.currentGameId, (cur && cur.name) || $('game-title').textContent);
      }
    }
  }

  async start() {
    const params = new URLSearchParams(window.location.search);
    this._initLocale(params.get('lang'));
    this.embedMode = params.get('embed') === '1' || params.get('embed') === 'true';
    this.instantInitial = params.get('instant') === '1' || params.get('instant') === 'true' || this.embedMode;
    const wantDemo = this.embedMode && params.get('demo') !== '0';
    if (this.embedMode) {
      document.body.classList.add('embed-mode');
    }
    if (wantDemo) {
      this.demoActive = true;
      document.body.classList.add('demo-attract');
    }

    if (!this.embedMode) this._showToast('Starting SolLite\u2026');
    this.mod = await window.createSolLite();
    this._bindWasm();
    this.api.init();

    // Responsive viewport sync (embed mode hides bottom bar during attract demo, then glides it in on takeover)
    this._syncSize = () => {
      const w = window.innerWidth;
      const h = window.innerHeight;
      this.renderer.resize(w, h, window.devicePixelRatio || 1);
      if (this.embedMode) {
        const bottomInset = this.demoActive ? 14 : 56;
        this.api.setViewport(w, h, 10, 10, bottomInset, 10);
      } else {
        this.api.setViewport(w, h, 64, 10, 14, 10);
      }
      this._requestFrame();
    };
    window.addEventListener('resize', this._syncSize);
    this._syncSize();

    // Listen for instant variant switching from parent VitePress docs page
    window.addEventListener('message', (ev) => {
      const msg = ev.data;
      if (!msg || typeof msg !== 'object') return;
      if (msg.type === 'sollite:switch' && msg.game) {
        this.selectGame(msg.game, msg.seed != null ? msg.seed : null, {
          file: msg.file || this.currentFile,
          instant: msg.instant !== false,
        });
      }
    });

    const urlGame = params.get('game');
    const urlFile = params.get('file') || '';
    const urlSeed = params.get('seed');
    const explicitSeed = (urlSeed && !Number.isNaN(Number(urlSeed)))
      ? ((Number(urlSeed) >>> 0) || 2026)
      : null;

    if (this.embedMode && urlGame) {
      // Embed fast path: skip manifest.json when file is provided!
      if (!urlFile) {
        await this._loadManifest();
      }
      await this.selectGame(urlGame, explicitSeed, {
        file: urlFile,
        instant: this.instantInitial,
      });
      this._hideToast();
      if (this.demoActive) this._startDemoLoop();
      return;
    }

    // Standalone mode: fetch manifest asynchronously; start Klondike immediately if default
    const manifestPromise = this._loadManifest();
    const initialSeed = explicitSeed != null ? explicitSeed : ((Date.now() & 0xFFFFF) || 2026);
    this.currentSeed = initialSeed;

    if (!urlGame || urlGame === 'klondike_draw_1') {
      this.api.newDeal('klondike_draw_1', this.currentSeed, this.instantInitial ? 1 : 0);
      this._onDealStarted('klondike_draw_1', 'Klondike (Draw 1)');
      this._hideToast();
      await manifestPromise;
    } else {
      await manifestPromise;
      await this.selectGame(urlGame, explicitSeed, {
        file: urlFile,
        instant: this.instantInitial,
      });
      this._hideToast();
    }
  }

  _bindWasm() {
    const m = this.mod;
    this.api = {
      init:             m.cwrap('sollite_init', null, []),
      loadEats:         m.cwrap('sollite_load_eats', 'number', ['string', 'string']),
      newDeal:          m.cwrap('sollite_new_deal', 'number', ['string', 'number', 'number']),
      restartDeal:      m.cwrap('sollite_restart_deal', null, []),
      getDemoSeed:      m.cwrap('sollite_get_game_demo_seed', 'number', ['string']),
      getDemoSeedAt:    m.cwrap('sollite_get_game_demo_seed_at', 'number', ['string', 'number']),
      demoStep:         m.cwrap('sollite_demo_step', 'number', []),
      setViewport:      m.cwrap('sollite_set_viewport', null, ['number', 'number', 'number', 'number', 'number', 'number']),
      tick:             m.cwrap('sollite_tick', 'number', ['number']),
      packFrame:        m.cwrap('sollite_pack_frame', 'number', []),
      framePtr:         m.cwrap('sollite_frame_ptr', 'number', []),
      frameLen:         m.cwrap('sollite_frame_len', 'number', []),
      getHudJson:       m.cwrap('sollite_get_hud_json', 'string', []),
      getDocJson:       m.cwrap('sollite_get_doc_json', 'string', []),
      hitTest:          m.cwrap('sollite_hit_test', 'number', ['number', 'number']),
      canPick:          m.cwrap('sollite_can_pick', 'number', ['number', 'number']),
      canDrop:          m.cwrap('sollite_can_drop', 'number', ['number', 'number', 'number']),
      findDropPile:     m.cwrap('sollite_find_drop_pile', 'number', ['number', 'number', 'number', 'number']),
      executeMove:      m.cwrap('sollite_execute_move', 'number', ['number', 'number', 'number']),
      executeCardTarget:m.cwrap('sollite_execute_card_target', 'number', ['number', 'number', 'number', 'number']),
      smartMove:        m.cwrap('sollite_smart_move', 'number', ['number', 'number']),
      clickStock:       m.cwrap('sollite_click_stock', 'number', []),
      undo:             m.cwrap('sollite_undo', 'number', []),
      redo:             m.cwrap('sollite_redo', 'number', []),
      hint:             m.cwrap('sollite_hint', 'number', []),
      clearHint:        m.cwrap('sollite_clear_hint', null, []),
      stepAutoFinish:   m.cwrap('sollite_step_auto_finish', 'number', []),
      invokeAction:     m.cwrap('sollite_invoke_action', 'number', ['string']),
      consumeSounds:    m.cwrap('sollite_consume_sounds', 'number', []),
      soundPtr:         m.cwrap('sollite_sound_ptr', 'number', []),
      getLastError:     m.cwrap('sollite_get_last_error', 'string', []),
    };
  }

  async _loadManifest() {
    try {
      const resp = await fetch('./games/manifest.json');
      if (!resp.ok) return;
      const data = await resp.json();
      this.manifest = Array.isArray(data.games) ? data.games : [];
      this.manifest.sort((a, b) => (b.popularity || 0) - (a.popularity || 0));
      $('games-count-sub').textContent = `${this.manifest.length} Eatscript solitaire games — loaded on demand`;
      this._renderFamilyChips();
      this._renderGameList();
    } catch (err) {
      console.warn('Could not load games/manifest.json:', err);
    }
  }

  async selectGame(gameId, seed = null, opts = {}) {
    let entry = this.manifest.find((g) => g.id === gameId);
    let file = opts.file || (entry && entry.file) || '';

    const tryLoadFile = async (candidateFile) => {
      if (!candidateFile) return false;
      if (this.loadedFiles.has(candidateFile)) return true;
      try {
        const resp = await fetch(`./games/${candidateFile}`);
        if (resp.ok) {
          const src = await resp.text();
          this.api.loadEats(src, `games/${candidateFile}`);
          this.loadedFiles.add(candidateFile);
          return true;
        }
      } catch (err) {
        console.warn('Failed to fetch game file:', candidateFile, err);
      }
      return false;
    };

    if (!this.embedMode && file && !this.loadedFiles.has(file)) {
      this._showToast(`Loading ${(entry && entry.name) || gameId}\u2026`);
    }

    let loaded = await tryLoadFile(file);
    if (!loaded) {
      // Fallback: if ?file= was stale or omitted, load manifest.json and resolve by gameId
      if (this.manifest.length === 0) {
        await this._loadManifest();
      }
      entry = this.manifest.find((g) => g.id === gameId);
      const manifestFile = (entry && entry.file) || '';
      if (manifestFile && manifestFile !== file) {
        file = manifestFile;
        loaded = await tryLoadFile(file);
      }
    }
    if (file && loaded) this.currentFile = file;
    this._hideToast();

    let useSeed;
    if (seed != null) {
      useSeed = seed >>> 0;
    } else if (this.embedMode) {
      // Curated demo seed guarantees a clean, playable showcase layout in docs
      useSeed = (this.api.getDemoSeed(gameId) >>> 0) || 2026;
    } else if (entry && Array.isArray(entry.demo_seeds) && entry.demo_seeds.length > 0) {
      useSeed = entry.demo_seeds[Math.floor(Math.random() * entry.demo_seeds.length)] >>> 0;
    } else {
      useSeed = ((Date.now() & 0xFFFFF) || 2026) >>> 0;
    }

    this.currentGameId = gameId;
    this.currentSeed = useSeed;
    this.demoStepCount = 0;
    this.demoRestartPending = false;
    this.api.newDeal(gameId, this.currentSeed, opts.instant ? 1 : 0);
    this._onDealStarted(gameId, entry ? entry.name : gameId);
  }

  _onDealStarted(gameId, displayName) {
    this.autoFinishing = false;
    this.endShown = false;
    $('end-modal').classList.add('hidden');
    $('game-title').textContent = displayName || gameId;
    $('seed-label').textContent = `Seed #${this.currentSeed}`;

    // Keep "Open in Full SolEngine" link synced with current game + seed
    $('link-full-engine').href = `https://solitaireengine.org/?game=${encodeURIComponent(gameId)}&seed=${this.currentSeed}`;

    // Sync URL without reloading (standalone mode only)
    if (!this.embedMode) {
      try {
        const u = new URL(window.location.href);
        u.searchParams.set('game', gameId);
        u.searchParams.set('seed', String(this.currentSeed));
        window.history.replaceState(null, '', u.toString());
      } catch {}
    } else if (window.parent && window.parent !== window) {
      try {
        window.parent.postMessage({ type: 'sollite:state', game: gameId, seed: this.currentSeed }, '*');
      } catch {}
    }

    this._refreshHudWidgets();
    this._requestFrame();
  }

  // ---------------------------------------------------------------------------
  // Zero-Idle-CPU Render Loop
  // ---------------------------------------------------------------------------

  _requestFrame() {
    if (!this.rafId) {
      this.lastTs = performance.now();
      this.rafId = requestAnimationFrame((ts) => this._loop(ts));
    }
  }

  _loop(ts) {
    this.rafId = 0;
    const dt = Math.min(0.05, Math.max(0, (ts - this.lastTs) / 1000));
    this.lastTs = ts;

    // Auto-finish cadence
    if (this.autoFinishing) {
      this.autoFinishAccum += dt;
      if (this.autoFinishAccum >= 0.085) {
        this.autoFinishAccum = 0;
        const stepped = this.api.stepAutoFinish();
        if (stepped) {
          this.audio.playCollect((Math.random() - 0.5) * 0.5);
        } else {
          this.autoFinishing = false;
        }
      }
    }

    const flags = this.api.tick(dt);
    this._drainWasmSounds();

    const len = this.api.packFrame();
    const ptr = this.api.framePtr();
    const frame = this.mod.HEAPF32.subarray(ptr >> 2, (ptr >> 2) + len);

    this.renderer.render(frame, this.drag, this.hudData, ts);
    this._updateTopbar(frame);

    const status = frame[7] | 0;
    if ((status === 1 || status === 2) && !this.endShown) {
      if (this.demoActive) {
        this._scheduleDemoNextSeed();
      } else {
        this.endShown = true;
        this.autoFinishing = false;
        if (status === 1) this.audio.playVictory();
        this._showEndModal(status === 1, frame);
      }
    }

    const animating = (flags & 1) !== 0;
    const hintValid = frame[11] > 0.5;
    if (animating || this.drag || hintValid || this.autoFinishing) {
      this._requestFrame();
    }
  }

  _drainWasmSounds() {
    const count = this.api.consumeSounds();
    if (count <= 0) return;
    const ptr = this.api.soundPtr();
    const arr = this.mod.HEAPF32.subarray(ptr >> 2, (ptr >> 2) + count * 2);
    for (let i = 0; i < count; i++) {
      const kind = arr[i * 2] | 0;
      const pan = arr[i * 2 + 1];
      if (kind === 0) this.audio.playDeal(pan);
      else if (kind === 1) this.audio.playCollect(pan);
      else if (kind === 2) this.audio.playFlip(pan);
    }
  }

  _updateTopbar(frame) {
    $('stat-score').textContent = String(Math.round(frame[4]));
    $('stat-moves').textContent = String(Math.round(frame[5]));
    const sec = Math.max(0, Math.floor(frame[6]));
    const m = Math.floor(sec / 60);
    const s = sec % 60;
    $('stat-time').textContent = `${m}:${s < 10 ? '0' : ''}${s}`;

    $('btn-undo').disabled = frame[9] < 0.5;
    $('btn-redo').disabled = frame[10] < 0.5;

    const canAuto = frame[8] > 0.5 && !this.autoFinishing && (frame[7] | 0) === 0;
    $('btn-autofinish').classList.toggle('hidden', !canAuto);
  }

  _refreshHudWidgets() {
    try {
      this.hudData = JSON.parse(this.api.getHudJson());
    } catch {
      this.hudData = null;
    this.localeCode = 'en';
    this.localeStrings = {};
    this.gameOverlays = {};
    }
    const extra = $('extra-stats');
    const layer = $('widget-layer');
    extra.innerHTML = '';
    layer.innerHTML = '';
    if (!this.hudData) return;

    for (const st of this.hudData.stats || []) {
      const el = document.createElement('div');
      el.className = 'stat';
      el.innerHTML = `<span class="stat-label">${this._esc(st.k)}</span><strong>${this._esc(st.v)}</strong>`;
      extra.appendChild(el);
    }

    for (const w of this.hudData.widgets || []) {
      const card = document.createElement('div');
      card.className = 'widget-card';
      if (w.anchor === 'top_left') {
        card.style.left = '14px';
        card.style.top = '66px';
      } else if (w.anchor === 'custom' && (w.x || w.y)) {
        card.style.left = `${w.x}px`;
        card.style.top = `${w.y}px`;
      } else {
        card.style.right = '14px';
        card.style.top = '66px';
      }
      let html = w.title ? `<h4>${this._esc(w.title)}</h4>` : '';
      for (const r of w.rows || []) {
        if (r.kind === 1) {
          const pct = r.barMax > 0 ? Math.max(0, Math.min(100, (r.barVal / r.barMax) * 100)) : 0;
          html += `<div class="widget-row"><span>${this._esc(r.label)}</span><strong>${r.barVal}/${r.barMax}</strong></div>` +
                  `<div class="widget-bar"><div style="width:${pct}%"></div></div>`;
        } else if (r.kind === 3 && r.actionId) {
          html += `<div class="widget-row"><button class="pill pill-sm" data-action="${this._esc(r.actionId)}">${this._esc(r.label || r.value)}</button></div>`;
        } else {
          html += `<div class="widget-row"><span>${this._esc(r.label)}</span><strong>${this._esc(r.value)}</strong></div>`;
        }
      }
      card.innerHTML = html;
      card.querySelectorAll('[data-action]').forEach((btn) => {
        btn.addEventListener('click', () => {
          this.audio.unlock();
          this.api.invokeAction(btn.dataset.action);
          this.audio.playPlace(0);
          this._refreshHudWidgets();
          this._requestFrame();
        });
      });
      layer.appendChild(card);
    }
  }

  // ---------------------------------------------------------------------------
  // Lightweight Live Demo Attract Mode & Instant Takeover
  // ---------------------------------------------------------------------------

  _startDemoLoop() {
    this._stopDemoLoop();
    this.demoStepCount = 0;
    this.demoRestartPending = false;
    this.demoTimer = window.setInterval(() => {
      if (!this.demoActive || document.hidden || this.demoRestartPending) return;
      if (this.demoStepCount >= 65) {
        this._scheduleDemoNextSeed();
        return;
      }
      const moved = this.api.demoStep();
      if (moved) {
        this.demoStepCount++;
        this._refreshHudWidgets();
        this._requestFrame();
      } else {
        this._scheduleDemoNextSeed();
      }
    }, 1350);
  }

  _stopDemoLoop() {
    if (this.demoTimer) {
      clearInterval(this.demoTimer);
      this.demoTimer = 0;
    }
    if (this._demoRestartTimer) {
      clearTimeout(this._demoRestartTimer);
      this._demoRestartTimer = 0;
    }
    this.demoRestartPending = false;
  }

  _scheduleDemoNextSeed() {
    if (this.demoRestartPending || !this.demoActive) return;
    this.demoRestartPending = true;
    this._demoRestartTimer = window.setTimeout(() => {
      this._demoRestartTimer = 0;
      if (!this.demoActive) return;
      this.demoSeedIdx++;
      this.demoStepCount = 0;
      this.demoRestartPending = false;
      const nextSeed = (this.api.getDemoSeedAt(this.currentGameId, this.demoSeedIdx) >>> 0) || 2026;
      this.currentSeed = nextSeed;
      this.api.newDeal(this.currentGameId, this.currentSeed, 0);
      this._onDealStarted(this.currentGameId, $('game-title').textContent);
    }, 1800);
  }

  _takeOverFromDemo() {
    if (!this.demoActive) return;
    this.demoActive = false;
    this._stopDemoLoop();
    document.body.classList.remove('demo-attract');
    if (this._syncSize) this._syncSize();
  }

  // ---------------------------------------------------------------------------
  // Pointer / Touch Drag & Smart-Tap
  // ---------------------------------------------------------------------------

  _bindPointer() {
    const canvas = $('board-canvas');

    canvas.addEventListener('contextmenu', (e) => {
      e.preventDefault();
      this._takeOverFromDemo();
      this.audio.unlock();
      const rect = canvas.getBoundingClientRect();
      const x = e.clientX - rect.left;
      const y = e.clientY - rect.top;
      const hit = this.api.hitTest(x, y);
      if (hit >= 0) {
        const pileIdx = hit >>> 16;
        const cardIdx = hit & 0xFFFF;
        if (cardIdx !== 0xFFFF && this.api.smartMove(pileIdx, cardIdx)) {
          this.audio.playPlace((x / rect.width) * 2 - 1);
          this._refreshHudWidgets();
          this._requestFrame();
        }
      }
    });

    canvas.addEventListener('pointerdown', (e) => {
      if (e.button !== 0) return;
      this._takeOverFromDemo();
      this.audio.unlock();
      $('audio-popover').classList.add('hidden');
      this.api.clearHint();

      const rect = canvas.getBoundingClientRect();
      const x = e.clientX - rect.left;
      const y = e.clientY - rect.top;

      this.pointerDown = true;
      this.pointerId = e.pointerId;
      this.downX = x;
      this.downY = y;
      this.drag = null;

      const hit = this.api.hitTest(x, y);
      if (hit < 0) {
        this.tapPile = -1;
        this.tapCard = -1;
        return;
      }

      const pileIdx = hit >>> 16;
      const cardIdx = (hit & 0xFFFF) === 0xFFFF ? -1 : (hit & 0xFFFF);
      this.tapPile = pileIdx;
      this.tapCard = cardIdx;

      // Check if clicking Stock pile (type 0)
      const len = this.api.packFrame();
      const ptr = this.api.framePtr();
      const frame = this.mod.HEAPF32.subarray(ptr >> 2, (ptr >> 2) + len);
      const pileType = frame[16 + pileIdx * 7] | 0;

      if (pileType === 0) {
        if (this.api.clickStock()) {
          this.audio.playFlip((x / rect.width) * 2 - 1);
          this._refreshHudWidgets();
          this._requestFrame();
        }
        this.pointerDown = false;
        return;
      }

      if (cardIdx >= 0 && this.api.canPick(pileIdx, cardIdx)) {
        canvas.setPointerCapture(e.pointerId);
        this.drag = {
          fromPile: pileIdx,
          startCardIdx: cardIdx,
          dx: 0,
          dy: 0,
          hoverPile: -1,
          moved: false,
        };
      }
    });

    canvas.addEventListener('pointermove', (e) => {
      if (!this.pointerDown || !this.drag || e.pointerId !== this.pointerId) return;
      const rect = canvas.getBoundingClientRect();
      const x = e.clientX - rect.left;
      const y = e.clientY - rect.top;
      this.drag.dx = x - this.downX;
      this.drag.dy = y - this.downY;
      if (!this.drag.moved && Math.hypot(this.drag.dx, this.drag.dy) > 5) {
        this.drag.moved = true;
      }
      if (this.drag.moved) {
        this.drag.hoverPile = this.api.findDropPile(
          this.drag.fromPile,
          this.drag.startCardIdx,
          x,
          y
        );
        this._requestFrame();
      }
    });

    const finishPointer = (e) => {
      if (!this.pointerDown || e.pointerId !== this.pointerId) return;
      this.pointerDown = false;
      const rect = canvas.getBoundingClientRect();
      const x = e.clientX - rect.left;
      const y = e.clientY - rect.top;
      const pan = (x / Math.max(1, rect.width)) * 2 - 1;

      const d = this.drag;
      this.drag = null;

      if (d && d.moved) {
        let moved = false;
        const dropPile = this.api.findDropPile(d.fromPile, d.startCardIdx, x, y);
        if (dropPile >= 0 && this.api.executeMove(d.fromPile, d.startCardIdx, dropPile)) {
          moved = true;
        } else {
          // Try card-to-card targeting (Pyramid / pairing / RPG games)
          const targetHit = this.api.hitTest(x, y);
          if (targetHit >= 0) {
            const tp = targetHit >>> 16;
            const tc = (targetHit & 0xFFFF) === 0xFFFF ? -1 : (targetHit & 0xFFFF);
            if (tc >= 0 && !(tp === d.fromPile && tc === d.startCardIdx)) {
              moved = !!this.api.executeCardTarget(d.fromPile, d.startCardIdx, tp, tc);
            }
          }
        }
        if (moved) {
          this.audio.playPlace(pan);
          this._refreshHudWidgets();
        }
        this._requestFrame();
      } else if (this.tapPile >= 0 && this.tapCard >= 0) {
        // Smart-Tap on click
        if (this.api.smartMove(this.tapPile, this.tapCard)) {
          this.audio.playPlace(pan);
          this._refreshHudWidgets();
          this._requestFrame();
        }
      }
    };

    canvas.addEventListener('pointerup', finishPointer);
    canvas.addEventListener('pointercancel', finishPointer);
  }

  // ---------------------------------------------------------------------------
  // UI Controls & Modals
  // ---------------------------------------------------------------------------

  _bindUI() {
    $('btn-undo').addEventListener('click', () => {
      this.audio.unlock();
      if (this.api.undo()) {
        this.audio.playUndo();
        this._refreshHudWidgets();
        this._requestFrame();
      }
    });

    $('btn-redo').addEventListener('click', () => {
      this.audio.unlock();
      if (this.api.redo()) {
        this.audio.playPlace(0);
        this._refreshHudWidgets();
        this._requestFrame();
      }
    });

    $('btn-hint').addEventListener('click', () => {
      this.audio.unlock();
      if (this.api.hint()) {
        this._requestFrame();
      } else {
        this._showToast('No obvious moves available', 1600);
      }
    });

    $('btn-new').addEventListener('click', () => {
      this.audio.unlock();
      this.currentSeed = ((this.currentSeed * 1664525 + 1013904223) >>> 0) % 999999 + 1;
      this.selectGame(this.currentGameId, this.currentSeed, { file: this.currentFile, instant: false });
    });

    const fsBtn = $('btn-fullscreen');
    if (fsBtn) {
      fsBtn.addEventListener('click', () => {
        if (!document.fullscreenElement) {
          document.documentElement.requestFullscreen?.().catch(() => {});
        } else {
          document.exitFullscreen?.().catch(() => {});
        }
      });
    }

    $('btn-autofinish').addEventListener('click', () => {
      this.audio.unlock();
      this.autoFinishing = true;
      this.autoFinishAccum = 0.1;
      this._requestFrame();
    });

    // Game Browser Modal
    $('btn-games').addEventListener('click', () => {
      this.audio.unlock();
      $('games-modal').classList.remove('hidden');
      $('game-search').focus();
    });
    $('btn-close-games').addEventListener('click', () => $('games-modal').classList.add('hidden'));
    $('games-modal').addEventListener('click', (e) => {
      if (e.target === $('games-modal')) $('games-modal').classList.add('hidden');
    });
    $('game-search').addEventListener('input', () => this._renderGameList());

    // Rules Modal
    $('btn-rules').addEventListener('click', () => this._openRules());
    $('btn-close-rules').addEventListener('click', () => $('rules-modal').classList.add('hidden'));
    $('rules-modal').addEventListener('click', (e) => {
      if (e.target === $('rules-modal')) $('rules-modal').classList.add('hidden');
    });
    $('btn-restart-deal').addEventListener('click', () => {
      this.audio.unlock();
      $('rules-modal').classList.add('hidden');
      this.api.restartDeal();
      this.endShown = false;
      this._refreshHudWidgets();
      this._requestFrame();
    });

    // End Modal
    $('btn-end-new').addEventListener('click', () => {
      this.currentSeed = ((this.currentSeed * 1664525 + 1013904223) >>> 0) % 999999 + 1;
      this.selectGame(this.currentGameId, this.currentSeed, { file: this.currentFile, instant: false });
    });
    $('btn-end-replay').addEventListener('click', () => {
      $('end-modal').classList.add('hidden');
      this.endShown = false;
      this.api.restartDeal();
      this._refreshHudWidgets();
      this._requestFrame();
    });
    $('btn-end-games').addEventListener('click', () => {
      $('end-modal').classList.add('hidden');
      $('games-modal').classList.remove('hidden');
      $('game-search').focus();
    });

    // Clockwork Aviary Audio Popover
    const cfg = this.audio.getConfig();
    $('vol-foley').value = cfg.foleyVol;
    $('vol-ambience').value = cfg.ambienceVol;
    $('vol-birds').value = cfg.birdsVol;
    $('vol-gears').value = cfg.gearsVol;
    $('vol-train').value = cfg.trainVol;
    this._syncAudioButtons();

    $('btn-audio').addEventListener('click', (e) => {
      e.stopPropagation();
      this.audio.unlock();
      $('audio-popover').classList.toggle('hidden');
    });

    $('btn-mute').addEventListener('click', () => {
      this.audio.unlock();
      this.audio.setConfig({ muted: !this.audio.getConfig().muted });
      this._syncAudioButtons();
    });

    const bindSlider = (id, key) => {
      $(id).addEventListener('input', (e) => {
        this.audio.unlock();
        this.audio.setConfig({ [key]: parseFloat(e.target.value) });
      });
    };
    bindSlider('vol-foley', 'foleyVol');
    bindSlider('vol-ambience', 'ambienceVol');
    bindSlider('vol-birds', 'birdsVol');
    bindSlider('vol-gears', 'gearsVol');
    bindSlider('vol-train', 'trainVol');
  }

  _syncAudioButtons() {
    const muted = this.audio.getConfig().muted;
    $('btn-mute').textContent = muted
      ? this.t('sollite.audio.unmute', 'Unmute')
      : this.t('sollite.audio.mute', 'Mute');
    $('btn-audio').classList.toggle('active', !muted);
  }

  _bindKeyboard() {
    window.addEventListener('keydown', (e) => {
      if (e.target && (e.target.tagName === 'INPUT' || e.target.tagName === 'TEXTAREA')) {
        if (e.key === 'Escape') {
          $('games-modal').classList.add('hidden');
          e.target.blur();
        }
        return;
      }
      if (e.key === 'Escape') {
        $('games-modal').classList.add('hidden');
        $('rules-modal').classList.add('hidden');
        $('audio-popover').classList.add('hidden');
        return;
      }
      const k = e.key.toLowerCase();
      if (k === 'z' || (e.ctrlKey && k === 'z')) {
        e.preventDefault();
        $('btn-undo').click();
      } else if (k === 'y' || (e.ctrlKey && k === 'y')) {
        e.preventDefault();
        $('btn-redo').click();
      } else if (k === 'h') {
        $('btn-hint').click();
      } else if (k === 'n') {
        $('btn-new').click();
      } else if (k === '/') {
        e.preventDefault();
        $('btn-games').click();
      } else if (k === 'm') {
        $('btn-mute').click();
      } else if (e.code === 'Space') {
        e.preventDefault();
        this.audio.unlock();
        if (!$('btn-autofinish').classList.contains('hidden')) {
          $('btn-autofinish').click();
        } else if (this.api.clickStock()) {
          this.audio.playFlip(0);
          this._refreshHudWidgets();
          this._requestFrame();
        }
      }
    });
  }

  _renderFamilyChips() {
    const chips = ['Popular', 'All', 'Klondike', 'Spider', 'FreeCell', 'Yukon', 'Golf', 'Canfield', 'Forty Thieves', 'Pyramid', 'RPG'];
    const row = $('family-chips');
    row.innerHTML = '';
    for (const c of chips) {
      const btn = document.createElement('button');
      btn.className = 'chip' + (this.activeFamily === c ? ' active' : '');
      btn.textContent = c;
      btn.addEventListener('click', () => {
        this.activeFamily = c;
        this._renderFamilyChips();
        this._renderGameList();
      });
      row.appendChild(btn);
    }
  }

  _renderGameList() {
    const q = ($('game-search').value || '').trim().toLowerCase();
    const list = $('game-list');
    list.innerHTML = '';

    const filtered = this.manifest.filter((g) => {
      if (q) {
        const hay = `${g.name} ${g.family} ${g.description || ''} ${(g.tags || []).join(' ')}`.toLowerCase();
        return hay.includes(q);
      }
      if (this.activeFamily === 'All') return true;
      if (this.activeFamily === 'Popular') return (g.popularity || 0) >= 62;
      if (this.activeFamily === 'RPG') return g.mechanic === 'rpg' || (g.tags || []).includes('rpg');
      return (g.family || '').toLowerCase().includes(this.activeFamily.toLowerCase());
    });

    const frag = document.createDocumentFragment();
    for (const g of filtered.slice(0, 120)) {
      const tile = document.createElement('button');
      tile.className = 'game-tile' + (g.id === this.currentGameId ? ' active' : '');
      tile.innerHTML =
        `<div class="game-tile-meta">${this._esc(g.family || 'Solitaire')} &middot; ${g.decks || 1}D</div>` +
        `<div class="game-tile-title">${this._esc(g.name)}</div>` +
        `<div class="game-tile-desc">${this._esc(g.description || '')}</div>`;
      tile.addEventListener('click', () => {
        $('games-modal').classList.add('hidden');
        this.selectGame(g.id);
      });
      frag.appendChild(tile);
    }
    list.appendChild(frag);
  }

  _openRules() {
    try {
      const doc = JSON.parse(this.api.getDocJson());
      $('rules-title').textContent = doc.name || 'Rules';
      $('rules-family').textContent = doc.family || '';
      let html = '';
      if (doc.description) html += `<p>${this._esc(doc.description)}</p>`;
      if (doc.winGoal) html += `<h3>Goal</h3><p>${this._esc(doc.winGoal)}</p>`;
      if (doc.rules && doc.rules.length) {
        for (const r of doc.rules) {
          html += `<h3>${this._esc(r.title)}</h3><ul>`;
          for (const b of r.bullets || []) html += `<li>${this._esc(b)}</li>`;
          html += `</ul>`;
        }
      }
      if (doc.zones && doc.zones.length) {
        html += `<h3>Table Zones</h3><ul>`;
        for (const z of doc.zones) {
          html += `<li><strong>${this._esc(z.title)}:</strong> ${this._esc(z.description)}</li>`;
        }
        html += `</ul>`;
      }
      $('rules-body').innerHTML = html || '<p>Standard solitaire rules apply. Drag cards or tap to auto-move.</p>';
    } catch {
      $('rules-body').innerHTML = '<p>Drag cards or tap to move automatically.</p>';
    }
    $('rules-modal').classList.remove('hidden');
  }

  _showEndModal(isVictory, frame) {
    $('end-badge').textContent = isVictory ? '\u265B' : '\u2660';
    const title = isVictory
      ? this.t('sollite.end.victory', 'Victory')
      : this.t('sollite.end.defeat', 'No More Moves');
    $('end-title').textContent = title;
    this._announce(`${title} — ${$('game-title').textContent}`);
    $('end-sub').textContent = isVictory
      ? `Solved ${$('game-title').textContent} (Seed #${this.currentSeed})`
      : `Try restarting Seed #${this.currentSeed} or dealing a fresh hand.`;
    $('end-stats').innerHTML =
      `<div class="stat"><span class="stat-label">Moves</span><strong>${Math.round(frame[5])}</strong></div>` +
      `<div class="stat"><span class="stat-label">Score</span><strong>${Math.round(frame[4])}</strong></div>` +
      `<div class="stat"><span class="stat-label">Time</span><strong>${$('stat-time').textContent}</strong></div>`;
    $('end-modal').classList.remove('hidden');
  }

  _showToast(msg, autoHideMs = 0) {
    const el = $('toast');
    el.textContent = msg;
    el.classList.remove('hidden');
    clearTimeout(this._toastTimer);
    if (autoHideMs > 0) {
      this._toastTimer = setTimeout(() => el.classList.add('hidden'), autoHideMs);
    }
  }

  _hideToast() {
    $('toast').classList.add('hidden');
  }

  _esc(s) {
    return String(s == null ? '' : s)
      .replace(/&/g, '&amp;')
      .replace(/</g, '&lt;')
      .replace(/>/g, '&gt;')
      .replace(/"/g, '&quot;');
  }
}

const app = new SolLiteApp();
app.start().catch((err) => {
  console.error('SolLite startup error:', err);
  const el = $('toast');
  if (el) {
    el.textContent = 'Failed to initialize SolLite WASM module.';
    el.classList.remove('hidden');
  }
});
